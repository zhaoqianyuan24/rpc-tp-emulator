#ifndef DataFormats_RPCDigi_IRPCDigiTime_h
#define DataFormats_RPCDigi_IRPCDigiTime_h

#include "DataFormats/RPCDigi/interface/IRPCDigi.h"

class IRPCDigiTime {
public:
  IRPCDigiTime(const IRPCDigi& adigi, double speedFraction = 0.572);
  // Mean endpoint arrival time: contains the half-strip propagation delay.
  // The interaction time is time() - stripLength / (2 * signalSpeed).
  float time();
  // Signed distance along the strip from its midpoint, in cm; this is not
  // generally the roll-local y coordinate for trapezoidal/oblique strips.
  float coordinateY();
  float timeLR();
  float timeHR();
  double preciseTimeLR() const;
  double preciseTimeHR() const;

private:
  IRPCDigi theDigi;
  double speedFraction_;
};

#endif
