// Test-only EDM source for native RPC inputs. A borrowed geometry fixes endpoint delays in ns.
// produce transfers both collections to the event or throws on incompatible geometry.
// Never feed these artificial edge cases to physics validation.
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

#include "DataFormats/MuonDetId/interface/RPCDetId.h"
#include "DataFormats/RPCDigi/interface/IRPCDigiCollection.h"
#include "DataFormats/RPCDigi/interface/RPCDigiPhase2Collection.h"
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/IRPCFirmwareUtils.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/EventSetup.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/Framework/interface/stream/EDProducer.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/Utilities/interface/Exception.h"
#include "Geometry/Records/interface/MuonGeometryRecord.h"
#include "Geometry/RPCGeometry/interface/RPCGeometry.h"
#include "Geometry/RPCGeometry/interface/RPCRoll.h"
#include "Geometry/RPCGeometry/interface/RPCStripGeometry.h"

// Synthetic inputs exercise independent rolls, a cluster across strips 48 and 49,
// over-capacity BXs, and a cluster whose hits straddle the BX boundary.
class RPCFirmwareSyntheticDigis : public edm::stream::EDProducer<> {
public:
  explicit RPCFirmwareSyntheticDigis(const edm::ParameterSet&)
      : geometryToken_(esConsumes<RPCGeometry, MuonGeometryRecord>()) {
    produces<IRPCDigiCollection>();
    produces<RPCDigiPhase2Collection>("RPC");
  }

  void produce(edm::Event& event, const edm::EventSetup& setup) override {
    const auto& geometry = setup.getData(geometryToken_);
    std::vector<const RPCRoll*> rolls;
    for (const auto* roll : geometry.rolls()) {
      if (roll->isIRPC() && roll->nstrips() >= 96)
        rolls.push_back(roll);
      if (rolls.size() == 2)
        break;
    }
    if (rolls.size() != 2)
      throw cms::Exception("TestFailure") << "Test requires two 96-strip iRPC rolls";

    auto digis = std::make_unique<IRPCDigiCollection>();
    const auto add = [&](const RPCRoll* roll, int strip, double correctedTime) {
      constexpr double speed = 0.572 * 29.9792458;
      const rpc::stripgeom::Strip stripGeometry(*roll, strip);
      const double endpointTime = correctedTime + stripGeometry.halfPropagation(speed);
      const auto word = emtf::phase2::irpc::quantizeTdcTime(endpointTime);
      digis->insertDigi(roll->id(), IRPCDigi(strip, word.coarse, word.coarse, word.fine, word.fine));
    };
    for (const auto& hit : std::vector<std::pair<int, double>>{
             {2, -1.3}, {10, -0.12}, {11, 0.08}, {20, 1.2}, {30, 2.2}, {40, 3.2}, {50, 4.2}, {55, 5.2}, {70, 26.2}})
      add(rolls[0], hit.first, hit.second);
    add(rolls[1], 5, 1.2);
    add(rolls[1], 48, 2.0);
    add(rolls[1], 49, 2.1);
    event.put(std::move(digis));

    // Three hits cover two strip numbers. The earliest hit shares strip 4 with the other roll.
    auto rpc = std::make_unique<RPCDigiPhase2Collection>();
    const RPCDetId firstRoll(1, 2, 3, 1, 1, 1, 1);
    const RPCDetId secondRoll(1, 2, 3, 1, 1, 1, 2);
    rpc->insertDigi(firstRoll, RPCDigiPhase2(4, 0, 0));
    rpc->insertDigi(secondRoll, RPCDigiPhase2(4, 0, -1));
    rpc->insertDigi(secondRoll, RPCDigiPhase2(5, 0, 1));
    event.put(std::move(rpc), "RPC");
  }

private:
  edm::ESGetToken<RPCGeometry, MuonGeometryRecord> geometryToken_;
};

DEFINE_FWK_MODULE(RPCFirmwareSyntheticDigis);
