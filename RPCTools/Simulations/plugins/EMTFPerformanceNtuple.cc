#include <cstdint>
#include <vector>

#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/MakerMacros.h"
#include "FWCore/Framework/interface/one/EDAnalyzer.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/ServiceRegistry/interface/Service.h"
#include "CommonTools/UtilAlgos/interface/TFileService.h"
#include "DataFormats/L1TMuonPhase2/interface/EMTFTrack.h"
#include "DataFormats/HepMCCandidate/interface/GenParticle.h"
#include "TTree.h"

class RPCToolsEMTFPerformanceNtuple : public edm::one::EDAnalyzer<edm::one::SharedResources> {
public:
  explicit RPCToolsEMTFPerformanceNtuple(const edm::ParameterSet& config)
      : tracksToken_(consumes<l1t::phase2::EMTFTrackCollection>(config.getParameter<edm::InputTag>("tracks"))),
        particlesToken_(consumes<reco::GenParticleCollection>(config.getParameter<edm::InputTag>("particles"))) {
    usesResource(TFileService::kSharedResource);
    edm::Service<TFileService> fs;
    events_ = fs->make<TTree>("events", "EMTF event counts");
    tracks_ = fs->make<TTree>("tracks", "EMTF candidates and raw features");
    particles_ = fs->make<TTree>("particles", "Generator particles; no track truth matching applied");
    for (auto* tree : {events_, tracks_, particles_}) {
      tree->Branch("run", &run_);
      tree->Branch("lumi", &lumi_);
      tree->Branch("event", &event_);
    }
    events_->Branch("n_tracks", &nTracks_);
    events_->Branch("n_particles", &nParticles_);
    tracks_->Branch("track_index", &index_);
    tracks_->Branch("valid", &valid_);
    tracks_->Branch("unconstrained", &unconstrained_);
    tracks_->Branch("endcap", &endcap_);
    tracks_->Branch("sector", &sector_);
    tracks_->Branch("bx", &bx_);
    tracks_->Branch("pt_code", &ptCode_);
    tracks_->Branch("q_code", &qCode_);
    tracks_->Branch("d0_code", &d0Code_);
    tracks_->Branch("quality", &quality_);
    tracks_->Branch("features_raw", &features_);
    tracks_->Branch("rpc_time_features", &timing_);
    tracks_->Branch("site_hits", &siteHits_);
    tracks_->Branch("site_mask", &siteMask_);
    particles_->Branch("gen_index", &index_);
    particles_->Branch("pdg_id", &pdg_);
    particles_->Branch("status", &status_);
    particles_->Branch("charge", &charge_);
    particles_->Branch("pt", &pt_);
    particles_->Branch("eta", &eta_);
    particles_->Branch("phi", &phi_);
    particles_->Branch("mass", &mass_);
    particles_->Branch("vx", &vx_);
    particles_->Branch("vy", &vy_);
    particles_->Branch("vz", &vz_);
  }

  void analyze(const edm::Event& event, const edm::EventSetup&) override {
    run_ = event.id().run();
    lumi_ = event.luminosityBlock();
    event_ = event.id().event();
    const auto& tracks = event.get(tracksToken_);
    const auto& particles = event.get(particlesToken_);
    nTracks_ = tracks.size();
    nParticles_ = particles.size();
    events_->Fill();
    index_ = 0;
    for (const auto& track : tracks) {
      valid_ = track.valid();
      unconstrained_ = track.unconstrained();
      endcap_ = track.endcap();
      sector_ = track.sector();
      bx_ = track.bx();
      ptCode_ = track.emtfPt();
      qCode_ = track.emtfQ();
      d0Code_ = track.emtfD0();
      quality_ = track.emtfQuality();
      features_.assign(track.modelFeatures().begin(), track.modelFeatures().end());
      timing_.assign(track.rpcNNTimeFeatures().begin(), track.rpcNNTimeFeatures().end());
      siteHits_.assign(track.siteHits().begin(), track.siteHits().end());
      siteMask_.assign(track.siteMask().begin(), track.siteMask().end());
      tracks_->Fill();
      ++index_;
    }
    index_ = 0;
    for (const auto& particle : particles) {
      pdg_ = particle.pdgId();
      status_ = particle.status();
      charge_ = particle.charge();
      pt_ = particle.pt();
      eta_ = particle.eta();
      phi_ = particle.phi();
      mass_ = particle.mass();
      vx_ = particle.vx();
      vy_ = particle.vy();
      vz_ = particle.vz();
      particles_->Fill();
      ++index_;
    }
  }

private:
  edm::EDGetTokenT<l1t::phase2::EMTFTrackCollection> tracksToken_;
  edm::EDGetTokenT<reco::GenParticleCollection> particlesToken_;
  TTree *events_, *tracks_, *particles_;
  uint32_t run_ = 0, lumi_ = 0;
  unsigned long long event_ = 0;
  int nTracks_ = 0, nParticles_ = 0, index_ = 0;
  int endcap_ = 0, sector_ = 0, bx_ = 0, ptCode_ = 0, qCode_ = 0, d0Code_ = 0, quality_ = 0;
  bool valid_ = false, unconstrained_ = false;
  std::vector<int> features_, timing_, siteHits_, siteMask_;
  int pdg_ = 0, status_ = 0;
  double charge_ = 0., pt_ = 0., eta_ = 0., phi_ = 0., mass_ = 0., vx_ = 0., vy_ = 0., vz_ = 0.;
};

DEFINE_FWK_MODULE(RPCToolsEMTFPerformanceNtuple);
