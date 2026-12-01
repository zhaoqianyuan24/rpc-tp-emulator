#ifndef RPCDigitizer_IRPCSimModelTiming_h
#define RPCDigitizer_IRPCSimModelTiming_h

/** \class IRPCSimModelTiming
 *   iRPC strip response simulation with:
 *   - cluster size sampled from CERN 904 measured distribution (mean ~2.96)
 *   - one physical along-strip SimHit position for all fired strips
 *   - common intrinsic jitter and independent HR/LR endpoint response
 *   - quantized HR/LR words only; reconstruction is performed in RECO
 *
 *  Based on RPCSimModelTiming; iRPC only.
 * \author Borislav Pavlov -- University of Sofia (Phase-2 digitizer base).
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, Institute of High Energy Physics (IHEP).
*/
#include "SimMuon/RPCDigitizer/src/RPCSim.h"
#include "SimMuon/RPCDigitizer/src/RPCSynchronizer.h"

#include <cstring>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <cstdlib>
#include "FWCore/Framework/interface/EventSetup.h"
#include "SimMuon/RPCDigitizer/src/RPCSimSetUp.h"
#include "FWCore/MessageLogger/interface/MessageLogger.h"

class RPCGeometry;

namespace CLHEP {
  class HepRandomEngine;
}

class IRPCSimModelTiming : public RPCSim {
public:
  IRPCSimModelTiming(const edm::ParameterSet& config);
  ~IRPCSimModelTiming() override;
  void simulate(const RPCRoll* roll, const edm::PSimHitContainer& rpcHits, CLHEP::HepRandomEngine*) override;
  void simulateNoise(const RPCRoll*, CLHEP::HepRandomEngine*) override;
  int sampleClusterSize(CLHEP::HepRandomEngine*) const;
  int LeftRightNeighbour(const RPCRoll& roll, const LocalPoint& hit_pos, int strip);

protected:
  void init() override {}

  double aveEff;
  double aveCls;
  double resRPC;
  double timOff;
  double dtimCs;
  double resEle;
  double irpcElectronicsJitter_;
  double irpcTimeWalk_;
  double sspeed;
  double lbGate;
  bool rpcdigiprint;
  bool eledig;

  int N_hits;
  int nbxing;
  double rate;
  double gate;
  double frate;

  // measured distributions (normalized CDF built at construction)
  std::vector<double> clsProbCdf_;

  RPCSynchronizer* _rpcSync;
};
#endif
