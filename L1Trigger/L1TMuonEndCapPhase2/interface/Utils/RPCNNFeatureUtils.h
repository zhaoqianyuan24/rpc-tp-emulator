/**
 * Decode firmware TP timing for EMTF feature building. Uses attached hit indices
 * and the receiver configuration; returns integer ticks and validity flags, and
 * throws on malformed words or associations. BX regrouping belongs to the collector.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, Institute of High Energy Physics (IHEP).
 */
#ifndef L1Trigger_L1TMuonEndCapPhase2_RPCNNFeatureUtils_h
#define L1Trigger_L1TMuonEndCapPhase2_RPCNNFeatureUtils_h

#include <array>
#include <cstdint>
#include <map>

#include "FWCore/Utilities/interface/Exception.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/EMTFTypes.h"

namespace emtf::phase2::rpcnn {

  // One tick is 0.3125 ns. The RPC sub-BX bin is five ticks; iRPC fine is two.
  constexpr int kTimingStations = 4;
  constexpr int kTimingInputs = 2 * kTimingStations;
  using TimingFeatures = std::array<int, kTimingInputs>;

  // Borrow a firmware hit and undo the integer BX shift before returning signed 0.3125 ns ticks.
  // Invalid phases or overflow raise cms::Exception. The hit and the receiver state are unchanged.
  inline int firmwareTimeTicks(const EMTFHit& hit, int rpc_bx_shift) {
    const int word = hit.emtfTime();
    const bool is_irpc = hit.station() >= 3 && hit.ring() == 1;
    const int64_t bx = static_cast<int64_t>(hit.bx()) - rpc_bx_shift;
    int64_t ticks = 80 * bx;
    if (is_irpc) {
      if (word < 0 || word >= 40) {
        throw cms::Exception("InvalidRPCTiming") << "Invalid iRPC TP time word " << word;
      }
      ticks += 2 * (word - 20);
    } else {
      if (word < 0 || word > 15) {
        throw cms::Exception("InvalidRPCTiming") << "Invalid RPC TP time word " << word;
      }
      ticks += 5 * word - 40;
    }
    if (ticks < -4096 || ticks > 4095) {
      throw cms::Exception("InvalidRPCTiming") << "RPC NN timing tick value is out of range: " << ticks;
    }
    return static_cast<int>(ticks);
  }

  inline TimingFeatures makeTimingFeatures(const track_t& track,
                                           const std::map<int, int>& seg_to_hit,
                                           const EMTFHitCollection& hits,
                                           int rpc_bx_shift,
                                           bool firmware_enabled) {
    TimingFeatures result{};
    if (!firmware_enabled)
      return result;  // Legacy and firmware timing words use different encodings.

    for (int station_index = 0; station_index < kTimingStations; ++station_index) {
      const int site = static_cast<int>(site_id_t::kRE1) + station_index;
      if (track.site_mask[site] == 0)
        continue;
      const int segment_id = track.site_segs[site].to_int();
      const auto match = seg_to_hit.find(segment_id);
      if (match == seg_to_hit.end() || match->second < 0 || static_cast<unsigned int>(match->second) >= hits.size()) {
        throw cms::Exception("InvalidEMTFTrack") << "Missing EMTF hit for segment " << segment_id;
      }
      const EMTFHit& hit = hits[match->second];
      if (hit.id() != match->second) {
        throw cms::Exception("InvalidEMTFTrack") << "EMTF hit ID does not match its collection index";
      }
      if (hit.subsystem() != L1TMuon::kRPC || !hit.flagValid() || hit.station() != station_index + 1) {
        throw cms::Exception("InvalidEMTFTrack") << "Attached RE site does not contain its expected RPC hit";
      }
      result[station_index] = firmwareTimeTicks(hit, rpc_bx_shift);
      result[kTimingStations + station_index] = 1;
    }
    return result;
  }
}  // namespace emtf::phase2::rpcnn

#endif
