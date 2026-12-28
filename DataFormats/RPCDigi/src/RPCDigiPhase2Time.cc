// Implement the RPCDigiPhase2Time contract for signal, noise and archived words.
// Only the Digi format sets the tick size. Report invalid BX values to callers and never apply a trigger gate.
#include "DataFormats/RPCDigi/interface/RPCDigiPhase2Time.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>

namespace {
  constexpr int ticksPerBX = 16;
  constexpr double bxPeriodNs = 25.;
  constexpr double tickNs = bxPeriodNs / ticksPerBX;
}  // namespace

RPCDigiPhase2Time::RPCDigiPhase2Time(const RPCDigiPhase2& adigi) : theDigi(adigi) {}

float RPCDigiPhase2Time::time() {
  return bxPeriodNs * theDigi.bx() + tickNs * theDigi.sbx();
}

std::pair<int, int> RPCDigiPhase2Time::encode(double time_ns) {
  // Shift by 12.5 ns in whole ticks so a time just below a boundary cannot round into the next BX.
  const double tick = std::floor(time_ns / tickNs);
  const double bx = std::floor((tick + ticksPerBX / 2) / ticksPerBX);
  if (!(bx >= std::numeric_limits<int32_t>::min() && bx <= std::numeric_limits<int32_t>::max()))
    throw std::out_of_range("Cannot encode RPC Digi time " + std::to_string(time_ns) + " ns in a 32-bit BX");
  return {static_cast<int>(bx), static_cast<int>(tick - ticksPerBX * bx)};
}
