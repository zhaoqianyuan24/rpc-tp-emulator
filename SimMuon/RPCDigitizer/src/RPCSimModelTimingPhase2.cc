// The ordinary RPC digitizer borrows hits, geometry and the random engine from CMSSW.
// Keep signal and noise on the same ns-to-BX grid for strip/BX deduplication. Only signal fills the truth map.
// The synchronizer owns the signal gate. Propagate encoding errors and leave TP selection downstream.
#include "SimDataFormats/TrackingHit/interface/PSimHit.h"
#include "SimMuon/RPCDigitizer/src/RPCSimModelTimingPhase2.h"

#include "CLHEP/Random/RandFlat.h"

RPCSimModelTimingPhase2::RPCSimModelTimingPhase2(const edm::ParameterSet& config) : RPCSimModelTimingBase(config) {}

RPCSimModelTimingPhase2::~RPCSimModelTimingPhase2() = default;

void RPCSimModelTimingPhase2::digitizeCluster(const RPCRoll* roll,
                                              const PSimHit& hit,
                                              const std::vector<int>& cls,
                                              float striplength,
                                              CLHEP::HepRandomEngine* engine) {
  const int acceptedBX = rpcSync_->getSimHitBxAndTimingForRPC(&hit, engine);
  if (acceptedBX == -999)
    return;
  const double precise_time = rpcSync_->getSmearedTime();
  std::pair<int, int> tdc = rpcSync_->getBX_SBX(precise_time);

  for (const auto& strip : cls) {
    std::pair<int, int> digiKey(strip, tdc.first);
    RPCDigiPhase2 digi(strip, tdc.first, tdc.second);
    rpc_digis_phase2.emplace(digi);
    theDetectorHitMap.insert(DetectorHitMap::value_type(digiKey, &hit));
  }
}

void RPCSimModelTimingPhase2::createNoiseDigi(int strip, int hits, CLHEP::HepRandomEngine* engine) {
  for (int i = 0; i < hits; ++i) {
    int bx = static_cast<int>(CLHEP::RandFlat::shoot(engine, nBXing_)) - nBXing_ / 2;
    int sbx = CLHEP::RandFlat::shootInt(long(0), long(10));

    // Re-label the sampled clock phase without shifting the noise time.
    const auto [centeredBX, signedSubBX] = rpcSync_->getBX_SBX(25. * bx + (25. / 16.) * sbx);
    RPCDigiPhase2 digi(strip, centeredBX, signedSubBX);
    rpc_digis_phase2.emplace(digi);
  }
}
