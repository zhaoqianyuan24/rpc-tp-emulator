/**
 * \file
 * \brief Reference for checking the iRPC firmware phase against floating-point times.
 * Tests pass times in ns and receive a phase or std::invalid_argument.
 * Keep geometry, event state and production integer BX assignment outside this reference.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group,
 *         Institute of High Energy Physics (IHEP).
 */
#ifndef L1Trigger_RPCTriggerPrimitives_RPCTimingUtils_h
#define L1Trigger_RPCTriggerPrimitives_RPCTimingUtils_h

#include <cmath>
#include <stdexcept>

namespace emtf::phase2::rpc {
  // Quantize before shifting the origin, so rounding cannot move a hit just below a boundary.
  // A finite time by value gives a phase in 0..39. Reject nonfinite input without touching caller state.
  inline int encodeIRPCTime(double time_ns) {
    if (!std::isfinite(time_ns))
      throw std::invalid_argument("Cannot encode a nonfinite iRPC time in ns");
    constexpr int binsPerBX = 40;
    constexpr int halfBX = binsPerBX / 2;
    const int bin = static_cast<int>(std::floor(std::fmod(time_ns, 25.) / 0.625));
    return (bin + halfBX + binsPerBX) % binsPerBX;
  }
}  // namespace emtf::phase2::rpc

#endif
