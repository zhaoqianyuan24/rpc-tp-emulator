/**
 * \file
 * TP consumers use pure RPC strip, roll and time conversions before geometry lookup.
 * Return indices by value or through borrowed roll outputs. Invalid codes yield a sentinel or false.
 * Keep geometry and clustering out of these helpers. Only the full TP can recover cluster endpoints.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group,
 *         Institute of High Energy Physics (IHEP).
 */
#ifndef L1Trigger_RPCTriggerPrimitives_RPCFirmwareUtils_h
#define L1Trigger_RPCTriggerPrimitives_RPCFirmwareUtils_h

#include <utility>

namespace emtf::phase2::rpcfw {

  constexpr int kRolls = 3;
  constexpr int kStripsPerRoll = 32;

  // Return the one-based strips bracketing the center for interpolation, independent of cluster size.
  // X codes 0..62 alternate between centers and gaps. Invalid input returns (-1,-1) without throwing.
  std::pair<int, int> xCodeToStripSpan(int x_code);

  // A roll center is even-coded; a gap between adjacent rolls is odd-coded.
  bool yCodeToRollSpan(int y_code, int& first_roll, int& last_roll);

  // Firmware TP timing is a 4-bit sub-BX word, in 1.5625 ns units.
  bool validSubBX(int subbx);

}  // namespace emtf::phase2::rpcfw

#endif
