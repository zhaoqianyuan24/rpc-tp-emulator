/**
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, Institute of High Energy Physics (IHEP).
 */
#include <algorithm>
#include <tuple>
#include <vector>
#include "DataFormats/MuonDetId/interface/RPCDetId.h"
#include "FWCore/Framework/interface/stream/EDProducer.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/ParameterSet/interface/ConfigurationDescriptions.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/ParameterSet/interface/ParameterSetDescription.h"
#include "FWCore/Utilities/interface/InputTag.h"
#include "DataFormats/L1TMuonPhase2/interface/RPCFirmwareClusterCollection.h"

class RPCTPCollectionMerger : public edm::stream::EDProducer<> {
public:
  explicit RPCTPCollectionMerger(const edm::ParameterSet& config) {
    for (const auto& input : config.getParameter<std::vector<edm::InputTag>>("Inputs"))
      tokens_.push_back(consumes<RPCFirmwareClusterCollection>(input));
    produces<RPCFirmwareClusterCollection>();
  }

  static void fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
    edm::ParameterSetDescription desc;
    desc.add<std::vector<edm::InputTag>>("Inputs")->setComment("RPC firmware cluster collections to merge");
    descriptions.addWithDefaultLabel(desc);
  }

  void produce(edm::Event& event, const edm::EventSetup&) override {
    auto output = std::make_unique<RPCFirmwareClusterCollection>();
    for (const auto& token : tokens_) {
      const auto& input = event.get(token);
      output->insert(output->end(), input.begin(), input.end());
    }
    // Reproduce the combined producer's GroupKey order, preserving seed order.
    const auto key = [](const RPCFirmwareCluster& cluster) {
      const RPCDetId id(cluster.rawId());
      return std::make_tuple(cluster.isIRPC() ? id.rawId() : id.chamberId().rawId(),
                             cluster.isIRPC() ? 0 : static_cast<int>(cluster.bx()));
    };
    std::stable_sort(output->begin(), output->end(), [&](const auto& a, const auto& b) { return key(a) < key(b); });
    event.put(std::move(output));
  }

private:
  std::vector<edm::EDGetTokenT<RPCFirmwareClusterCollection>> tokens_;
};
DEFINE_FWK_MODULE(RPCTPCollectionMerger);
