/**
 * \file
 * \brief RPC/iRPC trigger primitive cluster finding.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group,
 *         Institute of High Energy Physics (IHEP).
 */
#ifndef L1Trigger_RPCTriggerPrimitives_FirmwareClusterUtils_h
#define L1Trigger_RPCTriggerPrimitives_FirmwareClusterUtils_h

#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <numeric>
#include <tuple>
#include <vector>

namespace emtf::phase2::rpcfw {
  // The caller separates detector partitions and BX before clustering.
  template <typename Hit>
  std::vector<std::vector<Hit>> findClusters(const std::vector<Hit>& hits) {
    std::vector<Hit> pending = hits;
    std::vector<std::vector<Hit>> clusters;
    const auto order = [](const Hit& a, const Hit& b) {
      return std::tie(a.y_segment, a.x_strip) < std::tie(b.y_segment, b.x_strip);
    };
    std::stable_sort(pending.begin(), pending.end(), order);
    while (!pending.empty()) {
      std::vector<Hit> cluster{pending.front()};
      pending.erase(pending.begin());
      int min_y = cluster.front().y_segment;
      int max_y = min_y;
      while (cluster.size() < 8) {
        const auto next = std::find_if(pending.begin(), pending.end(), [&](const Hit& candidate) {
          const bool duplicate = std::any_of(cluster.begin(), cluster.end(), [&](const Hit& member) {
            return candidate.x_strip == member.x_strip && candidate.y_segment == member.y_segment;
          });
          const bool adjacent = std::any_of(cluster.begin(), cluster.end(), [&](const Hit& member) {
            return std::abs(candidate.x_strip - member.x_strip) <= 1;
          });
          const int y_span = std::max(max_y, candidate.y_segment) - std::min(min_y, candidate.y_segment);
          return !duplicate && adjacent && y_span <= 1;
        });
        if (next == pending.end())
          break;
        min_y = std::min(min_y, next->y_segment);
        max_y = std::max(max_y, next->y_segment);
        cluster.push_back(*next);
        pending.erase(next);
      }
      clusters.push_back(std::move(cluster));
    }
    return clusters;
  }

  // Form iRPC clusters by seeding the earliest two-ended hit in the roll,
  // then applying strip, y-segment and time compatibility.  Each cluster stays
  // within one 48-strip readout partition.  BX is assigned after clustering.
  template <typename Hit>
  std::vector<std::vector<Hit>> findIRPCClusters(const std::vector<Hit>& hits,
                                                 int32_t max_time_span_half_ticks,
                                                 unsigned int max_y_segment_span) {
    std::vector<Hit> pending = hits;
    std::vector<std::vector<Hit>> clusters;
    const auto order = [](const Hit& a, const Hit& b) {
      return std::tie(a.corrected_time_half_ticks, a.partition, a.x_strip, a.y_segment) <
             std::tie(b.corrected_time_half_ticks, b.partition, b.x_strip, b.y_segment);
    };
    std::stable_sort(pending.begin(), pending.end(), order);
    while (!pending.empty()) {
      std::vector<Hit> cluster{pending.front()};
      pending.erase(pending.begin());
      int min_y = cluster.front().y_segment;
      int max_y = min_y;
      int32_t min_time = cluster.front().corrected_time_half_ticks;
      int32_t max_time = min_time;
      while (cluster.size() < 8) {
        const auto next = std::find_if(pending.begin(), pending.end(), [&](const Hit& candidate) {
          if (candidate.partition != cluster.front().partition)
            return false;
          const bool duplicate_strip = std::any_of(
              cluster.begin(), cluster.end(), [&](const Hit& member) { return candidate.x_strip == member.x_strip; });
          const bool adjacent_strip = std::any_of(cluster.begin(), cluster.end(), [&](const Hit& member) {
            return std::abs(candidate.x_strip - member.x_strip) == 1;
          });
          const auto y_span = std::max(max_y, candidate.y_segment) - std::min(min_y, candidate.y_segment);
          const int32_t time_span = std::max(max_time, candidate.corrected_time_half_ticks) -
                                    std::min(min_time, candidate.corrected_time_half_ticks);
          return !duplicate_strip && adjacent_strip && y_span <= static_cast<int>(max_y_segment_span) &&
                 time_span < max_time_span_half_ticks;
        });
        if (next == pending.end())
          break;
        min_y = std::min(min_y, next->y_segment);
        max_y = std::max(max_y, next->y_segment);
        min_time = std::min(min_time, next->corrected_time_half_ticks);
        max_time = std::max(max_time, next->corrected_time_half_ticks);
        cluster.push_back(*next);
        pending.erase(next);
      }
      clusters.push_back(std::move(cluster));
    }
    return clusters;
  }
}  // namespace emtf::phase2::rpcfw
#endif
