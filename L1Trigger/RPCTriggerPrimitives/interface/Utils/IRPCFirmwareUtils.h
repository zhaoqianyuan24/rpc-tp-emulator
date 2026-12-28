/**
 * \file
 * Producers and EMTF share pure iRPC code conversions using RPC geometry.
 * Times use ns or explicit ticks. Geometry uses one-based strips in cm, while firmware X starts at zero.
 * Invalid position or TP phase codes throw. Do not apply a readout-half offset here.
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
#include <string>
#include <utility>

#include "DataFormats/GeometryVector/interface/LocalPoint.h"
#include "Geometry/CommonTopologies/interface/TrapezoidalStripTopology.h"
#include "Geometry/RPCGeometry/interface/RPCRoll.h"
#include "Geometry/RPCGeometry/interface/RPCStripGeometry.h"

namespace emtf::phase2::irpc {

  constexpr int kChamberStrips = 96;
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

  // Odd Y codes denote one of 16 segment centers. Invalid codes and gaps return false.
  inline constexpr bool yCodeIsSegment(int y_code) {
    return y_code >= 1 && y_code < 2 * kYSegments && (y_code & 1) != 0;
  }

  // Map Y (1..31) to cm for a positive roll height in cm. Code 16 is the central gap.
  // Pure conversion by value. Invalid codes throw std::out_of_range to avoid fake central hits.
  inline double yCodeToLocalY(double height, int y_code) {
    if (y_code < 1 || y_code >= 2 * kYSegments)
      throw std::out_of_range("Cannot decode iRPC TP Y code " + std::to_string(y_code) + " outside 1..31");
    return height * (y_code - kYSegments) / (2. * kYSegments);
  }

  // Convert X (0..190) to a one-based, possibly fractional strip for a roll of up to 96 strips.
  // Pure scalar conversion. Throw std::out_of_range if the center lies beyond either outermost strip.
  inline double xCodeToStrip(int x_code, int nstrips) {
    if (nstrips < 1 || x_code < 0 || x_code > 2 * (std::min(nstrips, kChamberStrips) - 1))
      throw std::out_of_range("Cannot decode iRPC TP X code " + std::to_string(x_code) + " for " +
                              std::to_string(nstrips) + " strips");
    return 1. + 0.5 * x_code;
  }

  // Decode X (0..190) at Y (1..31) on the borrowed roll so the local pitch follows the trapezoid.
  // Return a point in cm by value without changing geometry. Invalid codes propagate as std::out_of_range.
  inline LocalPoint decodeLocalPoint(const RPCRoll& roll, int x_code, int y_code) {
    const double strip = xCodeToStrip(x_code, roll.nstrips());
    const double y = yCodeToLocalY(roll.specificTopology().stripLength(), y_code);
    return ::rpc::stripgeom::localPoint(roll, strip, y);
  }

  // Bits [5:2] are coarse and [1:0] fine. The 40 bins start 12.5 ns before the BX center.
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
    return {static_cast<int>(bx), static_cast<uint8_t>(within_bx)};
  }

  // 12.5 ns is exactly 20 bins, so relocating the BX boundary preserves the
  // original 0.625 ns floor grid and its decoded times.
  inline EncodedTPTime encodeTPTimeHalfTicks(int32_t half_ticks) {
    return packShiftedTPBins(floorDivide(half_ticks, kHalfTicksPerTPBin) + kTPBinsPerHalfBX);
  }

  // Combine the validated TP fields by value for both EMTF and the ntuple. No TDC truncation here.
  // Coarse is 0..9 and fine is 0..3. The result is a 0..39 phase with no state or exceptions.
  constexpr uint8_t packTPTimeFields(uint8_t coarse, uint8_t fine) noexcept {
    return static_cast<uint8_t>((coarse << 2) | fine);
  }

  // For a BX-relative coarse nibble (0..9) and a raw 8-bit TDC fraction, only the top two fine bits survive.
  // Both values are copied. Return a phase in 0..39 without changing the BX or throwing.
  constexpr uint8_t packTPTime(uint8_t coarse, uint8_t fine8) noexcept {
    return packTPTimeFields(coarse & 0xf, fine8 >> 6);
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

  // Restore ns relative to the input clock from a signed BX and its unsigned phase, both by value.
  // Reject unused codes with std::out_of_range so they cannot alias a valid time in the next BX.
  inline double decodeTPTime(int bx, uint8_t code) {
    if (code >= kTPBinsPerBX)
      throw std::out_of_range("Cannot decode iRPC TP phase " + std::to_string(code) + " at BX " + std::to_string(bx));
    return 25. * bx + 0.625 * (code - kTPBinsPerHalfBX);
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
