/**
 * \file
 * \brief iRPC trigger primitive time and position encoding.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group,
 *         Institute of High Energy Physics (IHEP).
 */
#ifndef L1Trigger_RPCTriggerPrimitives_IRPCFirmwareUtils_h
#define L1Trigger_RPCTriggerPrimitives_IRPCFirmwareUtils_h

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>

#include "DataFormats/GeometryVector/interface/LocalPoint.h"
#include "Geometry/CommonTopologies/interface/TrapezoidalStripTopology.h"
#include "Geometry/RPCGeometry/interface/RPCRoll.h"
#include "Geometry/RPCGeometry/interface/RPCStripGeometry.h"

namespace emtf::phase2::irpc {

  constexpr int kHalfChamberStrips = 48;
  constexpr int kYSegments = 16;
  constexpr double kTdcCoarseWidthNs = 2.5;
  constexpr int kTdcFineBins = 256;
  // Internal corrected sums are in half of a raw endpoint fine tick.
  constexpr double kTdcFineTickNs = kTdcCoarseWidthNs / kTdcFineBins;
  constexpr double kHalfTdcFineTickNs = kTdcFineTickNs / 2.;
  constexpr int32_t kHalfTicksPerTPBin = 128;
  constexpr int32_t kTPBinsPerBX = 40;
  constexpr int32_t kTPBinsPerHalfBX = kTPBinsPerBX / 2;

  struct TdcTime {
    uint16_t coarse;
    uint8_t fine;
  };

  // Quantize an arrival time into the specified 2.5 ns / 8-bit TDC format.
  // The coarse counter wraps at 16 bits; fine bins use nearest-bin rounding.
  inline TdcTime quantizeTdcTime(double time_ns) {
    constexpr double fine_width_ns = kTdcCoarseWidthNs / kTdcFineBins;
    const int64_t total_fine_ticks = static_cast<int64_t>(std::llround(time_ns / fine_width_ns));
    int64_t coarse = total_fine_ticks / kTdcFineBins;
    int64_t fine = total_fine_ticks % kTdcFineBins;
    if (fine < 0) {
      fine += kTdcFineBins;
      --coarse;
    }
    return {static_cast<uint16_t>(coarse), static_cast<uint8_t>(fine)};
  }

  // The firmware x code has 48 strip centers and 47 strip gaps:
  // strip_code = 2*strip, gap_code = strip_left + strip_right.
  inline std::pair<int, int> xCodeToLocalStripSpan(int x_code) {
    if (x_code < 2 || x_code > 96)
      return {-1, -1};
    if ((x_code & 1) == 0) {
      const int strip = x_code / 2;
      return {strip, strip};
    }
    const int left = x_code / 2;
    return {left, left + 1};
  }

  // The y code has 16 segment centers and 15 segment gaps.  Segment indices
  // are zero-based, so a single segment is 2*segment and a gap is odd.
  inline bool yCodeIsSegment(int y_code) { return y_code >= 0 && y_code < 31 && (y_code & 1) == 0; }

  inline double yCodeToLocalY(const RPCRoll& roll, int y_code) {
    if (y_code < 0 || y_code > 30)
      return 0.;
    const double length = roll.specificTopology().stripLength();
    const double segment = length / kYSegments;
    const int index = y_code / 2;
    const double center_index = yCodeIsSegment(y_code) ? index + 0.5 : index + 1.;
    return -length / 2. + center_index * segment;
  }

  // Decode the firmware x/y codes to a roll-local point.  strip_offset is
  // supplied by the chamber mapping because the 10-degree half-chamber
  // orientation is detector/firmware metadata, not encoded in x_code.
  inline LocalPoint decodeLocalPoint(const RPCRoll& roll, int x_code, int y_code, int strip_offset) {
    const auto span = xCodeToLocalStripSpan(x_code);
    const double y = yCodeToLocalY(roll, y_code);
    if (span.first < 1 || span.second > kHalfChamberStrips)
      return LocalPoint(0., y, 0.);

    const int first = strip_offset + span.first;
    const int last = strip_offset + span.second;
    const double strip_midpoint = (first + last) / 2.;
    return ::rpc::stripgeom::localPoint(roll, strip_midpoint, y);
  }

  // A reconstructed TP time uses a 25 ns BX and a 6-bit in-BX word:
  // four coarse bits count 2.5 ns within the BX and two fine bits count
  // 0.625 ns. The phase begins 12.5 ns before the BX center.
  struct EncodedTPTime {
    int bx;
    uint8_t code;
  };

  // Integer floor division, including negative synchronized MC times.
  inline int32_t floorDivide(int32_t value, int32_t positive_divisor) {
    const int32_t quotient = value / positive_divisor;
    const int32_t remainder = value % positive_divisor;
    return quotient - (remainder < 0 ? 1 : 0);
  }

  inline EncodedTPTime packShiftedTPBins(int32_t tp_bins) {
    const int32_t bx = floorDivide(tp_bins, kTPBinsPerBX);
    const int32_t within_bx = tp_bins - bx * kTPBinsPerBX;
    const auto coarse = static_cast<uint8_t>(within_bx / 4);
    const auto fine = static_cast<uint8_t>(within_bx % 4);
    return {static_cast<int>(bx), static_cast<uint8_t>((fine << 4) | coarse)};
  }

  // 12.5 ns is exactly 20 bins, so relocating the BX boundary preserves the
  // original 0.625 ns floor grid and its decoded times.
  inline EncodedTPTime encodeTPTimeHalfTicks(int32_t half_ticks) {
    return packShiftedTPBins(floorDivide(half_ticks, kHalfTicksPerTPBin) + kTPBinsPerHalfBX);
  }

  constexpr int32_t tpPhaseBins(uint8_t code) { return 4 * (code & 0xf) + ((code >> 4) & 0x3); }

  // Archived words store phase from the clock boundary. Move the origin
  // once, at the input boundary, before downstream code interprets the word.
  inline EncodedTPTime centerLegacyTPTime(int bx, uint8_t code) {
    auto centered = packShiftedTPBins(tpPhaseBins(code) + kTPBinsPerHalfBX);
    centered.bx += bx;
    return centered;
  }

  // Pack coarse/fine fields literally; the caller must already have converted
  // the full coarse counter to its position within the 25 ns BX.
  inline uint8_t packTPTime(uint8_t coarse16, uint8_t fine8) {
    return static_cast<uint8_t>(((fine8 >> 6) & 0x3) << 4 | (coarse16 & 0xf));
  }

  // A complete endpoint word is 16 coarse bits followed by 8 fine bits.
  // Synchronized MC uses a signed epoch around zero; the endpoint difference
  // is unwrapped modulo 2^24, assuming both ends differ by less than half a
  // counter period. Actual hardware epoch/clock synchronization remains TBD.
  inline int32_t signedTdcTicks(uint32_t word) {
    constexpr uint32_t mask = (1u << 24) - 1;
    constexpr uint32_t sign = 1u << 23;
    word &= mask;
    return static_cast<int32_t>(word ^ sign) - static_cast<int32_t>(sign);
  }

  inline int32_t hrlrTimeSumTicks(uint16_t coarse_hr, uint8_t fine_hr, uint16_t coarse_lr, uint8_t fine_lr) {
    const uint32_t hr = (static_cast<uint32_t>(coarse_hr) << 8) | fine_hr;
    const uint32_t lr = (static_cast<uint32_t>(coarse_lr) << 8) | fine_lr;
    const int32_t hr_signed = signedTdcTicks(hr);
    const int32_t lr_minus_hr = signedTdcTicks(lr - hr);
    // Extra signed bits preserve carry, subtraction, and a half-fine-tick mean.
    return 2 * hr_signed + lr_minus_hr;
  }

  // Build a per-strip calibration constant offline/from geometry. This is the
  // full L/v delay, rounded once to the endpoint fine-tick unit (9.765625 ps).
  // Event time arithmetic uses only this integer constant and endpoint words.
  inline uint16_t quantizePropagationDelayTicks(double full_delay_ns) {
    if (!std::isfinite(full_delay_ns) || full_delay_ns < 0.)
      throw std::invalid_argument("iRPC propagation delay must be finite and nonnegative");
    const double ticks = full_delay_ns / kTdcFineTickNs;
    if (ticks > static_cast<double>(std::numeric_limits<uint16_t>::max()) + 0.499999)
      throw std::out_of_range("iRPC propagation delay does not fit the 16-bit calibration word");
    return static_cast<uint16_t>(std::llround(ticks));
  }

  inline int32_t correctedMeanTimeHalfTicks(
      uint16_t coarse_hr, uint8_t fine_hr, uint16_t coarse_lr, uint8_t fine_lr, uint16_t propagation_ticks) {
    return hrlrTimeSumTicks(coarse_hr, fine_hr, coarse_lr, fine_lr) - static_cast<int32_t>(propagation_ticks);
  }

  inline uint8_t packTPMeanTime(
      uint16_t coarse_hr, uint8_t fine_hr, uint16_t coarse_lr, uint8_t fine_lr, uint16_t propagation_ticks = 0) {
    return encodeTPTimeHalfTicks(correctedMeanTimeHalfTicks(coarse_hr, fine_hr, coarse_lr, fine_lr, propagation_ticks))
        .code;
  }

  // Decode the LUT input fields: coarse low four bits and fine high four bits.
  inline uint8_t packLUTTime(uint16_t coarse16, uint8_t fine8) {
    return static_cast<uint8_t>(((coarse16 & 0xf) << 4) | ((fine8 >> 4) & 0xf));
  }

  // Form the HR-minus-LR difference in the 8-bit LUT words. Each endpoint first
  // keeps only coarse[3:0] and fine[7:4]; the subtraction is then performed
  // on those two 8-bit words with natural uint8_t wraparound.
  inline uint8_t packLUTTimeDifference(uint16_t coarse_hr, uint8_t fine_hr, uint16_t coarse_lr, uint8_t fine_lr) {
    const uint8_t word_hr = packLUTTime(coarse_hr, fine_hr);
    const uint8_t word_lr = packLUTTime(coarse_lr, fine_lr);
    return static_cast<uint8_t>(word_hr - word_lr);
  }

  // Convert the signed 8-bit LUT-word difference to the software timing
  // scale. This is an algorithmic replacement for the hardware LUT, not a
  // claim that the 256 hardware entries are reproduced exactly.
  inline double unpackLUTTimeDifference(uint8_t packed) {
    constexpr double lut_word_lsb_ns = kTdcCoarseWidthNs / 16.;
    const int signed_ticks = packed < 128 ? packed : static_cast<int>(packed) - 256;
    return signed_ticks * lut_word_lsb_ns;
  }

  // The coarse field is the 2.5 ns count within this BX (0..9).
  inline double decodeTPTime(int bx, uint8_t code) {
    return 25. * bx + 0.625 * (tpPhaseBins(code) - kTPBinsPerHalfBX);
  }

  // Geometry-based y reconstruction using the same HR-minus-LR algorithm.
  // HR-end orientation is explicit because detector cabling fixes the sign of
  // HR_t-LR_t. The caller supplies the actual strip length.
  inline uint8_t lookupYSegmentFromDelta(uint8_t packed_delta,
                                         double strip_length_cm,
                                         double signal_speed_cm_per_ns,
                                         bool hr_at_positive_y_end) {
    const double delta_t = unpackLUTTimeDifference(packed_delta);
    // This is distance along the strip, not roll-local y.
    const double along_strip = (hr_at_positive_y_end ? -1. : 1.) * delta_t * signal_speed_cm_per_ns / 2.;
    const double clamped_y = std::max(-strip_length_cm / 2., std::min(strip_length_cm / 2., along_strip));
    const double segment_width = strip_length_cm / kYSegments;
    int segment = static_cast<int>((clamped_y + strip_length_cm / 2.) / segment_width);
    return static_cast<uint8_t>(std::max(0, std::min(kYSegments - 1, segment)));
  }

}  // namespace emtf::phase2::irpc

#endif
