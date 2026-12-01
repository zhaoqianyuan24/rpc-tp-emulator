#include <cmath>
#include <cstdint>
#include <iostream>
#include <set>
#include <tuple>
#include "DataFormats/L1TMuonPhase2/interface/RPCFirmwareClusterCollection.h"
#include "DataFormats/RPCDigi/interface/IRPCDigiCollection.h"
#include "DataFormats/RPCDigi/interface/RPCDigiPhase2Collection.h"
#include "DataFormats/RPCRecHit/interface/RPCRecHitCollection.h"
#include "FWCore/Framework/interface/one/EDAnalyzer.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/EventSetup.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/Utilities/interface/Exception.h"

class RPCMigrationValidation : public edm::one::EDAnalyzer<> {
public:
  explicit RPCMigrationValidation(const edm::ParameterSet& c)
      : rpc_(consumes<RPCDigiPhase2Collection>(c.getParameter<edm::InputTag>("rpc"))),
        irpc_(consumes<IRPCDigiCollection>(c.getParameter<edm::InputTag>("irpc"))),
        rechits_(consumes<RPCRecHitCollection>(c.getParameter<edm::InputTag>("rechits"))),
        clusters_(consumes<RPCFirmwareClusterCollection>(c.getParameter<edm::InputTag>("clusters"))) {}

  void analyze(const edm::Event& e, const edm::EventSetup&) override {
    using Key = std::tuple<uint32_t, int, int64_t, int64_t>;
    std::multiset<Key> expected;
    size_t rpcCount = 0;
    for (auto det = e.get(rpc_).begin(); det != e.get(rpc_).end(); ++det)
      if ((*det).first.region() != 0)
        rpcCount += std::distance((*det).second.first, (*det).second.second);
    for (auto det = e.get(irpc_).begin(); det != e.get(irpc_).end(); ++det) {
      const auto id = (*det).first.rawId();
      for (auto d = (*det).second.first; d != (*det).second.second; ++d) {
        if (d->sbxHR() < 0 || d->sbxHR() >= 10 || d->sbxLR() < 0 || d->sbxLR() >= 10 || d->fineHR() < 0 ||
            d->fineHR() >= 256 || d->fineLR() < 0 || d->fineLR() >= 256)
          throw cms::Exception("RPCValidation") << "Invalid iRPC endpoint word";
        const int64_t hr = int64_t(d->bxHR()) * 2560 + d->sbxHR() * 256 + d->fineHR();
        const int64_t lr = int64_t(d->bxLR()) * 2560 + d->sbxLR() * 256 + d->fineLR();
        expected.emplace(id, d->strip(), hr, lr);
      }
    }
    size_t recIRPC = 0, clusterIRPC = 0;
    for (const auto& hit : e.get(rechits_)) {
      const auto id = hit.rpcId();
      if (id.region() != 0 && id.ring() == 1 && id.station() >= 3) {
        if (!std::isfinite(hit.localPosition().x()) || !std::isfinite(hit.localPosition().y()))
          throw cms::Exception("RPCValidation") << "Non-finite iRPC RecHit position";
        ++recIRPC;
      }
    }
    for (const auto& cluster : e.get(clusters_)) {
      if (!cluster.isValid())
        throw cms::Exception("RPCValidation") << "Invalid firmware cluster";
      if (cluster.isIRPC())
        ++clusterIRPC;
    }
    ++events_;
    rpcDigis_ += rpcCount;
    irpcDigis_ += expected.size();
    irpcRecHits_ += recIRPC;
    irpcClusters_ += clusterIRPC;
  }

  void endJob() override {
    std::cout << "RPCMigrationValidation events=" << events_ << " rpcDigis=" << rpcDigis_ << " irpcDigis=" << irpcDigis_
              << " irpcRecHits=" << irpcRecHits_ << " irpcFirmwareClusters=" << irpcClusters_ << std::endl;
    if (events_ == 0 || irpcDigis_ == 0 || irpcRecHits_ == 0 || irpcClusters_ == 0)
      throw cms::Exception("RPCValidation") << "The validation sample did not exercise the full iRPC path";
  }

private:
  edm::EDGetTokenT<RPCDigiPhase2Collection> rpc_;
  edm::EDGetTokenT<IRPCDigiCollection> irpc_;
  edm::EDGetTokenT<RPCRecHitCollection> rechits_;
  edm::EDGetTokenT<RPCFirmwareClusterCollection> clusters_;
  size_t events_{0}, rpcDigis_{0}, irpcDigis_{0}, irpcRecHits_{0}, irpcClusters_{0};
};
DEFINE_FWK_MODULE(RPCMigrationValidation);
