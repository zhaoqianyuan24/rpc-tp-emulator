// Exercise Digi time conversions with owned words in memory, independent of geometry and TP producers.
// main returns zero on success and propagates failures to the test runner. Use ns and one-based strips.
#include <cmath>
#include <limits>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

#include "DataFormats/RPCDigi/interface/IRPCDigi.h"
#include "DataFormats/RPCDigi/interface/IRPCDigiTime.h"
#include "DataFormats/RPCDigi/interface/RPCDigiPhase2Time.h"

int main() {
  const IRPCDigi digi(1, -1, 0, 9, 0, 255, 128);
  if (digi.fineLR() != 255 || digi.fineHR() != 128)
    throw std::runtime_error("iRPC fine time must preserve all eight bits");
  IRPCDigiTime decoded(digi, 0.572);
  constexpr double tick = 2.5 / 256.;
  if (std::abs(decoded.timeLR() + tick) > 1.e-7 || std::abs(decoded.timeHR() - 128. * tick) > 1.e-7)
    throw std::runtime_error("iRPC endpoint decoding failed across the zero/BX boundary");
  const double expected = 0.572 * 29.9792458 * (decoded.timeLR() - decoded.timeHR()) / 2.;
  if (std::abs(decoded.coordinateY() - expected) > 1.e-4)
    throw std::runtime_error("iRPC time difference to along-strip distance failed");
  for (const auto& words : {std::pair<uint16_t, uint16_t>{0x7fff, 0x8000}, {0xffff, 0x0000}}) {
    const IRPCDigi raw(1, words.second, words.first, uint8_t(0), uint8_t(255));
    const IRPCDigiTime precise(raw);
    if (std::abs(precise.preciseTimeLR() - precise.preciseTimeHR() - tick) > 1.e-10)
      throw std::runtime_error("paired endpoints are discontinuous at counter rollover");
  }
  for (unsigned word = 0; word < 65536; ++word) {
    const IRPCDigi raw(1, uint16_t(word), uint16_t(word), uint8_t(255), uint8_t(0));
    if (raw.sbxLR() < 0 || raw.sbxLR() > 9 || 10 * raw.bxLR() + raw.sbxLR() != IRPCDigi::signedCoarse(word))
      throw std::runtime_error("coarse word compatibility view failed");
    IRPCDigiTime decodedRaw(raw);
    const double expectedTime = 2.5 * IRPCDigi::signedCoarse(word) + 255. * tick;
    if (decodedRaw.timeLR() != static_cast<float>(expectedTime))
      throw std::runtime_error("native coarse/fine decode failed");
    const IRPCDigi legacy(1, raw.bxLR(), raw.bxHR(), raw.sbxLR(), raw.sbxHR(), 255, 0);
    if (legacy.coarseLR() != word || legacy.coarseHR() != word)
      throw std::runtime_error("legacy endpoint conversion changed the raw word");
  }
  for (int sub = 0; sub < 16; ++sub) {
    RPCDigiPhase2 rpc(1, -1, sub);
    if (RPCDigiPhase2Time(rpc).time() != -25. + sub * (25. / 16.))
      throw std::runtime_error("ordinary RPC precision changed");
  }
  struct CenteredCase {
    double time;
    int bx;
    int subBX;
    double decodedTime;
  };
  const CenteredCase cases[] = {
      {-37.5, -1, -8, -37.5},
      {-25., -1, 0, -25.},
      {std::nextafter(-12.5, -13.), -1, 7, -14.0625},
      {-12.5, 0, -8, -12.5},
      {-12.49, 0, -8, -12.5},
      {-3.5, 0, -3, -4.6875},
      {-3.125, 0, -2, -3.125},
      {-0.01, 0, -1, -1.5625},
      {0., 0, 0, 0.},
      {1.5, 0, 0, 0.},
      {12.49, 0, 7, 10.9375},
      {std::nextafter(12.5, 12.), 0, 7, 10.9375},
      {12.5, 1, -8, 12.5},
      {37.5, 2, -8, 37.5},
  };
  for (const auto& c : cases) {
    const auto [bx, subBX] = RPCDigiPhase2Time::encode(c.time);
    const RPCDigiPhase2 rpc(1, bx, subBX);
    if (bx != c.bx || subBX != c.subBX || RPCDigiPhase2Time(rpc).time() != c.decodedTime)
      throw std::runtime_error("RPC centered encoding failed at " + std::to_string(c.time) + " ns");
  }
  for (int tick = -80; tick <= 80; ++tick) {
    const double t = tick * 1.5625;
    const auto [bx, subBX] = RPCDigiPhase2Time::encode(t);
    if (bx != std::floor((t + 12.5) / 25.) || subBX < -8 || subBX > 7 || 16 * bx + subBX != tick)
      throw std::runtime_error("RPC centered BX changed tick " + std::to_string(tick));
  }
  std::set<RPCDigiPhase2> digis;
  for (double time : {-1., 1., 25.}) {
    const auto [bx, subBX] = RPCDigiPhase2Time::encode(time);
    digis.emplace(13, bx, subBX);
  }
  if (digis.size() != 2)
    throw std::runtime_error("RPC strip 13 must retain one Digi in each of BX 0 and BX 1");
  for (double time : {std::numeric_limits<double>::quiet_NaN(), 1.e12, -1.e12}) {
    try {
      RPCDigiPhase2Time::encode(time);
    } catch (const std::out_of_range&) {
      continue;
    }
    throw std::runtime_error("RPC accepted invalid Digi time " + std::to_string(time) + " ns");
  }
  return 0;
}
