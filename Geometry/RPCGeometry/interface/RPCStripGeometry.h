/**
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, Institute of High Energy Physics (IHEP).
 */
#ifndef Geometry_RPCGeometry_RPCStripGeometry_h
#define Geometry_RPCGeometry_RPCStripGeometry_h

#include "DataFormats/GeometryCommonDetAlgo/interface/MeasurementPoint.h"
#include "Geometry/RPCGeometry/interface/RPCRoll.h"
#include "Geometry/CommonTopologies/interface/StripTopology.h"

namespace rpc::stripgeom {
  // Current ideal topology: common local-y height, strip-dependent path length.
  struct Strip {
    double height;
    double length;
    Strip(const RPCRoll& roll, int strip)
        : height(roll.specificTopology().stripLength()),
          length(roll.specificTopology().localStripLength(roll.centreOfStrip(strip))) {}
    double alongStrip(double local_y) const { return local_y * length / height; }
    double localY(double along_strip) const { return along_strip * height / length; }
    double halfPropagation(double speed_cm_per_ns) const { return length / (2. * speed_cm_per_ns); }
  };

  // Physical strips are 1-based; the topology's measurement coordinate is 0-based.
  inline LocalPoint localPoint(const RPCRoll& roll, double strip_midpoint, double local_y) {
    const auto& topology = roll.specificTopology();
    return topology.localPosition(MeasurementPoint(strip_midpoint - 0.5, local_y / topology.stripLength()));
  }
}  // namespace rpc::stripgeom
#endif
