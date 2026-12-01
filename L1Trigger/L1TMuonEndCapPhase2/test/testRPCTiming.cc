#include <cmath>
#include <iostream>
#include <stdexcept>

#include "L1Trigger/L1TMuonEndCapPhase2/interface/EMTFTypes.h"
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/RPCTimingUtils.h"

namespace {
  void require(bool condition, const char* message) {
    if (!condition)
      throw std::runtime_error(message);
  }
}  // namespace

int main() {
  using emtf::phase2::rpc::encodeIRPCTime;
  require(encodeIRPCTime(26.25) == 2, "26.25 ns must encode as 2");
  require(encodeIRPCTime(25.) == 0, "25 ns must wrap to 0");
  require(encodeIRPCTime(-1.25) == 38, "negative phase must wrap to unsigned code");
  require(encodeIRPCTime(-25.) == 0, "negative exact BX must wrap to 0");

  for (int code = 0; code < 40; ++code) {
    const double edge = code * 0.625;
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

  // Center-aligned BX and positive phase must reconstruct the lower-edge
  // time with less than one bin of error inside accepted 20 ns gates.
  for (int bx = -5; bx <= 5; ++bx) {
    for (int tick = -999; tick <= 999; ++tick) {
      const double time = 25. * bx + tick / 100.;
      const int code = encodeIRPCTime(time);
      const int assigned_bx = static_cast<int>(std::round(time / 25.));
      const double decoded = 25. * assigned_bx + (code < 20 ? code : code - 40) * 0.625;
      require(decoded <= time + 1.e-10 && time - decoded < 0.625 + 1.e-10,
              "BX/phase reconstruction error exceeds one bin");
    }
  }
  std::cout << "RPC timing regression passed: bin edges, periodicity, signed legacy and 6-bit storage, BX decoding\n";
}
