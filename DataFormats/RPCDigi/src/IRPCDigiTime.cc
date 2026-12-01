#include "DataFormats/RPCDigi/interface/IRPCDigiTime.h"
#include "CLHEP/Units/GlobalPhysicalConstants.h"

IRPCDigiTime::IRPCDigiTime(const IRPCDigi& adigi, double speedFraction)
    : theDigi(adigi), speedFraction_(speedFraction) {}

double IRPCDigiTime::preciseTimeHR() const {
  const int32_t ticks = IRPCDigi::signedCoarse(theDigi.coarseHR()) * 256 + theDigi.fineHR();
  return ticks * (2.5 / 256.);
}

double IRPCDigiTime::preciseTimeLR() const {
  constexpr int32_t period = 1 << 24;
  const uint32_t hr = uint32_t(theDigi.coarseHR()) * 256 + theDigi.fineHR();
  const uint32_t lr = uint32_t(theDigi.coarseLR()) * 256 + theDigi.fineLR();
  const uint32_t delta = (lr - hr) & (period - 1);
  // Choose the LR epoch nearest HR; propagation differences are much shorter
  // than half the counter period. The absolute hardware epoch is not inferred.
  const int32_t signedDelta = delta < period / 2 ? int32_t(delta) : int32_t(delta) - period;
  return preciseTimeHR() + signedDelta * (2.5 / 256.);
}

float IRPCDigiTime::time() { return (preciseTimeLR() + preciseTimeHR()) / 2.; }
float IRPCDigiTime::coordinateY() {
  const double speed = speedFraction_ * CLHEP::c_light * CLHEP::ns / CLHEP::cm;
  return speed * (preciseTimeLR() - preciseTimeHR()) / 2.;
}
float IRPCDigiTime::timeLR() { return preciseTimeLR(); }
float IRPCDigiTime::timeHR() { return preciseTimeHR(); }
