// Stateless RPC conversions for TP validation and EMTF geometry. No detector or event dependencies.
// Map half-strip codes to center neighbors, roll codes to roll pairs and sub-BX codes to validity.
// Out-of-range inputs return sentinels or false. Never infer cluster endpoints from X alone.
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/RPCFirmwareUtils.h"

namespace emtf::phase2::rpcfw {
  std::pair<int, int> xCodeToStripSpan(int x_code) {
    if (x_code < 0 || x_code > 2 * (kStripsPerRoll - 1))
      return {-1, -1};
    const int left = 1 + x_code / 2;
    return {left, left + (x_code & 1)};
  }

  bool yCodeToRollSpan(int y_code, int& first_roll, int& last_roll) {
    if (y_code < 0 || y_code > 4)
      return false;
    if ((y_code & 1) == 0) {
      first_roll = last_roll = y_code / 2 + 1;
    } else {
      first_roll = (y_code + 1) / 2;
      last_roll = first_roll + 1;
    }
    return true;
  }

  bool validSubBX(int subbx) { return subbx >= 0 && subbx < 16; }
}  // namespace emtf::phase2::rpcfw
