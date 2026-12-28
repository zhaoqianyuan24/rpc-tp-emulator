/**
 * \file
 * Validation reads borrowed simulation products and geometry, never feeds EMTF.
 * analyze writes ROOT rows in cm and ns. Framework errors abort invalid input.
 * TP size counts strips. size_code preserves the RPC group or iRPC count. rpc_word is -1 outside RPC.
 * Keep raw X codes (RPC 0..62, iRPC 0..190) for comparison with the link format.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, IHEP.
 */
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <string>
#include "CommonTools/UtilAlgos/interface/TFileService.h"
#include "CondFormats/DataRecord/interface/RPCStripNoisesRcd.h"
#include "CondFormats/RPCObjects/interface/RPCStripNoises.h"
#include "DataFormats/Common/interface/DetSetVector.h"
#include "DataFormats/L1TMuonPhase2/interface/RPCFirmwareClusterCollection.h"
#include "DataFormats/RPCDigi/interface/IRPCDigiCollection.h"
#include "DataFormats/RPCDigi/interface/RPCDigiPhase2Collection.h"
#include "DataFormats/RPCRecHit/interface/RPCRecHitCollection.h"
#include "FWCore/Framework/interface/one/EDAnalyzer.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/EventSetup.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/ServiceRegistry/interface/Service.h"
#include "FWCore/Utilities/interface/Exception.h"
#include "Geometry/RPCGeometry/interface/RPCGeometry.h"
#include "Geometry/RPCGeometry/interface/RPCRoll.h"
#include "Geometry/RPCGeometry/interface/RPCChamber.h"
#include "Geometry/RPCGeometry/interface/RPCStripGeometry.h"
#include "Geometry/Records/interface/MuonGeometryRecord.h"
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/IRPCFirmwareUtils.h"
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/RPCFirmwareUtils.h"
#include "SimDataFormats/RPCDigiSimLink/interface/RPCDigiSimLink.h"
#include "SimDataFormats/Track/interface/SimTrackContainer.h"
#include "SimDataFormats/TrackingHit/interface/PSimHitContainer.h"
#include "TTree.h"

class RPCTPPerformanceNtuple : public edm::one::EDAnalyzer<edm::one::SharedResources> {
public:
  explicit RPCTPPerformanceNtuple(const edm::ParameterSet& config)
      : simToken_(consumes<edm::PSimHitContainer>(edm::InputTag("g4SimHits", "MuonRPCHits"))),
        trackToken_(consumes<edm::SimTrackContainer>(edm::InputTag("g4SimHits"))),
        rpcToken_(consumes<RPCDigiPhase2Collection>(edm::InputTag("simMuonRPCDigisPhase2"))),
        irpcToken_(consumes<IRPCDigiCollection>(edm::InputTag("simMuonIRPCDigis"))),
        recToken_(consumes<RPCRecHitCollection>(edm::InputTag("rpcRecHits"))),
        tpToken_(consumes<RPCFirmwareClusterCollection>(edm::InputTag("simRpcTriggerPrimitiveDigisForEMTF"))),
        rpcLinkToken_(consumes<Links>(edm::InputTag("simMuonRPCDigisPhase2", "RPCDigiPhase2SimLink"))),
        irpcLinkToken_(consumes<Links>(edm::InputTag("simMuonIRPCDigis", "IRPCDigiSimLink"))),
        geometryToken_(esConsumes<RPCGeometry, MuonGeometryRecord>()),
        noiseToken_(esConsumes<RPCStripNoises, RPCStripNoisesRcd>()),
        velocity_(config.getParameter<double>("signalPropagationSpeed") * 29.9792458),
        primaryPdgId_(config.getUntrackedParameter<int>("primaryPdgId", 13)),
        requireSinglePrimary_(config.getUntrackedParameter<bool>("requireSinglePrimary", true)) {
    usesResource(TFileService::kSharedResource);
    edm::Service<TFileService> fs;
    if (!fs.isAvailable())
      throw cms::Exception("Configuration") << "RPCTPPerformanceNtuple requires TFileService";
    events_ = tree(*fs, "events");
    truth_ = tree(*fs, "truth");
    digis_ = tree(*fs, "digi");
    links_ = tree(*fs, "links");
    rec_ = tree(*fs, "rechit");
    tp_ = tree(*fs, "tp");
    calibration_ = tree(*fs, "calibration");
    primaries_ = tree(*fs, "primaries");
    for (auto* t : {events_, truth_, links_, primaries_}) {
      t->Branch("track", &row_.track);
      t->Branch("pdg", &row_.pdg);
      t->Branch("primary", &row_.primary);
      t->Branch("tof", &row_.tof);
    }
    for (auto* t : {events_, truth_, digis_, rec_, tp_}) {
      t->Branch("x", &row_.x);
      t->Branch("y", &row_.y);
      t->Branch("cx", &row_.cx);
      t->Branch("cy", &row_.cy);
      t->Branch("time", &row_.time);
    }
    for (auto* t : {truth_, digis_, links_, rec_, tp_}) {
      t->Branch("strip", &row_.strip);
      t->Branch("bx", &row_.bx);
    }
    for (auto* t : {truth_, digis_, calibration_}) {
      t->Branch("height", &row_.height);
      t->Branch("length", &row_.length);
      t->Branch("x0", &row_.x0);
      t->Branch("slope", &row_.slope);
    }
    for (auto* t : {rec_, tp_}) {
      t->Branch("first", &row_.first);
      t->Branch("size", &row_.size);
    }
    rec_->Branch("xx", &row_.xx);
    rec_->Branch("xy", &row_.xy);
    rec_->Branch("yy", &row_.yy);
    rec_->Branch("time_error", &row_.timeError);
    tp_->Branch("last", &row_.last);
    tp_->Branch("size_code", &row_.sizeCode);
    tp_->Branch("rpc_word", &row_.rpcWord);
    tp_->Branch("x_code", &row_.xCode);
    tp_->Branch("y_code", &row_.yCode);
    tp_->Branch("coarse", &row_.coarse);
    tp_->Branch("fine", &row_.fine);
    for (auto field : std::initializer_list<std::pair<const char*, int*>>{{"bx_hr", &row_.bxHR},
                                                                          {"bx_lr", &row_.bxLR},
                                                                          {"sbx_hr", &row_.sbxHR},
                                                                          {"sbx_lr", &row_.sbxLR},
                                                                          {"fine_hr", &row_.fineHR},
                                                                          {"fine_lr", &row_.fineLR}})
      digis_->Branch(field.first, field.second);
    digis_->Branch("time_hr", &row_.timeHR);
    digis_->Branch("time_lr", &row_.timeLR);
    events_->Branch("n_primary", &row_.nPrimary);
    events_->Branch("n_sim", &row_.nSim);
    events_->Branch("n_digi", &row_.nDigi);
    events_->Branch("n_rechit", &row_.nRec);
    events_->Branch("n_tp", &row_.nTP);
  }

  void analyze(const edm::Event& event, const edm::EventSetup& setup) override {
    const auto& geometry = setup.getData(geometryToken_);
    timeRefs_.clear();
    for (const auto& item : setup.getData(noiseToken_).getVNoise())
      timeRefs_.try_emplace(item.dpid, item.time);
    std::map<unsigned int, const SimTrack*> primary;
    for (const auto& track : event.get(trackToken_))
      if ((primaryPdgId_ == 0 || std::abs(track.type()) == std::abs(primaryPdgId_)) && track.genpartIndex() >= 0)
        primary.emplace(track.trackId(), &track);
    if (primary.empty() || (requireSinglePrimary_ && primary.size() != 1))
      throw cms::Exception("RPCPerformance")
          << "Unexpected number of selected generator-associated primaries: " << primary.size();
    const auto* particle = primary.size() == 1 ? primary.begin()->second : nullptr;
    singlePrimary_ = particle != nullptr;
    pt_ = particle ? particle->momentum().pt() : 0.;
    eta_ = particle ? particle->momentum().eta() : 0.;
    phi_ = particle ? particle->momentum().phi() : 0.;
    for (const auto& item : primary) {
      const auto& track = *item.second;
      row_ = Row{};
      row_.run = event.id().run();
      row_.lumi = event.luminosityBlock();
      row_.event = event.id().event();
      row_.singlePrimary = singlePrimary_;
      row_.primary = 1;
      row_.track = track.trackId();
      row_.pdg = track.type();
      row_.pt = track.momentum().pt();
      row_.eta = track.momentum().eta();
      row_.phi = track.momentum().phi();
      primaries_->Fill();
    }
    int nSim = 0, nDigi = 0, nRec = 0, nTP = 0;
    if (!calibrationWritten_) {
      for (const auto* roll : geometry.rolls()) {
        if (roll->id().region() == 0)
          continue;
        base(event, roll->id());
        stripGeometry(*roll, 1);
        calibration_->Fill();
      }
      calibrationWritten_ = true;
    }
    for (const auto& hit : event.get(simToken_)) {
      const RPCDetId id(hit.detUnitId());
      if (id.region() == 0)
        continue;
      base(event, id);
      ++nSim;
      const auto& roll = checkedRoll(geometry, id);
      row_.track = hit.trackId();
      row_.pdg = hit.particleType();
      row_.primary = primary.count(hit.trackId());
      row_.tof = hit.timeOfFlight();
      row_.time = row_.tof - row_.timeRef;
      row_.strip = roll.specificTopology().channel(hit.entryPoint()) + 1;
      stripGeometry(roll, row_.strip);
      point(geometry, id, hit.localPosition());
      truth_->Fill();
    }
    const auto& rpc = event.get(rpcToken_);
    for (auto det = rpc.begin(); det != rpc.end(); ++det) {
      const auto id = (*det).first;
      if (id.region() == 0)
        continue;
      for (auto d = (*det).second.first; d != (*det).second.second; ++d) {
        base(event, id);
        ++nDigi;
        const auto& roll = checkedRoll(geometry, id);
        row_.strip = d->strip();
        row_.bx = d->bx();
        row_.coarse = d->sbx();
        row_.sbxHR = d->sbx();
        row_.time = 25. * d->bx() + (25. / 16.) * d->sbx();
        stripGeometry(roll, d->strip());
        point(geometry, id, rpc::stripgeom::localPoint(roll, d->strip(), 0.));
        digis_->Fill();
      }
    }
    const auto& irpc = event.get(irpcToken_);
    for (auto det = irpc.begin(); det != irpc.end(); ++det) {
      const auto id = (*det).first;
      for (auto d = (*det).second.first; d != (*det).second.second; ++d) {
        base(event, id);
        ++nDigi;
        const auto& roll = checkedRoll(geometry, id);
        row_.strip = d->strip();
        row_.bx = d->bx();
        row_.bxHR = d->bxHR();
        row_.bxLR = d->bxLR();
        row_.sbxHR = d->sbxHR();
        row_.sbxLR = d->sbxLR();
        row_.fineHR = d->fineHR();
        row_.fineLR = d->fineLR();
        row_.timeHR = 25. * d->bxHR() + 2.5 * d->sbxHR() + (2.5 / 256.) * d->fineHR();
        row_.timeLR = 25. * d->bxLR() + 2.5 * d->sbxLR() + (2.5 / 256.) * d->fineLR();
        stripGeometry(roll, d->strip());
        const double along = velocity_ * (row_.timeLR - row_.timeHR) / 2.;
        const double y = along * row_.height / row_.length;
        row_.time = (row_.timeHR + row_.timeLR - row_.length / velocity_) / 2.;
        point(geometry, id, rpc::stripgeom::localPoint(roll, d->strip(), y));
        digis_->Fill();
      }
    }
    for (const auto* token : {&rpcLinkToken_, &irpcLinkToken_})
      for (const auto& set : event.get(*token))
        for (const auto& link : set) {
          const RPCDetId id(link.getDetUnitId());
          if (id.region() == 0)
            continue;
          base(event, id);
          row_.strip = link.getStrip();
          row_.bx = static_cast<int32_t>(link.getBx());
          row_.track = link.getTrackId();
          row_.pdg = link.getParticleType();
          row_.primary = primary.count(link.getTrackId());
          row_.tof = link.getTimeOfFlight();
          links_->Fill();
        }
    for (const auto& hit : event.get(recToken_)) {
      const auto id = hit.rpcId();
      if (id.region() == 0)
        continue;
      base(event, id);
      ++nRec;
      row_.first = hit.firstClusterStrip();
      row_.size = hit.clusterSize();
      row_.bx = hit.BunchX();
      row_.time = hit.time();
      row_.timeError = hit.timeError();
      row_.xx = hit.localPositionError().xx();
      row_.xy = hit.localPositionError().xy();
      row_.yy = hit.localPositionError().yy();
      point(geometry, id, hit.localPosition());
      rec_->Fill();
    }
    for (const auto& tp : event.get(tpToken_)) {
      if (!tp.isValid())
        throw cms::Exception("RPCPerformance") << "Cannot analyze invalid or unsupported TP for DetId " << tp.rawId()
                                               << " in event " << event.id() << ". Regenerate TPs from Digis.";
      const RPCDetId id(tp.rawId());
      base(event, id);
      ++nTP;
      row_.size = tp.size();
      row_.sizeCode = tp.sizeCode();
      row_.rpcWord = tp.isRPC() ? tp.rpcWord() : -1;
      row_.bx = tp.bx();
      const auto [first, last] = tp.stripRange();
      row_.first = first;
      row_.last = last;
      row_.xCode = tp.xCode();
      row_.yCode = tp.yCode();
      row_.coarse = tp.timeCoarse();
      row_.fine = tp.timeFine();
      const auto& roll = checkedRoll(geometry, id);
      if (tp.isIRPC()) {
        const uint8_t word = emtf::phase2::irpc::packTPTimeFields(tp.timeCoarse(), tp.timeFine());
        row_.time = emtf::phase2::irpc::decodeTPTime(tp.bx(), word);
        point(geometry, id, emtf::phase2::irpc::decodeLocalPoint(roll, row_.xCode, tp.yCode()));
      } else {
        row_.time = 25. * tp.bx() + tp.subBX() * (25. / 16.) - 12.5;
        const auto span = emtf::phase2::rpcfw::xCodeToStripSpan(tp.xCode());
        int firstRoll = 0, lastRoll = 0;
        if (!emtf::phase2::rpcfw::yCodeToRollSpan(tp.yCode(), firstRoll, lastRoll))
          throw cms::Exception("RPCPerformance") << "Invalid RPC y code";
        const auto get = [&](int number) {
          const RPCDetId other(id.region(), id.ring(), id.station(), id.sector(), id.layer(), id.subsector(), number);
          const auto& target = checkedRoll(geometry, other);
          return target.surface().toGlobal(rpc::stripgeom::localPoint(target, (span.first + span.second) / 2., 0.));
        };
        const auto a = get(firstRoll), b = get(lastRoll);
        const GlobalPoint gp((a.x() + b.x()) / 2., (a.y() + b.y()) / 2., (a.z() + b.z()) / 2.);
        point(geometry, id, roll.surface().toLocal(gp));
      }
      tp_->Fill();
    }
    row_ = Row{};
    row_.run = event.id().run();
    row_.lumi = event.luminosityBlock();
    row_.event = event.id().event();
    row_.pt = pt_;
    row_.eta = eta_;
    row_.phi = phi_;
    row_.pdg = particle ? particle->type() : 0;
    row_.track = particle ? particle->trackId() : 0;
    row_.nPrimary = primary.size();
    row_.singlePrimary = singlePrimary_;
    row_.nSim = nSim;
    row_.nDigi = nDigi;
    row_.nRec = nRec;
    row_.nTP = nTP;
    events_->Fill();
  }

private:
  using Links = edm::DetSetVector<RPCDigiSimLink>;
  struct Row {
    uint32_t run = 0, lumi = 0, rawid = 0, chamber = 0;
    unsigned long long event = 0;
    int region = 0, station = 0, ring = 0, roll = 0, tech = 0;
    int track = 0, pdg = 0, primary = 0, strip = 0, bx = 0, first = 0, last = 0, size = 0;
    int bxHR = 0, bxLR = 0, sbxHR = 0, sbxLR = 0, fineHR = 0, fineLR = 0;
    int xCode = 0, yCode = 0, coarse = 0, fine = 0;
    int sizeCode = 0, rpcWord = -1;
    int nPrimary = 0, nSim = 0, nDigi = 0, nRec = 0, nTP = 0, singlePrimary = 0;
    double pt = 0., eta = 0., phi = 0., tof = 0., timeRef = 0., time = 0.;
    double x = 0., y = 0., cx = 0., cy = 0., height = 0., length = 0., x0 = 0., slope = 0.;
    double xx = 0., xy = 0., yy = 0., timeError = 0., timeHR = 0., timeLR = 0.;
  } row_;
  TTree* tree(TFileService& fs, const char* name) {
    auto* t = fs.make<TTree>(name, name);
    t->Branch("single_primary_valid", &row_.singlePrimary);
    t->Branch("run", &row_.run);
    t->Branch("lumi", &row_.lumi);
    t->Branch("event", &row_.event);
    t->Branch("rawid", &row_.rawid);
    t->Branch("chamber", &row_.chamber);
    t->Branch("region", &row_.region);
    t->Branch("station", &row_.station);
    t->Branch("ring", &row_.ring);
    t->Branch("roll", &row_.roll);
    t->Branch("tech", &row_.tech);
    t->Branch("pt", &row_.pt);
    t->Branch("eta", &row_.eta);
    t->Branch("phi", &row_.phi);
    t->Branch("time_ref", &row_.timeRef);
    return t;
  }
  void base(const edm::Event& e, const RPCDetId& id) {
    row_ = Row{};
    row_.run = e.id().run();
    row_.lumi = e.luminosityBlock();
    row_.event = e.id().event();
    row_.singlePrimary = singlePrimary_;
    row_.rawid = id.rawId();
    row_.chamber = id.chamberId().rawId();
    row_.region = id.region();
    row_.station = id.station();
    row_.ring = id.ring();
    row_.roll = id.roll();
    row_.tech = id.region() != 0 && id.ring() == 1 && id.station() >= 3;
    row_.pt = pt_;
    row_.eta = eta_;
    row_.phi = phi_;
    row_.timeRef = timeRefs_.at(id.rawId());
  }
  const RPCRoll& checkedRoll(const RPCGeometry& g, const RPCDetId& id) const {
    const auto* roll = g.roll(id);
    if (roll == nullptr)
      throw cms::Exception("RPCPerformance") << "No roll for " << id;
    return *roll;
  }
  void stripGeometry(const RPCRoll& roll, int strip) {
    const rpc::stripgeom::Strip g(roll, strip);
    row_.height = g.height;
    row_.length = g.length;
    row_.x0 = rpc::stripgeom::localPoint(roll, strip, 0.).x();
    row_.slope = (rpc::stripgeom::localPoint(roll, strip, g.height / 2.).x() -
                  rpc::stripgeom::localPoint(roll, strip, -g.height / 2.).x()) /
                 g.height;
  }
  void point(const RPCGeometry& g, const RPCDetId& id, const LocalPoint& p) {
    row_.x = p.x();
    row_.y = p.y();
    const auto gp = checkedRoll(g, id).surface().toGlobal(p);
    const auto* chamber = g.chamber(id.chamberId());
    if (chamber == nullptr)
      throw cms::Exception("RPCPerformance") << "No chamber for " << id;
    const auto cp = chamber->surface().toLocal(gp);
    row_.cx = cp.x();
    row_.cy = cp.y();
  }

  edm::EDGetTokenT<edm::PSimHitContainer> simToken_;
  edm::EDGetTokenT<edm::SimTrackContainer> trackToken_;
  edm::EDGetTokenT<RPCDigiPhase2Collection> rpcToken_;
  edm::EDGetTokenT<IRPCDigiCollection> irpcToken_;
  edm::EDGetTokenT<RPCRecHitCollection> recToken_;
  edm::EDGetTokenT<RPCFirmwareClusterCollection> tpToken_;
  edm::EDGetTokenT<Links> rpcLinkToken_, irpcLinkToken_;
  edm::ESGetToken<RPCGeometry, MuonGeometryRecord> geometryToken_;
  edm::ESGetToken<RPCStripNoises, RPCStripNoisesRcd> noiseToken_;
  double velocity_;
  int primaryPdgId_;
  bool requireSinglePrimary_;
  bool singlePrimary_ = false;
  double pt_ = 0., eta_ = 0., phi_ = 0.;
  bool calibrationWritten_ = false;
  std::map<uint32_t, double> timeRefs_;
  TTree *events_, *truth_, *digis_, *links_, *rec_, *tp_, *calibration_, *primaries_;
};
DEFINE_FWK_MODULE(RPCTPPerformanceNtuple);
