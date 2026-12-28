// Standalone regression for the EMTF segment and iRPC timing helpers. No events or geometry services.
// Compare the TP encoder with a floating-point reference in ns. Report mismatches through runtime_error.
#include <cmath>
#include <iostream>
#include <stdexcept>

#include "L1Trigger/L1TMuonEndCapPhase2/interface/EMTFTypes.h"
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/IRPCFirmwareUtils.h"
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/RPCTimingUtils.h"

namespace {
  void require(bool condition, const char* message) {
    if (!condition)
      throw std::runtime_error(message);
  }
}  // namespace

int main() {
  using emtf::phase2::rpc::encodeIRPCTime;
  using namespace emtf::phase2::irpc;
  require(encodeIRPCTime(26.25) == 22, "26.25 ns must encode as phase 22");
  require(encodeIRPCTime(-1.25) == 18, "negative times just before the center have phases below 20");
  require(encodeIRPCTime(-12.5) == 0 && encodeIRPCTime(12.5) == 0, "each BX begins at phase zero");
  require(encodeIRPCTime(0.) == 20 && encodeIRPCTime(-25.) == 20, "BX centers must encode as phase 20");

  for (int code = 0; code < kTPBinsPerBX; ++code) {
    const double edge = (code - kTPBinsPerHalfBX) * 0.625;
    require(encodeIRPCTime(edge) == code, "wrong bin at lower edge");
    require(encodeIRPCTime(edge + 0.624) == code, "quantization must floor");
    for (int period = -5; period <= 5; ++period)
      require(encodeIRPCTime(edge + period * 25.) == code, "wrong 25 ns periodicity");
  }

  // Exercise the actual segment field used by SectorProcessor, not a copy
  // of its declared type. The previous ap_int<4> fails for codes >= 8.
  emtf::phase2::segment_t segment{};
  for (int value = -8; value <= 63; ++value) {
    segment.time = value;
    require(segment.time.to_int() == value, "segment time truncates TP timing");
  }

  // Cover the full BX, including the outer 2.5 ns on either side of the ordinary RPC gate.
  for (int bx = -5; bx <= 5; ++bx) {
    for (int tick = -1250; tick < 1250; ++tick) {
      const double time = 25. * bx + tick / 100.;
      const auto half_ticks = static_cast<int32_t>(std::floor(time / kHalfTdcFineTickNs));
      const auto encoded = encodeTPTimeHalfTicks(half_ticks);
      require(encoded.bx == bx && encoded.code == encodeIRPCTime(time), "TP and reference phase disagree");
      const double decoded = decodeTPTime(encoded.bx, encoded.code);
      require(decoded <= time + 1.e-10 && time - decoded < 0.625 + 1.e-10,
              "BX/phase reconstruction error exceeds one bin");
    }
  }
  std::cout << "RPC timing regression passed: bin edges, periodicity, signed legacy and 6-bit storage, BX decoding\n";
}
