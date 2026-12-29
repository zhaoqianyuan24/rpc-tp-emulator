// Exercise TP primitives with in-memory inputs only. No EDM, conditions or geometry services are required.
// main() checks firmware codes and timing units. Invalid expectations abort via runtime_error.
// Keep detector-specific strip ranges separate and use integer half-strip units at the format boundary.
#include <iostream>
#include <stdexcept>
#include <string>

#include "DataFormats/RPCDigi/interface/IRPCDigi.h"
#include "DataFormats/RPCDigi/interface/IRPCDigiTime.h"
#include "DataFormats/L1TMuonPhase2/interface/RPCFirmwareCluster.h"
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/IRPCFirmwareUtils.h"
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/FirmwareClusterUtils.h"
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/RPCFirmwareUtils.h"

namespace {
  void require(bool condition, const char* message) {
    if (!condition)
      throw std::runtime_error(message);
  }
}  // namespace

int main() {
  using namespace emtf::phase2::irpc;
  struct TestHit {
    int x_strip;
    int y_segment;
  };
  std::vector<TestHit> chain;
  for (int strip = 1; strip <= 12; ++strip)
    chain.push_back({strip, 0});
  const auto clusters = emtf::phase2::rpcfw::findClusters(chain);
  require(clusters.size() == 2 && clusters.front().size() == 8 && clusters[1].size() == 4,
          "RPC clusters contain at most eight hits");
  require(emtf::phase2::rpcfw::findClusters(std::vector<TestHit>{{1, 0}, {3, 0}}).size() == 2,
          "strip gap splits cluster");
  require(emtf::phase2::rpcfw::findClusters(std::vector<TestHit>{{10, 0}, {10, 2}}).size() == 2,
          "non-adjacent RPC rolls cannot form one cluster");
  require(emtf::phase2::rpcfw::findClusters(std::vector<TestHit>{{10, 0}, {10, 1}}).size() == 1,
          "adjacent RPC rolls can form a gap-position cluster");
  require(emtf::phase2::rpcfw::findClusters(std::vector<TestHit>{{10, 0}, {10, 0}}).size() == 2,
          "duplicate RPC strip and roll are not merged into one cluster");
  namespace rpcfw = emtf::phase2::rpcfw;

  struct TestIRPCHit {
    int x_strip;
    int y_segment;
    int32_t corrected_time_half_ticks;
  };
  const auto earliest_roll_seed = rpcfw::findIRPCClusters(
      std::vector<TestIRPCHit>{{10, 0, 410}, {11, 0, 430}, {68, 15, -41}, {69, 15, -20}}, 615, 1);
  require(earliest_roll_seed.size() == 2 && earliest_roll_seed.front().front().x_strip == 68 &&
              earliest_roll_seed.front().size() == 2,
          "earliest corrected hit seeds the roll before y/strip order");
  const auto seam = rpcfw::findIRPCClusters(std::vector<TestIRPCHit>{{49, 4, 0}, {48, 4, 20}}, 615, 1);
  require(seam.size() == 1 && seam.front().size() == 2, "strips 48 and 49 form a single cluster");
  require(rpcfw::findIRPCClusters(std::vector<TestIRPCHit>{{1, 4, 0}, {49, 4, 0}}, 615, 1).size() == 2,
          "equal half-local indices must never alias");
  require(rpcfw::findIRPCClusters(std::vector<TestIRPCHit>{{48, 4, 0}, {49, 6, 0}}, 615, 1).size() == 2,
          "the y cut still applies at the seam");
  require(rpcfw::findIRPCClusters(std::vector<TestIRPCHit>{{48, 4, 0}, {49, 4, 615}}, 615, 1).size() == 2,
          "the time cut still applies at the seam");

  const auto cross_bx = rpcfw::findIRPCClusters(std::vector<TestIRPCHit>{{10, 5, -25}, {11, 6, 16}}, 615, 1);
  require(cross_bx.size() == 1 && cross_bx.front().size() == 2,
          "nearby hits on opposite sides of a BX boundary remain one cluster");
  const auto separated_y = rpcfw::findIRPCClusters(std::vector<TestIRPCHit>{{10, 0, 0}, {11, 15, 20}}, 615, 1);
  require(separated_y.size() == 2, "non-adjacent iRPC y segments do not merge");
  const auto separated_time = rpcfw::findIRPCClusters(std::vector<TestIRPCHit>{{10, 5, 0}, {11, 5, 615}}, 615, 1);
  require(separated_time.size() == 2, "time span at or beyond 3 ns does not merge");
  const auto just_under_time = rpcfw::findIRPCClusters(std::vector<TestIRPCHit>{{10, 5, 0}, {11, 5, 614}}, 615, 1);
  require(just_under_time.size() == 1, "614 half ticks is below 3 ns");
  const auto same_strip = rpcfw::findIRPCClusters(std::vector<TestIRPCHit>{{10, 5, 0}, {10, 5, 20}}, 615, 1);
  require(same_strip.size() == 2, "multiple hits from one strip are not one cluster");
  const auto third_y = rpcfw::findIRPCClusters(std::vector<TestIRPCHit>{{10, 0, 0}, {11, 1, 20}, {12, 2, 41}}, 615, 1);
  require(third_y.size() == 2, "cluster cannot span three y segments");

  for (int size = 1; size <= 8; ++size) {
    for (int first = 1; first + size - 1 <= kChamberStrips; ++first) {
      const int last = first + size - 1;
      const auto tp = RPCFirmwareCluster::makeIRPC(123, 0, first + last - 2, 14, 4, 1, size);
      require(tp.isValid() && tp.isIRPC() && tp.detectorType() == RPCFirmwareCluster::kiRPC,
              "full chamber timing and format");
      require(tp.sizeCode() == size && tp.rpcWord() == 0x0007, "iRPC keeps the count outside RPC slots");
      require(xCodeToStrip(tp.xCode(), kChamberStrips) == 0.5 * (first + last), "iRPC half-strip geometry");
      require(tp.stripRange() == std::make_pair(first, last) && tp.size() == size,
              "all 191 iRPC positions and inclusive cluster endpoints");
    }
  }
  for (int bad : {-1, 191, 192, 255}) {
    bool rejected = false;
    try {
      xCodeToStrip(bad, kChamberStrips);
    } catch (const std::out_of_range&) {
      rejected = true;
    }
    require(rejected, "iRPC geometry accepted an out-of-range X code");
  }
  for (int bad : {191, 192, 255})
    require(!RPCFirmwareCluster::makeIRPC(123, 0, bad, 14, 4, 1, 1).isValid(), "invalid chamber x code");
  require(!RPCFirmwareCluster::makeIRPC(123, 0, 191, 14, 4, 1, 2).isValid(), "gap past strip 96");
  for (int bad : {0, 95, 190})
    require(!RPCFirmwareCluster::makeIRPC(123, 0, bad, 14, 4, 1, 3).isValid(), "inconsistent chamber range or parity");
  const auto merged = RPCFirmwareCluster::makeIRPC(123, 0, 95, 14, 4, 1, 2);
  require(merged.xCode() == 95 && merged.stripRange() == std::make_pair(48, 49),
          "strip 48.5 is an ordinary chamber coordinate");
  const auto right = RPCFirmwareCluster::makeIRPC(123, 0, 103, 14, 4, 1, 2);
  require(right.xCode() == 103 && right.stripRange() == std::make_pair(52, 53),
          "strip coordinates above 48 need no offset");
  constexpr int size_codes[] = {0, 0, 1, 1, 2, 2, 3, 3};
  for (int size = 1; size <= 8; ++size) {
    for (int first = 1; first + size - 1 <= rpcfw::kStripsPerRoll; ++first) {
      const int last = first + size - 1;
      for (int roll_code = 1; roll_code <= 5; ++roll_code) {
        for (int phase = 0; phase < 16; ++phase) {
          const int x = first + last - 2;
          const auto tp = RPCFirmwareCluster::makeRPC(123, 0, x, roll_code, phase, size);
          require(tp.isValid() && tp.isRPC() && tp.detectorType() == RPCFirmwareCluster::kRPC && tp.size() == size &&
                      tp.stripRange() == std::make_pair(first, last),
                  "RPC strip count and endpoints are independent of roll code");
          const auto word = tp.rpcWord();
          require(tp.sizeCode() == size_codes[size - 1] && ((word >> 3) & 3) == size_codes[size - 1],
                  "RPC two-bit size group");
          require((word >> 11) == phase && ((word >> 5) & 63) == x && (word & 7) == roll_code,
                  "RPC slot fields overlap or reserved bit is set");
        }
      }
    }
  }
  require(RPCFirmwareCluster::makeRPC(123, 0, 0, 1, 0, 1).rpcWord() == 1, "RPC first roll at X zero");
  for (int bad : {0, 6, 7, 255}) {
    const auto invalid = RPCFirmwareCluster::makeRPC(123, 0, 0, bad, 0, 1);
    require(!invalid.isValid() && invalid.rpcWord() == 0x0007, "RPC invalid roll");
  }
  require(RPCFirmwareCluster::makeRPC(123, 0, 7, 1, 7, 1).rpcWord() == 0x0007, "RPC inconsistent X parity");
  require(!RPCFirmwareCluster::makeRPC(123, 0, 8, 1, 7, 2).isValid(), "RPC even count at strip center");
  require(!RPCFirmwareCluster::makeRPC(123, 0, 8, 1, 7, 9).isValid(), "RPC oversized cluster cannot alias size 7");
  const auto two_rolls = RPCFirmwareCluster::makeRPC(123, 0, 7, 2, 7, 2);
  require(two_rolls.isValid() && two_rolls.size() == 2 && two_rolls.stripRange() == std::make_pair(4, 5),
          "RPC strips 4 and 5 remain two strips across rolls");
  for (int bad : {0, 1, 3, 9})
    require(!RPCFirmwareCluster::makeRPC(123, 0, 7, 1, 7, bad).isValid(), "invalid RPC size or parity");
  for (int bad : {0, 62})
    require(!RPCFirmwareCluster::makeRPC(123, 0, bad, 1, 7, 3).isValid(), "RPC endpoints outside the roll");

  for (int code = 1; code <= 31; ++code) {
    require(RPCFirmwareCluster::makeIRPC(123, 0, 0, code, 0, 0, 1).isValid(), "valid iRPC Y");
    require(yCodeIsSegment(code) == (code % 2 == 1), "odd iRPC Y codes are segment centers");
    require(yCodeToLocalY(160., code) == 5. * (code - 16), "iRPC Y position in cm");
  }
  for (int code : {0, 32, 255}) {
    require(!RPCFirmwareCluster::makeIRPC(123, 0, 0, code, 0, 0, 1).isValid(), "invalid iRPC Y");
    bool rejected = false;
    try {
      yCodeToLocalY(160., code);
    } catch (const std::out_of_range&) {
      rejected = true;
    }
    require(rejected, "invalid iRPC Y cannot be mapped to the center");
  }

  require(packLUTTime(0xAB, 0xF0) == 0xBF, "LUT chronological coarse/fine packing");
  require(packLUTTimeDifference(4, 32, 3, 224) == 0x04, "8-bit HR-LR word difference");
  require(packLUTTimeDifference(3, 224, 4, 32) == 0xFC, "8-bit negative HR-LR word difference");
  require(packLUTTimeDifference(0, 0, 0xffff, 0) == 0x10, "8-bit word subtraction uses coarse low nibble");
  require(std::abs(unpackLUTTimeDifference(0x01) - 0.15625) < 1.e-9, "unpack positive LUT delta");
  require(std::abs(unpackLUTTimeDifference(0xFF) + 0.15625) < 1.e-9, "unpack negative LUT delta");
  require(lookupYSegmentFromDelta(0x00, 100., 17.158, false) == 8, "geometry LUT center");
  const auto tdc = quantizeTdcTime(-0.009765625);
  require(tdc.coarse == 0xffff && tdc.fine == 255, "negative TDC time wrap");
  const auto tdc_edge = quantizeTdcTime(2.5);
  require(tdc_edge.coarse == 1 && tdc_edge.fine == 0, "coarse/fine TDC boundary");
  require(packLUTTime(0xAB, 0x5F) == 0xB5, "LUT four-bit fine packing");
  for (int i = -2400; i < 2400; ++i) {
    const double ta = i * 0.03125;
    const double tb = ta + 3.17;
    const auto a = quantizeTdcTime(ta);
    const auto b = quantizeTdcTime(tb);
    const double dt = unpackLUTTimeDifference(packLUTTimeDifference(a.coarse, a.fine, b.coarse, b.fine));
    require(std::abs(dt - (ta - tb)) < 0.1661, "time difference across coarse/fine wraps");
    const auto encoded = encodeTPTimeHalfTicks(static_cast<int32_t>(std::floor(ta / kHalfTdcFineTickNs)));
    const double expected = 0.625 * std::floor(ta / 0.625);
    require(encoded.bx == static_cast<int>(std::floor((ta + 12.5) / 25.)) && encoded.code < kTPBinsPerBX &&
                std::abs(decodeTPTime(encoded.bx, encoded.code) - expected) < 1.e-9,
            "TP BX/coarse/fine are consistently encoded across BX boundaries");
  }
  for (int bx : {-2, -1, 0, 1, 2}) {
    for (int phase = 0; phase < kTPBinsPerBX; ++phase) {
      const int ticks = bx * kTPBinsPerBX + phase - kTPBinsPerHalfBX;
      const auto encoded = encodeTPTimeHalfTicks(ticks * kHalfTicksPerTPBin);
      require(encoded.bx == bx && encoded.code == phase &&
                  packTPTimeFields(phase / 4, phase % 4) == phase &&
                  decodeTPTime(encoded.bx, encoded.code) == ticks * 0.625,
              "all 40 centered phases must round-trip for positive and negative BX");
    }
  }
  require(packTPTimeFields(4, 1) == 17 && packTPTimeFields(4, 3) == 19 && packTPTimeFields(5, 0) == 20,
          "TP bits [5:2] carry coarse and [1:0] carry fine");
  require(packTPTime(0xA4, 0xC0) == 19 && packTPTime(0xA4, 0xBF) == 18,
          "TP truncates the raw fine counter to two bits");
  for (int code = kTPBinsPerBX; code < 64; ++code) {
    bool rejected = false;
    try {
      decodeTPTime(0, code);
    } catch (const std::out_of_range& error) {
      if (std::string(error.what()).find("iRPC TP phase") == std::string::npos)
        throw;
      rejected = true;
    }
    require(rejected, "unused six-bit iRPC phases must be rejected");
  }

  // Averaging must precede TP truncation, including half-raw-tick values.
  require(packTPMeanTime(0, 0, 0, 127) == 20, "mean just below 0.625 ns floors down without intermediate rounding");
  require(packTPMeanTime(0, 1, 0, 127) == 21, "mean exactly at 0.625 ns");
  require(packTPMeanTime(0xffff, 255, 0, 0) == 19, "negative half-tick floors to minus 0.625 ns");
  require(packTPMeanTime(0, 255, 1, 1) == 24, "HR/LR mean carries into coarse time");
  require(packTPMeanTime(15, 255, 16, 1) == 4, "40 ns becomes BX 2 with centered coarse 1");
  struct TimeCase {
    double time;
    int bx;
    int coarse;
    int fine;
  };
  for (const TimeCase c : {TimeCase{-25., -1, 5, 0},
                           {-12.5001, -1, 9, 3},
                           {-12.5, 0, 0, 0},
                           {-0.001, 0, 4, 3},
                           {0., 0, 5, 0},
                           {12.4999, 0, 9, 3},
                           {12.5, 1, 0, 0},
                           {24.375, 1, 4, 3},
                           {25., 1, 5, 0},
                           {26.25, 1, 5, 2},
                           {40., 2, 1, 0},
                           {41.25, 2, 1, 2},
                           {46.25, 2, 3, 2},
                           {49.999, 2, 4, 3},
                           {50., 2, 5, 0},
                           {81.25, 3, 7, 2}}) {
    const auto encoded = encodeTPTimeHalfTicks(static_cast<int32_t>(std::floor(c.time / kHalfTdcFineTickNs)));
    require(encoded.bx == c.bx && (encoded.code >> 2) == c.coarse && (encoded.code & 3) == c.fine &&
                std::abs(decodeTPTime(encoded.bx, encoded.code) - 0.625 * std::floor(c.time / 0.625)) < 1.e-9,
            "BX/coarse/fine round trip at centered boundaries");
  }
  require(hrlrTimeSumTicks(0xffff, 255, 0, 1) == 0, "signed endpoint times cancel across zero");
  require(hrlrTimeSumTicks(0x7fff, 255, 0x8000, 0) == 16777215,
          "two ends unwrap around the signed 24-bit epoch boundary");
  require(hrlrTimeSumTicks(0xffff, 255, 0, 0) == -1, "two ends unwrap around the unsigned 24-bit counter rollover");
  require(quantizePropagationDelayTicks(2.5) == 256, "propagation calibration uses endpoint fine ticks");
  require(correctedMeanTimeHalfTicks(0, 0, 0, 1, 0) == 1, "odd endpoint sum retains a half-fine-tick");
  require(encodeTPTimeHalfTicks(2559).bx == 0 && encodeTPTimeHalfTicks(2560).bx == 1,
          "exactly +12.5 ns starts BX 1");
  require(encodeTPTimeHalfTicks(-2561).bx == -1 && encodeTPTimeHalfTicks(-2560).bx == 0,
          "exactly -12.5 ns starts BX 0");

  // Raw endpoint words retain half-strip propagation; correct it before
  // earliest-strip selection and before the final 0.625 ns floor.
  for (double delay : {3.7, 4.25, 4.686, 5.1}) {
    for (int i = -1000; i <= 1000; ++i) {
      const double target = i * 0.03125;
      const auto hr = quantizeTdcTime(target + delay - 2.3);
      const auto lr = quantizeTdcTime(target + delay + 2.3);
      const double mean =
          hrlrTimeSumTicks(hr.coarse, hr.fine, lr.coarse, lr.fine) * (kTdcCoarseWidthNs / (2. * kTdcFineBins));
      const auto delay_ticks = quantizePropagationDelayTicks(2. * delay);
      const int32_t corrected = correctedMeanTimeHalfTicks(hr.coarse, hr.fine, lr.coarse, lr.fine, delay_ticks);
      const double quantized_delay = delay_ticks * kTdcFineTickNs / 2.;
      const double expected = 0.625 * std::floor((mean - quantized_delay) / 0.625);
      const int bx = static_cast<int>(std::floor((mean - quantized_delay + 12.5) / 25.));
      require(std::abs(decodeTPTime(bx, packTPMeanTime(hr.coarse, hr.fine, lr.coarse, lr.fine, delay_ticks)) -
                       expected) < 1.e-9 &&
                  encodeTPTimeHalfTicks(corrected).bx == bx,
              "quantized strip delay and endpoint integer time agree across signed BX boundaries");
    }
  }

  // An earlier HR endpoint need not belong to the earliest two-ended mean.
  const IRPCDigi early_hr(1, uint16_t(2), uint16_t(0xffff), uint8_t(0), uint8_t(0));
  const IRPCDigi early_mean(2, uint16_t(0), uint16_t(0), uint8_t(128), uint8_t(0));
  require(IRPCDigiTime(early_hr).timeHR() < IRPCDigiTime(early_mean).timeHR(),
          "test has opposite HR and mean ordering");
  require(hrlrTimeSumTicks(early_mean.coarseHR(), early_mean.fineHR(), early_mean.coarseLR(), early_mean.fineLR()) <
              hrlrTimeSumTicks(early_hr.coarseHR(), early_hr.fineHR(), early_hr.coarseLR(), early_hr.fineLR()),
          "earliest time uses HR plus LR from the same strip");
  for (int i = -2400; i < 2400; ++i) {
    const double mean_time = i * 0.03125;
    const auto hr = quantizeTdcTime(mean_time - 3.125);
    const auto lr = quantizeTdcTime(mean_time + 3.125);
    const double quantized_mean =
        hrlrTimeSumTicks(hr.coarse, hr.fine, lr.coarse, lr.fine) * (kTdcCoarseWidthNs / (2 * kTdcFineBins));
    const double expected = 0.625 * std::floor(quantized_mean / 0.625);
    const int bx = static_cast<int>(std::floor((quantized_mean + 12.5) / 25.));
    require(std::abs(decodeTPTime(bx, packTPMeanTime(hr.coarse, hr.fine, lr.coarse, lr.fine)) - expected) < 1.e-9,
            "two-ended TP time floors correctly across BX and phase boundaries");
    const auto center = quantizeTdcTime(mean_time);
    require(packTPMeanTime(hr.coarse, hr.fine, lr.coarse, lr.fine) ==
                packTPMeanTime(center.coarse, center.fine, center.coarse, center.fine),
            "opposite propagation shifts cancel in the two-ended mean");
  }

  const RPCFirmwareCluster empty;
  require(!empty.isValid() && !empty.isIRPC() && empty.stripRange() == std::make_pair(0, 0),
          "empty word must not enter iRPC geometry");
  for (int coarse = 0; coarse < 16; ++coarse) {
    for (int fine = 0; fine < 4; ++fine) {
      const auto candidate = RPCFirmwareCluster::makeIRPC(123, 0, 0, 1, coarse, fine, 1);
      require(candidate.isValid() == (coarse < 10), "iRPC in-BX coarse codes 10..15 are invalid");
    }
    require(RPCFirmwareCluster::makeRPC(123, 0, 0, 1, coarse, 1).isValid(), "ordinary RPC keeps all 16 sub-BX codes");
  }

  require(!RPCFirmwareCluster::makeIRPC(123, 0, 95, 6, 9, 4, 2).isValid(), "invalid iRPC fine time");
  const auto rpc_cluster = RPCFirmwareCluster::makeRPC(123, 0, 62, 5, 15, 1);
  require(rpc_cluster.isValid() && rpc_cluster.isRPC() && rpc_cluster.subBX() == 15, "valid RPC firmware cluster");
  for (int code = 0; code <= 62; ++code) {
    const auto [left, right] = rpcfw::xCodeToStripSpan(code);
    require(left + right == code + 2 && right - left == (code & 1), "RPC centers and gaps from 0 to 62");
  }
  require(rpcfw::xCodeToStripSpan(-1) == std::make_pair(-1, -1), "negative RPC code");
  require(!RPCFirmwareCluster::makeRPC(123, 0, 63, 1, 8, 2).isValid(), "gap past strip 32");
  for (int bad : {63, 64, 255}) {
    require(!RPCFirmwareCluster::makeRPC(123, 0, bad, 1, 8, 1).isValid(), "RPC invalid x code");
    require(rpcfw::xCodeToStripSpan(bad) == std::make_pair(-1, -1), "RPC invalid center");
  }
  const auto wide = RPCFirmwareCluster::makeRPC(123, 0, 13, 4, 6, 4);
  require(wide.isValid() && wide.stripRange() == std::make_pair(6, 9) &&
              rpcfw::xCodeToStripSpan(wide.xCode()) == std::make_pair(7, 8),
          "RPC cluster endpoints differ from the strips used for center interpolation");
  constexpr int roll_spans[5][2] = {{1, 1}, {1, 2}, {2, 2}, {2, 3}, {3, 3}};
  for (int code = 1; code <= 5; ++code) {
    int first = 0, last = 0;
    require(rpcfw::yCodeToRollSpan(code, first, last) && first == roll_spans[code - 1][0] &&
                last == roll_spans[code - 1][1],
            "RPC one-based Y centers and gaps");
  }
  for (int bad : {-1, 0, 6, 7, 255}) {
    int first = 1, last = 2;
    require(!rpcfw::yCodeToRollSpan(bad, first, last) && first == 1 && last == 2, "invalid RPC Y changed roll span");
  }
  require(rpcfw::validSubBX(15) && !rpcfw::validSubBX(16), "RPC 4-bit sub-BX range");
  IRPCDigi digi(2, uint16_t(0x2345), uint16_t(0x1234), uint8_t(0xCD), uint8_t(0xAB));
  require(digi.strip() == 2 && digi.coarseHR() == 0x1234 && digi.fineLR() == 0xCD, "full double-ended firmware input");

  std::cout << "iRPC firmware encoding regression passed\n";
}
