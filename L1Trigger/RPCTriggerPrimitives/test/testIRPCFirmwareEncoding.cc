#include <iostream>
#include <stdexcept>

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
    int partition = 0;
  };
  const auto earliest_roll_seed = rpcfw::findIRPCClusters(
      std::vector<TestIRPCHit>{{10, 0, 410, 0}, {11, 0, 430, 0}, {20, 15, -41, 1}, {21, 15, -20, 1}}, 615, 1);
  require(earliest_roll_seed.size() == 2 && earliest_roll_seed.front().front().x_strip == 20 &&
              earliest_roll_seed.front().front().partition == 1 && earliest_roll_seed.front().size() == 2,
          "earliest corrected hit seeds the roll before y/strip order");
  const auto distinct_partitions =
      rpcfw::findIRPCClusters(std::vector<TestIRPCHit>{{1, 4, 0, 0}, {2, 4, 20, 1}}, 615, 1);
  require(distinct_partitions.size() == 2, "clusters do not cross 48-strip readout partitions");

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

  require(xCodeToLocalStripSpan(4) == std::make_pair(2, 2), "strip 2 code");
  require(xCodeToLocalStripSpan(5) == std::make_pair(2, 3), "gap 2|3 code");
  require(xCodeToLocalStripSpan(6) == std::make_pair(3, 3), "strip 3 code");
  require(xCodeToLocalStripSpan(1).first < 0, "invalid x code");

  require(yCodeIsSegment(0), "y segment 0");
  require(!yCodeIsSegment(1), "y gap 0|1");
  require(yCodeIsSegment(30), "y segment 15");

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
    require(encoded.bx == static_cast<int>(std::floor(ta / 25.)) && (encoded.code & 0xf) < 10 &&
                std::abs(decodeTPTime(encoded.bx, encoded.code) - expected) < 1.e-9,
            "TP BX/coarse/fine are consistently encoded across BX boundaries");
  }
  require(packTPTime(0xAB, 0xC0) == 0x3B, "TP two-bit fine packing");
  require(packTPTime(0xAB, 0xBF) == 0x2B, "TP high-two-bit fine packing");

  // Averaging must precede TP truncation, including half-raw-tick values.
  require(packTPMeanTime(0, 0, 0, 127) == 0, "mean just below 0.625 ns floors down without intermediate rounding");
  require(packTPMeanTime(0, 1, 0, 127) == 0x10, "mean exactly at 0.625 ns");
  require(packTPMeanTime(0xffff, 255, 0, 0) == 0x39, "negative half-tick floors to minus 0.625 ns");
  require(packTPMeanTime(0, 255, 1, 1) == 1, "HR/LR mean carries into coarse time");
  require(packTPMeanTime(15, 255, 16, 1) == 6, "40 ns becomes BX 1 plus 15 ns");
  struct TimeCase {
    double time;
    int bx;
    int coarse;
    int fine;
  };
  for (const TimeCase c : {TimeCase{-25., -1, 0, 0},
                           {-0.001, -1, 9, 3},
                           {0., 0, 0, 0},
                           {24.375, 0, 9, 3},
                           {25., 1, 0, 0},
                           {26.25, 1, 0, 2},
                           {40., 1, 6, 0},
                           {41.25, 1, 6, 2},
                           {46.25, 1, 8, 2},
                           {49.999, 1, 9, 3},
                           {50., 2, 0, 0},
                           {81.25, 3, 2, 2}}) {
    const auto encoded = encodeTPTimeHalfTicks(static_cast<int32_t>(std::floor(c.time / kHalfTdcFineTickNs)));
    require(encoded.bx == c.bx && (encoded.code & 0xf) == c.coarse && ((encoded.code >> 4) & 3) == c.fine &&
                std::abs(decodeTPTime(encoded.bx, encoded.code) - 0.625 * std::floor(c.time / 0.625)) < 1.e-9,
            "BX/coarse/fine round trip at 25 ns and 40 ns boundaries");
  }
  require(hrlrTimeSumTicks(0xffff, 255, 0, 1) == 0, "signed endpoint times cancel across zero");
  require(hrlrTimeSumTicks(0x7fff, 255, 0x8000, 0) == 16777215,
          "two ends unwrap around the signed 24-bit epoch boundary");
  require(hrlrTimeSumTicks(0xffff, 255, 0, 0) == -1, "two ends unwrap around the unsigned 24-bit counter rollover");
  require(quantizePropagationDelayTicks(2.5) == 256, "propagation calibration uses endpoint fine ticks");
  require(correctedMeanTimeHalfTicks(0, 0, 0, 1, 0) == 1, "odd endpoint sum retains a half-fine-tick");
  require(encodeTPTimeHalfTicks(5120).bx == 1 && (encodeTPTimeHalfTicks(5120).code & 0xf) == 0,
          "exactly 25 ns starts the next BX");
  require(encodeTPTimeHalfTicks(8448).bx == 1 && (encodeTPTimeHalfTicks(8448).code & 0xf) == 6 &&
              (encodeTPTimeHalfTicks(8448).code >> 4) == 2,
          "41.25 ns is BX 1, coarse 6, fine 2");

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
      const int bx = static_cast<int>(std::floor((mean - quantized_delay) / 25.));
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
    const int bx = static_cast<int>(std::floor(quantized_mean / 25.));
    require(std::abs(decodeTPTime(bx, packTPMeanTime(hr.coarse, hr.fine, lr.coarse, lr.fine)) - expected) < 1.e-9,
            "two-ended TP time floors correctly across BX and phase boundaries");
    const auto center = quantizeTdcTime(mean_time);
    require(packTPMeanTime(hr.coarse, hr.fine, lr.coarse, lr.fine) ==
                packTPMeanTime(center.coarse, center.fine, center.coarse, center.fine),
            "opposite propagation shifts cancel in the two-ended mean");
  }

  RPCFirmwareCluster cluster(123, 0, 5, 6, 9, 2, 3, 1);
  require(cluster.isValid(), "valid firmware cluster");
  for (int coarse = 0; coarse < 16; ++coarse) {
    for (int fine = 0; fine < 4; ++fine) {
      const RPCFirmwareCluster candidate(123, 0, 2, 0, coarse, fine, 1, 0);
      require(candidate.isValid() == (coarse < 10), "iRPC in-BX coarse codes 10..15 are invalid");
    }
    require(RPCFirmwareCluster::makeRPC(123, 0, 2, 0, coarse, 1).isValid(), "ordinary RPC keeps all 16 sub-BX codes");
  }

  require(!RPCFirmwareCluster(123, 0, 97, 6, 9, 2, 3, 1).isValid(), "invalid x range");
  const auto rpc_cluster = RPCFirmwareCluster::makeRPC(123, 0, 64, 4, 15, 3);
  require(rpc_cluster.isValid() && rpc_cluster.isRPC() && rpc_cluster.subBX() == 15, "valid RPC firmware cluster");
  require(rpcfw::xCodeToStripSpan(2) == std::make_pair(1, 1), "RPC first strip center code");
  require(rpcfw::xCodeToStripSpan(3) == std::make_pair(1, 2), "RPC first strip gap code");
  require(rpcfw::xCodeToStripSpan(64) == std::make_pair(32, 32), "RPC last strip center code");
  int first_roll = 0;
  int last_roll = 0;
  require(rpcfw::yCodeToRollSpan(2, first_roll, last_roll) && first_roll == 2 && last_roll == 2,
          "RPC middle roll code");
  require(rpcfw::yCodeToRollSpan(3, first_roll, last_roll) && first_roll == 2 && last_roll == 3, "RPC roll gap code");
  require(rpcfw::validSubBX(15) && !rpcfw::validSubBX(16), "RPC 4-bit sub-BX range");
  IRPCDigi digi(2, uint16_t(0x2345), uint16_t(0x1234), uint8_t(0xCD), uint8_t(0xAB));
  require(digi.strip() == 2 && digi.coarseHR() == 0x1234 && digi.fineLR() == 0xCD, "full double-ended firmware input");

  std::cout << "iRPC firmware encoding regression passed\n";
}
