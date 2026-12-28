// TrackFinder owns the collector and its firmware token. No RecHit products or geometry are needed.
// collect(event, bxMap) appends valid RPC/iRPC words by shifted BX. Missing products propagate as CMSSW errors.
// RPCData keeps the unshifted BX and encoded position. Sector metadata must not overwrite them.
#ifndef L1Trigger_L1TMuonEndCapPhase2_RPCTPCollector_h
#define L1Trigger_L1TMuonEndCapPhase2_RPCTPCollector_h

#include "L1Trigger/L1TMuonEndCapPhase2/interface/EMTFfwd.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/EMTFTypes.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/DAQ/SubsystemTags.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/DAQ/TPCollectors.h"

namespace emtf::phase2 {

  class RPCTPCollector : public TPCollector {
  public:
    // Borrow the TrackFinder context for its lifetime and register one TP consumption during construction.
    explicit RPCTPCollector(const EMTFContext&, edm::ConsumesCollector&);

    ~RPCTPCollector() override = default;

    // Borrow the event and append once to the caller-owned map. Invalid words raise cms::Exception.
    void collect(const edm::Event&, BXTPCMap&) const final;

  private:
    const EMTFContext& context_;

    const edm::EDGetTokenT<RPCTag::firmware_cluster_collection_type> firmware_input_token_;
  };

}  // namespace emtf::phase2

#endif  // L1Trigger_L1TMuonEndCapPhase2_RPCTPCollector_h
