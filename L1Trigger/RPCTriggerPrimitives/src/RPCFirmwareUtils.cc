#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/RPCFirmwareUtils.h"

namespace emtf::phase2::rpcfw {
  std::pair<int, int> xCodeToStripSpan(int x_code) {
    if (x_code < 2 || x_code > 64)
      return {-1, -1};
    if ((x_code & 1) == 0) {
      const int strip = x_code / 2;
      return {strip, strip};
    }
    const int first = x_code / 2;
    return {first, first + 1};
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
