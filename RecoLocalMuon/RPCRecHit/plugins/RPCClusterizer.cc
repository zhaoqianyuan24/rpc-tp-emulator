/**
 * iRPC cluster quantities use paired Digi measurements; see the prior two-ended RecHit work below.
 * \note Prior two-ended RecHit work: Juhee Song, Hanyang University and Vrije Universiteit Brussel.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, Institute of High Energy Physics (IHEP).
 */
#include "RPCClusterizer.h"
#include <algorithm>
#include <cmath>
#include <tuple>
#include <vector>

namespace {
  // iRPC cluster building criteria (double-end readout):
  // strips are merged into one cluster only if the resulting local-y
  // span stays below kMaxYSpan and the time spread stays below kMaxTSpan.
  constexpr float kMaxYSpan = 9.0;  // cm
  constexpr float kMaxTSpan = 3.0;  // ns
}  // namespace

bool RPCClusterizer::compatibleIRPC(const RPCCluster& a, const RPCCluster& b) {
  // Only apply the y/time compatibility cuts when both clusters carry
  // the along-strip coordinate (iRPC with double-end readout).
  if (!(a.hasY() && b.hasY()))
    return true;
  const float ymin = std::min(a.minY(), b.minY());
  const float ymax = std::max(a.maxY(), b.maxY());
  if ((ymax - ymin) > kMaxYSpan)
    return false;
  if (a.hasTime() && b.hasTime()) {
    const float tmin = std::min(a.earliestTime(), b.earliestTime());
    const float tmax = std::max(a.latestTime(), b.latestTime());
    if ((tmax - tmin) > kMaxTSpan)
      return false;
  }
  return true;
}

RPCClusterContainer RPCClusterizer::doAction(const RPCDigiCollection::Range& digiRange) {
  RPCClusterContainer initialCluster, finalCluster;
  // Return empty container for null input
  if (std::distance(digiRange.second, digiRange.first) == 0)
    return finalCluster;

  // Start from single digi recHits
  for (auto digi = digiRange.first; digi != digiRange.second; ++digi) {
    RPCCluster cl(digi->strip(), digi->strip(), digi->bx());
    if (digi->hasTime())
      cl.addTime(digi->time(), digi->deltaTime());
    if (digi->hasY())
      cl.addY(digi->coordinateY(), digi->deltaY());
    initialCluster.insert(cl);
  }
  if (initialCluster.empty())
    return finalCluster;  // Confirm the collection is valid

  // Start from the first initial cluster
  RPCCluster prev = *initialCluster.begin();

  // Loop over the remaining digis
  // Note that the last one remains as open in this loop
  for (auto cl = std::next(initialCluster.begin()); cl != initialCluster.end(); ++cl) {
    if (prev.isAdjacent(*cl) && compatibleIRPC(prev, *cl)) {
      // Merge digi to the previous one
      prev.merge(*cl);
    } else {
      // Close the previous cluster and start new cluster
      finalCluster.insert(prev);
      prev = *cl;
    }
  }

  // Finalize by adding the last cluster
  finalCluster.insert(prev);

  return finalCluster;
}

// Offline iRPC: seed each cluster with the earliest remaining reconstructed
// two-end time in the whole roll. Do not split at a BX or 48-strip boundary.
RPCClusterContainer RPCClusterizer::doIRPCAction(const RPCDigiCollection::Range& digiRange, const RollMask& mask) {
  std::vector<RPCCluster> pending;
  for (auto digi = digiRange.first; digi != digiRange.second; ++digi) {
    RPCCluster hit(digi->strip(), digi->strip(), digi->bx());
    hit.addTime(digi->time(), digi->deltaTime());
    hit.addY(digi->coordinateY(), digi->deltaY());
    pending.push_back(hit);
  }
  std::stable_sort(pending.begin(), pending.end(), [](const RPCCluster& a, const RPCCluster& b) {
    return std::make_tuple(a.earliestTime(), a.firstStrip(), a.bx()) <
           std::make_tuple(b.earliestTime(), b.firstStrip(), b.bx());
  });

  RPCClusterContainer result;
  while (!pending.empty()) {
    RPCCluster cluster = pending.front();
    pending.erase(pending.begin());
    while (true) {
      const auto next = std::find_if(pending.begin(), pending.end(), [&](const RPCCluster& hit) {
        const int leftGap = cluster.firstStrip() - hit.lastStrip();
        const int rightGap = hit.firstStrip() - cluster.lastStrip();
        const auto masked = [&](int strip) { return strip >= 1 && strip <= maskSIZE && mask.test(strip - 1); };
        const bool adjacent = leftGap == 1 || rightGap == 1 || (leftGap == 2 && masked(hit.lastStrip() + 1)) ||
                              (rightGap == 2 && masked(cluster.lastStrip() + 1));
        return adjacent && compatibleIRPC(cluster, hit);
      });
      if (next == pending.end())
        break;
      cluster.mergeIRPC(*next);
      pending.erase(next);
    }
    result.insert(cluster);
  }
  return result;
}
