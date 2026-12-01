#include <cmath>
#include <utility>
#include <stdexcept>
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
  return 0;
}
