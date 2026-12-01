/**
 * \file
 * \brief RPC trigger primitive code conversion.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group,
 *         Institute of High Energy Physics (IHEP).
 */
#ifndef L1Trigger_RPCTriggerPrimitives_RPCFirmwareUtils_h
#define L1Trigger_RPCTriggerPrimitives_RPCFirmwareUtils_h

#include <utility>

namespace emtf::phase2::rpcfw {

  constexpr int kRolls = 3;
  constexpr int kStripsPerRoll = 32;

  // Current software codes 2..64 represent 32 strip centers and 31 gaps.
  std::pair<int, int> xCodeToStripSpan(int x_code);

  // A roll center is even-coded; a gap between adjacent rolls is odd-coded.
  bool yCodeToRollSpan(int y_code, int& first_roll, int& last_roll);

  // Firmware TP timing is a 4-bit sub-BX word, in 1.5625 ns units.
  bool validSubBX(int subbx);

}  // namespace emtf::phase2::rpcfw

#endif
