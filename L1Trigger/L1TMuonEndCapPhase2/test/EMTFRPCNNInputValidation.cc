// cmsRun checks the EMTF timing features and graph inputs using synthetic hits in the current event.
// The test owns no detector data. It consumes the EMTF configuration and publishes hits and tracks.
// Invalid words or graph outputs propagate as cms::Exception. Keep the test independent of digitization.
#include <map>
#include <memory>
#include <vector>

#include "FWCore/Framework/interface/ConsumesCollector.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/EventSetup.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/Framework/interface/stream/EDProducer.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/Utilities/interface/Exception.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/EMTFContext.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/Utils/RPCNNFeatureUtils.h"

class EMTFRPCNNInputValidation : public edm::stream::EDProducer<> {
public:
  explicit EMTFRPCNNInputValidation(const edm::ParameterSet& cfg)
      : context_(cfg.getParameter<edm::ParameterSet>("emtfConfig"), consumesCollector()),
        track_token_(produces<emtf::phase2::EMTFTrackCollection>()),
        hit_token_(produces<emtf::phase2::EMTFHitCollection>()) {}

  void produce(edm::Event& event, const edm::EventSetup& setup) override {
    using namespace emtf::phase2;
    context_.update(event, setup);

    EMTFHitCollection hits(3);
    for (unsigned int i = 0; i < hits.size(); ++i) {
      hits[i].setId(i);
      hits[i].setSubsystem(L1TMuon::kRPC);
      hits[i].setFlagValid(true);
      hits[i].setBx(1);
    }
    hits[0].setStation(1);
    hits[0].setRing(2);
    hits[0].setBx(0);
    hits[0].setEmtfTime(8);  // RPC, 0 ns
    hits[1].setStation(3);
    hits[1].setRing(1);
    hits[1].setEmtfTime(22);  // iRPC, 26.25 ns
    hits[2].setStation(4);
    hits[2].setRing(1);
    hits[2].setBx(2);
    hits[2].setEmtfTime(6);  // iRPC, 41.25 ns

    track_t track{};
    track.valid = 1;
    track.quality = 10;
    track.site_mask[5] = track.site_mask[7] = track.site_mask[8] = 1;
    track.site_segs[5] = 10;
    track.site_segs[7] = 11;
    track.site_segs[8] = 12;
    const std::map<int, int> links{{10, 0}, {11, 1}, {12, 2}};
    const auto timing = rpcnn::makeTimingFeatures(track, links, hits, 0, true);
    for (unsigned int i = 0; i < timing.size(); ++i)
      track.rpc_nn_time_features[i] = timing[i];

    EMTFTrackCollection output;
    for (bool displaced : {false, true}) {
      std::vector<track_t> tracks{track};
      context_.parameter_assignment_layer_.apply(displaced, tracks);
      if (context_.config_.rpc_nn_timing_en_ &&
          (tracks[0].pt_address.to_int() != 216 || tracks[0].rels_address.to_int() != 3)) {
        throw cms::Exception("RPCNNValidation") << "Test graph did not receive expected 48 inputs";
      }
      context_.output_layer_.apply(1, 1, 0, links, tracks, displaced, output);
    }
    if (output.size() != 2)
      throw cms::Exception("RPCNNValidation") << "Expected prompt and displaced tracks";
    for (const auto& out : output) {
      const auto& stored = out.rpcNNTimeFeatures();
      if (stored.size() != timing.size())
        throw cms::Exception("RPCNNValidation") << "Missing stored timing vector";
      for (unsigned int i = 0; i < timing.size(); ++i)
        if (stored[i] != timing[i])
          throw cms::Exception("RPCNNValidation") << "Stored timing value differs at " << i;
      if (out.modelFeatures().size() != (context_.config_.rpc_nn_timing_en_ ? 48 : 40))
        throw cms::Exception("RPCNNValidation") << "Unexpected network input dimension";
    }
    event.emplace(track_token_, std::move(output));
    event.emplace(hit_token_, std::move(hits));
  }

private:
  emtf::phase2::EMTFContext context_;
  const edm::EDPutTokenT<emtf::phase2::EMTFTrackCollection> track_token_;
  const edm::EDPutTokenT<emtf::phase2::EMTFHitCollection> hit_token_;
};
DEFINE_FWK_MODULE(EMTFRPCNNInputValidation);
