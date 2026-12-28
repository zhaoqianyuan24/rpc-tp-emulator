// Ordinary RPC digitization and reconstruction share this ns/BX conversion.
// Depend only on the Digi format. Keep detector gates and TP packing in their producers.
// encode returns centered BX and signed ticks or throws on invalid input. time also reads legacy phases.
#ifndef DataFormats_RPCDigi_RPCDigiPhase2Time_h
#define DataFormats_RPCDigi_RPCDigiPhase2Time_h

#include <utility>

#include "DataFormats/RPCDigi/interface/RPCDigiPhase2.h"

class RPCDigiPhase2Time {
public:
  // Copy the borrowed word so decoding does not depend on the collection lifetime. No validation.
  RPCDigiPhase2Time(const RPCDigiPhase2& adigi);

  // Return the stored time in ns without modifying the word or reassigning BX. No exceptions.
  float time();

  // Map finite ns to a 25 ns BX and a signed tick in [-8, 7] without changing caller state.
  // Throws std::out_of_range for nonfinite input or BX outside int32_t. Propagate to the producer.
  static std::pair<int, int> encode(double time_ns);

private:
  RPCDigiPhase2 theDigi;
};

#endif
