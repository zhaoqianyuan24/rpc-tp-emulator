/** \file
 *
 *  \author M. Maggi -- INFN Bari
 * \note Prior two-ended RecHit work: Juhee Song, Hanyang University and Vrije Universiteit Brussel.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, Institute of High Energy Physics (IHEP).
*/

#include "RPCRecHitProducer.h"

#include "DataFormats/MuonDetId/interface/RPCDetId.h"
#include "DataFormats/RPCDigi/interface/IRPCDigiTime.h"
#include "DataFormats/RPCRecHit/interface/RPCRecHit.h"
#include "DataFormats/RPCRecHit/interface/RPCRecHitCollection.h"
#include "FWCore/MessageLogger/interface/MessageLogger.h"
#include "FWCore/ParameterSet/interface/ConfigurationDescriptions.h"
#include "FWCore/ParameterSet/interface/ParameterSetDescription.h"
#include "Geometry/RPCGeometry/interface/RPCRoll.h"
#include "Geometry/RPCGeometry/interface/RPCStripGeometry.h"
#include "FWCore/Utilities/interface/Exception.h"
#include "RPCRecHitAlgoFactory.h"

#include <string>
#include <fstream>
#include <cmath>

using namespace edm;
using namespace std;

RPCRecHitProducer::RPCRecHitProducer(const ParameterSet& config)
    : theRPCDigiLabel(consumes<RPCDigiCollection>(config.getParameter<InputTag>("rpcDigiLabel"))),
      theRPCGeomToken(esConsumes()),
      // Get the concrete reconstruction algo from the factory
      theAlgo{RPCRecHitAlgoFactory::get()->create(config.getParameter<string>("recAlgo"),
                                                  config.getParameter<ParameterSet>("recAlgoConfig"))},
      maskSource_(MaskSource::EventSetup),
      deadSource_(MaskSource::EventSetup) {
  const auto irpcInput = config.getUntrackedParameter<InputTag>("irpcDigiLabel", InputTag());
  const auto rpcPhase2Input = config.getUntrackedParameter<InputTag>("rpcPhase2DigiLabel", InputTag());
  useIRPCDigis_ = !irpcInput.label().empty();
  if (useIRPCDigis_ != !rpcPhase2Input.label().empty())
    throw cms::Exception("Configuration") << "RPC and iRPC Phase-2 digi inputs must be configured together";
  if (useIRPCDigis_) {
    theIRPCDigiToken = consumes<IRPCDigiCollection>(irpcInput);
    theRPCPhase2DigiToken = consumes<RPCDigiPhase2Collection>(rpcPhase2Input);
  }
  irpcSignalSpeed_ = config.getUntrackedParameter<double>("irpcSignalPropagationSpeed", 0.572) * 29.9792458;
  irpcEndpointJitter_ =
      config.existsAs<double>("irpcEndpointJitter") ? config.getParameter<double>("irpcEndpointJitter") : 0.05;
  irpcEndpointWalk_ =
      config.existsAs<double>("irpcEndpointWalk") ? config.getParameter<double>("irpcEndpointWalk") : 0.130;
  irpcIntrinsicTimeResolution_ = config.existsAs<double>("irpcIntrinsicTimeResolution")
                                     ? config.getParameter<double>("irpcIntrinsicTimeResolution")
                                     : 0.5;
  if (!std::isfinite(irpcSignalSpeed_) || !(irpcSignalSpeed_ > 0.) || !std::isfinite(irpcEndpointJitter_) ||
      irpcEndpointJitter_ < 0. || !std::isfinite(irpcEndpointWalk_) || irpcEndpointWalk_ < 0. ||
      !std::isfinite(irpcIntrinsicTimeResolution_) || irpcIntrinsicTimeResolution_ < 0.)
    throw cms::Exception("Configuration") << "Invalid iRPC reconstruction speed or uncertainty parameters";
  hrAtPositiveYEnd_ = config.getUntrackedParameter<bool>("irpcHRAtPositiveYEnd", true);

  // Set verbose output
  produces<RPCRecHitCollection>();

  // Get masked- and dead-strip information
  theRPCMaskedStripsObj = std::make_unique<RPCMaskedStrips>();
  theRPCDeadStripsObj = std::make_unique<RPCDeadStrips>();

  const string maskSource = config.getParameter<std::string>("maskSource");
  if (maskSource == "File") {
    maskSource_ = MaskSource::File;
    edm::FileInPath fp = config.getParameter<edm::FileInPath>("maskvecfile");
    std::ifstream inputFile(fp.fullPath().c_str(), std::ios::in);
    if (!inputFile) {
      std::cerr << "Masked Strips File cannot not be opened" << std::endl;
      exit(1);
    }
    while (inputFile.good()) {
      RPCMaskedStrips::MaskItem Item;
      inputFile >> Item.rawId >> Item.strip;
      if (inputFile.good())
        MaskVec.push_back(Item);
    }
    inputFile.close();
  } else {
    theReadoutMaskedStripsToken = esConsumes();
  }

  const string deadSource = config.getParameter<std::string>("deadSource");
  if (deadSource == "File") {
    deadSource_ = MaskSource::File;
    edm::FileInPath fp = config.getParameter<edm::FileInPath>("deadvecfile");
    std::ifstream inputFile(fp.fullPath().c_str(), std::ios::in);
    if (!inputFile) {
      std::cerr << "Dead Strips File cannot not be opened" << std::endl;
      exit(1);
    }
    while (inputFile.good()) {
      RPCDeadStrips::DeadItem Item;
      inputFile >> Item.rawId >> Item.strip;
      if (inputFile.good())
        DeadVec.push_back(Item);
    }
    inputFile.close();
  } else {
    theReadoutDeadStripsToken = esConsumes();
  }
}

void RPCRecHitProducer::beginRun(const edm::Run& r, const edm::EventSetup& setup) {
  // Getting the masked-strip information
  if (maskSource_ == MaskSource::EventSetup) {
    theRPCMaskedStripsObj->MaskVec = setup.getData(theReadoutMaskedStripsToken).MaskVec;
  } else if (maskSource_ == MaskSource::File) {
    std::vector<RPCMaskedStrips::MaskItem>::iterator posVec;
    for (posVec = MaskVec.begin(); posVec != MaskVec.end(); ++posVec) {
      RPCMaskedStrips::MaskItem Item;
      Item.rawId = (*posVec).rawId;
      Item.strip = (*posVec).strip;
      theRPCMaskedStripsObj->MaskVec.push_back(Item);
    }
  }

  // Getting the dead-strip information
  if (deadSource_ == MaskSource::EventSetup) {
    theRPCDeadStripsObj->DeadVec = setup.getData(theReadoutDeadStripsToken).DeadVec;
  } else if (deadSource_ == MaskSource::File) {
    std::vector<RPCDeadStrips::DeadItem>::iterator posVec;
    for (posVec = DeadVec.begin(); posVec != DeadVec.end(); ++posVec) {
      RPCDeadStrips::DeadItem Item;
      Item.rawId = (*posVec).rawId;
      Item.strip = (*posVec).strip;
      theRPCDeadStripsObj->DeadVec.push_back(Item);
    }
  }
}

void RPCRecHitProducer::produce(Event& event, const EventSetup& setup) {
  // Get the RPC Geometry
  auto const& rpcGeom = setup.getData(theRPCGeomToken);

  // Phase-2 reconstruction reads the same native RPC and iRPC digi products
  // that are used by the trigger path.
  Handle<RPCDigiCollection> legacyDigis;
  RPCDigiCollection offlineDigis;
  const RPCDigiCollection* inputDigis = nullptr;
  if (useIRPCDigis_) {
    const auto& rpc = event.get(theRPCPhase2DigiToken);
    for (auto det = rpc.begin(); det != rpc.end(); ++det) {
      const auto id = (*det).first;
      for (auto raw = (*det).second.first; raw != (*det).second.second; ++raw) {
        const double time = 25. * raw->bx() + (25. / 16.) * raw->sbx();
        const int bx = static_cast<int>(std::floor((time + 12.5) / 25.));
        RPCDigi digi(raw->strip(), bx);
        digi.hasTime(true);
        digi.setTime(time);
        offlineDigis.insertDigi(id, digi);
      }
    }
    const auto& irpc = event.get(theIRPCDigiToken);
    for (auto det = irpc.begin(); det != irpc.end(); ++det) {
      const auto id = (*det).first;
      const auto* roll = rpcGeom.roll(id);
      if (roll == nullptr || !roll->isIRPC())
        throw cms::Exception("InvalidIRPCDigiInput") << "Invalid iRPC geometry for DetId " << id;
      for (auto raw = (*det).second.first; raw != (*det).second.second; ++raw) {
        if (raw->strip() < 1 || raw->strip() > roll->nstrips())
          throw cms::Exception("InvalidIRPCDigiInput") << "Invalid strip for DetId " << id;
        // Decode the common endpoint words before propagation and geometry corrections.
        // Keep double precision, reconstruct s along the strip, then map to local y:
        // s = v(LR_t - HR_t)/2; y_local = s H_i/L_i.
        constexpr double fineTick = 2.5 / 256.;
        const IRPCDigiTime endpointTimes(*raw, irpcSignalSpeed_ / 29.9792458);
        const double HR_t = endpointTimes.preciseTimeHR();
        const double LR_t = endpointTimes.preciseTimeLR();
        const rpc::stripgeom::Strip stripGeometry(*roll, raw->strip());
        const double halfPropagation = stripGeometry.halfPropagation(irpcSignalSpeed_);
        const double recoTime = 0.5 * (HR_t + LR_t) - halfPropagation;
        const double alongStrip = (hrAtPositiveYEnd_ ? 1. : -1.) * 0.5 * irpcSignalSpeed_ * (LR_t - HR_t);
        const int bx = static_cast<int>(std::floor((recoTime + 12.5) / 25.));
        RPCDigi digi(raw->strip(), bx);
        digi.hasTime(true);
        digi.setTime(recoTime);
        digi.hasY(true);
        digi.setY(stripGeometry.localY(alongStrip));
        // Current MC: independent endpoint walk and electronics fluctuations.
        // Approximate the fine-TDC rounding by independent uniform errors.
        const double endpointVariance = irpcEndpointJitter_ * irpcEndpointJitter_ +
                                        irpcEndpointWalk_ * irpcEndpointWalk_ + fineTick * fineTick / 12.;
        const double sigmaAlongStrip = irpcSignalSpeed_ * std::sqrt(endpointVariance / 2.);
        digi.setDeltaY(sigmaAlongStrip * stripGeometry.height / stripGeometry.length);
        // Conservative single-strip uncertainty for the selected earliest hit.
        // The intrinsic term is common to strips from the same SimHit, so it
        // must not be divided by sqrt(cluster size).
        digi.setDeltaTime(
            std::sqrt(irpcIntrinsicTimeResolution_ * irpcIntrinsicTimeResolution_ + endpointVariance / 2.));
        offlineDigis.insertDigi(id, digi);
      }
    }
    inputDigis = &offlineDigis;
  } else {
    event.getByToken(theRPCDigiLabel, legacyDigis);
    inputDigis = legacyDigis.product();
  }

  // Pass the EventSetup to the algo
  theAlgo->setES(setup);

  // Create the pointer to the collection which will store the rechits
  auto recHitCollection = std::make_unique<RPCRecHitCollection>();

  // Iterate through all digi collections ordered by LayerId

  for (auto rpcdgIt = inputDigis->begin(); rpcdgIt != inputDigis->end(); ++rpcdgIt) {
    // The layerId
    const RPCDetId& rpcId = (*rpcdgIt).first;

    // Get the GeomDet from the setup
    const RPCRoll* roll = rpcGeom.roll(rpcId);
    if (roll == nullptr) {
      edm::LogError("BadDigiInput") << "Failed to find RPCRoll for ID " << rpcId;
      continue;
    }

    // Get the iterators over the digis associated with this LayerId
    const RPCDigiCollection::Range& range = (*rpcdgIt).second;

    // Getting the roll mask, that includes dead strips, for the given RPCDet
    RollMask mask;
    const int rawId = rpcId.rawId();
    for (const auto& tomask : theRPCMaskedStripsObj->MaskVec) {
      if (tomask.rawId == rawId) {
        const int bit = tomask.strip;
        mask.set(bit - 1);
      }
    }

    for (const auto& tomask : theRPCDeadStripsObj->DeadVec) {
      if (tomask.rawId == rawId) {
        const int bit = tomask.strip;
        mask.set(bit - 1);
      }
    }

    // Call the reconstruction algorithm
    OwnVector<RPCRecHit> recHits = theAlgo->reconstruct(*roll, rpcId, range, mask);

    if (!recHits.empty())  //FIXME: is it really needed?
      recHitCollection->put(rpcId, recHits.begin(), recHits.end());
  }

  event.put(std::move(recHitCollection));
}

void RPCRecHitProducer::fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
  edm::ParameterSetDescription desc;
  {
    edm::ParameterSetDescription psd0;
    desc.add<edm::ParameterSetDescription>("recAlgoConfig", psd0);
  }
  desc.add<std::string>("recAlgo", "RPCRecHitStandardAlgo");
  desc.add<edm::InputTag>("rpcDigiLabel", edm::InputTag("muonRPCDigis"));
  desc.addUntracked<edm::InputTag>("irpcDigiLabel", edm::InputTag());
  desc.addUntracked<edm::InputTag>("rpcPhase2DigiLabel", edm::InputTag());
  desc.addUntracked<double>("irpcSignalPropagationSpeed", 0.572);
  desc.add<double>("irpcEndpointJitter", 0.05);
  desc.add<double>("irpcEndpointWalk", 0.130);
  desc.add<double>("irpcIntrinsicTimeResolution", 0.5);
  desc.addUntracked<bool>("irpcHRAtPositiveYEnd", true);
  desc.add<std::string>("maskSource", "File");
  desc.add<edm::FileInPath>("maskvecfile", edm::FileInPath("RecoLocalMuon/RPCRecHit/data/RPCMaskVec.dat"));
  desc.add<std::string>("deadSource", "File");
  desc.add<edm::FileInPath>("deadvecfile", edm::FileInPath("RecoLocalMuon/RPCRecHit/data/RPCDeadVec.dat"));
  descriptions.addWithDefaultLabel(desc);
}
