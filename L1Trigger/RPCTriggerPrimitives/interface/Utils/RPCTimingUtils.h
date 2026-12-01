/**
 * \file
 * \brief RPC/iRPC trigger primitive timing encoding.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group,
 *         Institute of High Energy Physics (IHEP).
 */
#ifndef L1Trigger_RPCTriggerPrimitives_RPCTimingUtils_h
#define L1Trigger_RPCTriggerPrimitives_RPCTimingUtils_h

#include <algorithm>
#include <cmath>

namespace emtf::phase2::rpc {
  // Unsigned phase code, independent of the digitizer's center-aligned BX.
  // This approximates the iRPC timing word with 40 bins in a 25 ns period.
  inline int encodeIRPCTime(double time_ns) {
    double phase_ns = std::fmod(time_ns, 25.);
    if (phase_ns < 0.)
      phase_ns += 25.;
    return std::clamp(static_cast<int>(std::floor(phase_ns / 0.625)), 0, 39);
  }
}  // namespace emtf::phase2::rpc

#endif
