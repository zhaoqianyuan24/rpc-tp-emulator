/*
 *  See header file for a description of this class.
 *
 *  \author M. Maggi -- INFN
 * iRPC endcap coordinates are mapped through strip geometry after reconstructing the along-strip distance.
 * \note Prior two-ended RecHit work: Juhee Song, Hanyang University and Vrije Universiteit Brussel.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, Institute of High Energy Physics (IHEP).
*/

#include "RPCCluster.h"
#include "RPCRecHitStandardAlgo.h"
#include "DataFormats/MuonDetId/interface/RPCDetId.h"
#include "Geometry/RPCGeometry/interface/RPCRoll.h"
#include "Geometry/RPCGeometry/interface/RPCStripGeometry.h"
#include "Geometry/CommonTopologies/interface/StripTopology.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/Framework/interface/EventSetup.h"
#include "FWCore/Utilities/interface/Exception.h"
#include "Geometry/CommonTopologies/interface/TrapezoidalStripTopology.h"

// First Step
bool RPCRecHitStandardAlgo::compute(const RPCRoll& roll,
                                    const RPCCluster& cluster,
                                    LocalPoint& Point,
                                    LocalError& error,
                                    float& time,
                                    float& timeErr) const {
  // Get Average Strip position
  const float fstrip = (roll.centreOfStrip(cluster.firstStrip())).x();
  const float lstrip = (roll.centreOfStrip(cluster.lastStrip())).x();
  const float centreOfCluster = (fstrip + lstrip) / 2;
  const double y = cluster.hasY() ? cluster.y() : 0;
  // For iRPC use the mean of fired strip numbers, including when a known
  // masked strip lies between cluster members.
  const double meanStrip = cluster.hasY() ? cluster.meanStrip() : (cluster.firstStrip() + cluster.lastStrip()) / 2.;
  Point = LocalPoint(centreOfCluster, y, 0);

  if (!cluster.hasY()) {
    error = LocalError(roll.localError((cluster.firstStrip() + cluster.lastStrip()) / 2.));
  } else {
    // Use the default one for local x error
    float ex2 = roll.localError(meanStrip).xx();
    // Maximum estimate of local y error, (distance to the boundary)/sqrt(3)
    // which gives consistent error to the default one at y=0
    const float stripLen = roll.specificTopology().stripLength();
    const float maxDy = stripLen / 2 - std::abs(cluster.y());

    // Apply x-position correction for the endcap
    if (roll.id().region() != 0) {
      const auto& topo = dynamic_cast<const TrapezoidalStripTopology&>(roll.topology());
      Point = rpc::stripgeom::localPoint(roll, meanStrip, y);

      // rescale x-error by the change of local pitch
      const double scale = topo.localPitch(Point) / topo.pitch();
      ex2 *= scale * scale;
    }

    // Use the propagated error of the average when provided by iRPC
    // reconstruction; preserve the legacy geometric fallback otherwise.
    const float yErr = cluster.yError();
    error = LocalError(ex2, 0, yErr > 0 ? yErr * yErr : maxDy * maxDy / 3.);
  }

  if (cluster.hasTime()) {
    // For iRPC clusters (with local-y information), the cluster time is
    // taken as the earliest strip time; the average is kept for legacy RPC.
    if (cluster.hasY()) {
      time = cluster.earliestTime();
    } else {
      time = cluster.time();
    }
    // For iRPC this is the selected earliest hit's measurement uncertainty,
    // not the observed spread of times within the cluster.
    timeErr = cluster.hasY() && cluster.earliestTimeError() > 0 ? cluster.earliestTimeError() : cluster.timeRMS();
  } else {
    time = 0;
    timeErr = -1;
  }

  return true;
}

bool RPCRecHitStandardAlgo::compute(const RPCRoll& roll,
                                    const RPCCluster& cl,
                                    const float& angle,
                                    const GlobalPoint& globPos,
                                    LocalPoint& Point,
                                    LocalError& error,
                                    float& time,
                                    float& timeErr) const {
  this->compute(roll, cl, Point, error, time, timeErr);
  return true;
}
