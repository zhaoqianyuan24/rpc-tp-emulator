#include "Geometry/RPCGeometry/interface/RPCRoll.h"
#include "Geometry/RPCGeometry/interface/RPCStripGeometry.h"
#include "Geometry/RPCGeometry/interface/RPCRollSpecs.h"
#include "SimMuon/RPCDigitizer/src/IRPCSimModelTiming.h"
#include "DataFormats/RPCDigi/interface/IRPCDigi.h"
#include "SimMuon/RPCDigitizer/src/RPCSimSetUp.h"

#include "SimMuon/RPCDigitizer/src/RPCSynchronizer.h"
#include "Geometry/CommonTopologies/interface/RectangularStripTopology.h"
#include "Geometry/CommonTopologies/interface/TrapezoidalStripTopology.h"
#include "Geometry/RPCGeometry/interface/RPCGeomServ.h"

#include <cmath>

#include "FWCore/Framework/interface/Frameworkfwd.h"
#include "FWCore/Framework/interface/EventSetup.h"
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"

#include "SimDataFormats/TrackingHit/interface/PSimHitContainer.h"
#include "SimDataFormats/TrackingHit/interface/PSimHit.h"
#include "Geometry/RPCGeometry/interface/RPCGeometry.h"
#include "Geometry/Records/interface/MuonGeometryRecord.h"
#include "DataFormats/MuonDetId/interface/RPCDetId.h"

#include <cstring>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <cstdlib>
#include <utility>
#include <map>
#include <algorithm>
#include <tuple>
#include <cstdint>

#include "CLHEP/Random/RandFlat.h"
#include "CLHEP/Random/RandPoissonQ.h"
#include "CLHEP/Random/RandGaussQ.h"

#include "FWCore/MessageLogger/interface/MessageLogger.h"

namespace {
  // CERN 904 measured iRPC cluster size distribution (RE3/1, FEB v2r2, 40 fC, 7100 V).
  // Bins: cluster size 1,2,3,4,5,6,7 ; mean = 2.96
  const double kClsCounts[7] = {200., 850., 2480., 830., 70., 20., 8.};

  struct EndpointWord {
    uint16_t coarse;
    uint8_t fine;
  };

  EndpointWord encodeEndpoint(double time) {
    constexpr double fineTick = 2.5 / 256.;
    const auto ticks = static_cast<int64_t>(std::llround(time / fineTick));
    int64_t coarse = ticks / 256;
    int64_t fine = ticks % 256;
    if (fine < 0) {
      fine += 256;
      --coarse;
    }
    return {static_cast<uint16_t>(coarse), static_cast<uint8_t>(fine)};
  }

  IRPCDigi endpointDigi(int strip, double HR_t, double LR_t) {
    const auto hr = encodeEndpoint(HR_t);
    const auto lr = encodeEndpoint(LR_t);
    return IRPCDigi(strip, lr.coarse, hr.coarse, lr.fine, hr.fine);
  }

}  // namespace

IRPCSimModelTiming::IRPCSimModelTiming(const edm::ParameterSet& config) : RPCSim(config) {
  aveEff = config.getParameter<double>("averageEfficiency");
  aveCls = config.getParameter<double>("averageClusterSize");
  resRPC = config.getParameter<double>("timeResolution");
  timOff = config.getParameter<double>("timingRPCOffset");
  dtimCs = config.getParameter<double>("deltatimeAdjacentStrip");
  resEle = config.getParameter<double>("timeJitter");
  irpcElectronicsJitter_ = config.getParameter<double>("iRPCElectronicsJitter");
  irpcTimeWalk_ = config.getParameter<double>("iRPCTimeWalk");
  sspeed = config.getParameter<double>("signalPropagationSpeed");
  lbGate = config.getParameter<double>("linkGateWidth");
  rpcdigiprint = config.getParameter<bool>("printOutDigitizer");

  rate = config.getParameter<double>("rate");
  nbxing = config.getParameter<int>("nBXing");
  gate = config.getParameter<double>("gate");
  frate = config.getParameter<double>("fRate");
  eledig = config.getParameter<bool>("digitizeElectrons");

  // Build CDFs from the measured distributions
  clsProbCdf_.resize(7);
  double sum = 0;
  for (int i = 0; i < 7; ++i)
    sum += kClsCounts[i];
  double run = 0;
  for (int i = 0; i < 7; ++i) {
    run += kClsCounts[i] / sum;
    clsProbCdf_[i] = run;
  }

  if (rpcdigiprint) {
    edm::LogInfo("iRPC digitizer parameters") << "Average Efficiency        = " << aveEff;
    edm::LogInfo("iRPC digitizer parameters") << "iRPC Time Resolution      = " << resRPC << " ns";
    edm::LogInfo("iRPC digitizer parameters") << "Signal propagation speed  = " << sspeed << " x c";
  }

  _rpcSync = new RPCSynchronizer(config);
}

IRPCSimModelTiming::~IRPCSimModelTiming() { delete _rpcSync; }

int IRPCSimModelTiming::sampleClusterSize(CLHEP::HepRandomEngine* engine) const {
  double r = CLHEP::RandFlat::shoot(engine);
  for (size_t i = 0; i < clsProbCdf_.size(); ++i) {
    if (r <= clsProbCdf_[i])
      return int(i) + 1;
  }
  return int(clsProbCdf_.size());
}

int IRPCSimModelTiming::LeftRightNeighbour(const RPCRoll& roll, const LocalPoint& hit_pos, int strip) {
  const double posX = roll.strip(hit_pos) - static_cast<int>(roll.strip(hit_pos));
  return (posX > 0.5) ? 1 : 0;
}

void IRPCSimModelTiming::simulate(const RPCRoll* roll,
                                  const edm::PSimHitContainer& rpcHits,
                                  CLHEP::HepRandomEngine* engine) {
  _rpcSync->setRPCSimSetUp(getRPCSimSetUp());
  theRpcDigiSimLinks.clear();
  theDetectorHitMap.clear();
  theRpcDigiSimLinks = RPCDigiSimLinks(roll->id().rawId());

  RPCDetId rpcId = roll->id();

  const Topology& topology = roll->specs()->topology();

  for (edm::PSimHitContainer::const_iterator _hit = rpcHits.begin(); _hit != rpcHits.end(); ++_hit) {
    if (!eledig && _hit->particleType() == 11)
      continue;

    const LocalPoint& entr = _hit->entryPoint();
    const double localYHit = _hit->localPosition().y();

    std::vector<float> veff = (getRPCSimSetUp())->getEff(rpcId.rawId());

    int centralStrip = topology.channel(entr) + 1;
    float fire = CLHEP::RandFlat::shoot(engine);

    if (fire >= veff[centralStrip - 1])
      continue;

    // ---- strip-direction (x) cluster: sample size from measured distribution,
    //      expand outward from the central strip
    int clsize = this->sampleClusterSize(engine);
    std::vector<int> cls;
    cls.push_back(centralStrip);
    if (clsize > 1) {
      int fstrip = centralStrip, lstrip = centralStrip;
      for (int cl = 0; cl < (clsize - 1) / 2; cl++) {
        if (centralStrip - cl - 1 >= 1) {
          fstrip = centralStrip - cl - 1;
          cls.push_back(fstrip);
        }
        if (centralStrip + cl + 1 <= roll->nstrips()) {
          lstrip = centralStrip + cl + 1;
          cls.push_back(lstrip);
        }
      }
      if (clsize % 2 == 0) {
        int lr = LeftRightNeighbour(*roll, entr, centralStrip);
        if (lr == 1) {
          if (lstrip < roll->nstrips()) {
            lstrip++;
            cls.push_back(lstrip);
          }
        } else {
          if (fstrip > 1) {
            fstrip--;
            cls.push_back(fstrip);
          }
        }
      }
    }

    // All fired strips share the SimHit's roll-local y; their physical
    // along-strip distances are obtained with each strip geometry.
    // Reconstructed y spread must arise from the endpoint response, not an
    // additional independent displacement of the true signal position.
    const size_t nStripsInCls = cls.size();

    // The avalanche time fluctuation is common to all strips of this SimHit.
    const double intrinsicJitter = _rpcSync->sampleIRPCIntrinsicJitter(engine);
    for (size_t k = 0; k < nStripsInCls; ++k) {
      const int istrip = cls[k];

      // HR/LR propagation from the common physical SimHit position
      const rpc::stripgeom::Strip stripGeometry(*roll, istrip);
      const double alongStrip = stripGeometry.alongStrip(localYHit);
      if (!_rpcSync->prepareIRPCStripTimes(&(*_hit), engine, istrip, localYHit, intrinsicJitter))
        continue;  // Invalid detector geometry.
      double precise_time = _rpcSync->getSmearedTime();
      constexpr double c_cm_per_ns = 29.9792458;
      const double signal_speed_cm_per_ns = sspeed * c_cm_per_ns;
      // The synchronizer already contributes the common intrinsic jitter and
      // the independent HR-end electronics jitter to precise_time.  Add an
      // independent effective HR-end time-walk residual here.
      const double HR_t = precise_time + CLHEP::RandGaussQ::shoot(engine, 0., irpcTimeWalk_);
      const double LR_t = _rpcSync->getExactTime() + intrinsicJitter + 2. * alongStrip / signal_speed_cm_per_ns +
                          CLHEP::RandGaussQ::shoot(engine, 0., irpcElectronicsJitter_) +
                          CLHEP::RandGaussQ::shoot(engine, 0., irpcTimeWalk_);

      // Digitization ends at the quantized HR/LR endpoint words.
      // Offline decoding and clustering belong to RPCRecHitProducer.
      const auto raw = endpointDigi(istrip, HR_t, LR_t);
      irpc_digis.insert(raw);
      const std::pair<int, int> digi(istrip, IRPCDigi::bxFromCoarse(raw.coarseLR()));
      theDetectorHitMap.insert(DetectorHitMap::value_type(digi, &(*_hit)));
    }
  }
}

void IRPCSimModelTiming::simulateNoise(const RPCRoll* roll, CLHEP::HepRandomEngine* engine) {
  RPCDetId rpcId = roll->id();
  std::vector<float> vnoise = (getRPCSimSetUp())->getNoise(rpcId.rawId());
  unsigned int nstrips = roll->nstrips();
  double area = 0.0;
  float striplength, xmin, xmax;
  if (rpcId.region() == 0) {
    const RectangularStripTopology* top_ = dynamic_cast<const RectangularStripTopology*>(&(roll->topology()));
    xmin = (top_->localPosition(0.)).x();
    xmax = (top_->localPosition((float)roll->nstrips())).x();
    striplength = (top_->stripLength());
    area = striplength * (xmax - xmin);
  } else {
    const TrapezoidalStripTopology* top_ = dynamic_cast<const TrapezoidalStripTopology*>(&(roll->topology()));
    xmin = (top_->localPosition(0.)).x();
    xmax = (top_->localPosition((float)roll->nstrips())).x();
    striplength = (top_->stripLength());
    area = striplength * (xmax - xmin);
  }

  for (unsigned int j = 0; j < vnoise.size(); ++j) {
    if (j >= nstrips)
      break;

    double ave = vnoise[j] * nbxing * gate * area * 1.0e-9 * frate / ((float)roll->nstrips());

    CLHEP::RandPoissonQ randPoissonQ(*engine, ave);
    N_hits = randPoissonQ.fire();
    for (int i = 0; i < N_hits; i++) {
      // Sample ns across nbxing full center-aligned BX intervals.
      const double first_bx_edge = (-nbxing / 2 - 0.5) * gate;
      const double precise_time = first_bx_edge + CLHEP::RandFlat::shoot(engine, nbxing * gate);
      const double y = CLHEP::RandFlat::shoot(engine, striplength) - striplength / 2.;
      const double velocity = sspeed * 29.9792458;
      const rpc::stripgeom::Strip stripGeometry(*roll, j + 1);
      const double alongStrip = stripGeometry.alongStrip(y);
      const double halfPropagation = stripGeometry.halfPropagation(velocity);
      const double HR_t = precise_time + halfPropagation - alongStrip / velocity;
      const double LR_t = precise_time + halfPropagation + alongStrip / velocity;
      irpc_digis.insert(endpointDigi(j + 1, HR_t, LR_t));
    }
  }
}
