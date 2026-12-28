// CMSSW calls produce(event, setup) with borrowed Digis and geometry and owns the resulting TPs.
// Group RPC by chamber and BX, iRPC by roll before BX assignment. Keep one-based global strip numbers.
// Propagate configuration and input errors to the framework. Never apply EMTF geometry or selection here.
#include "RPCTPProducerBase.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Framework/interface/EventSetup.h"
#include "FWCore/Framework/interface/ESWatcher.h"
#include "FWCore/Framework/interface/ConsumesCollector.h"
#include "FWCore/Framework/interface/stream/EDProducer.h"
#include "FWCore/ParameterSet/interface/ConfigurationDescriptions.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/ParameterSet/interface/ParameterSetDescription.h"
#include "FWCore/Utilities/interface/ESGetToken.h"
#include "FWCore/Utilities/interface/Exception.h"
#include "FWCore/Utilities/interface/InputTag.h"
#include "Geometry/Records/interface/MuonGeometryRecord.h"
#include "Geometry/RPCGeometry/interface/RPCGeometry.h"
#include "Geometry/RPCGeometry/interface/RPCRoll.h"
#include "Geometry/RPCGeometry/interface/RPCStripGeometry.h"
#include "DataFormats/L1TMuonPhase2/interface/RPCFirmwareClusterCollection.h"
#include "DataFormats/MuonDetId/interface/RPCDetId.h"

#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/IRPCFirmwareUtils.h"
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/RPCFirmwareUtils.h"
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/FirmwareClusterUtils.h"

namespace {
  struct Hit {
    uint32_t rawid = 0;
    bool is_irpc = false;
    int16_t bx = 0;
    uint8_t sub_bx = 0;
    int y_segment = 0;
    int roll = 0;
    int x_strip = 0;
    int32_t corrected_time_half_ticks = 0;
  };

  struct GroupKey {
    uint32_t chamber = 0;
    int16_t bx = 0;
    bool operator<(const GroupKey& other) const {
      return std::tie(chamber, bx) < std::tie(other.chamber, other.bx);
    }
  };

  template <typename T>
  void appendClusters(const std::vector<T>& hits,
                      RPCFirmwareClusterCollection& output,
                      bool is_irpc,
                      uint32_t rawid,
                      int32_t irpc_time_window_half_ticks,
                      unsigned int irpc_max_y_span,
                      unsigned int irpc_max_clusters_per_roll_bx) {
    if (hits.empty())
      return;
    const auto clusters =
        is_irpc ? emtf::phase2::rpcfw::findIRPCClusters(hits, irpc_time_window_half_ticks, irpc_max_y_span)
                : emtf::phase2::rpcfw::findClusters(hits);
    // Apply the output limit after assigning BX so the earliest seeds win within each BX.
    std::map<int, unsigned int> irpc_clusters_per_bx;
    for (const auto& sorted : clusters) {
      const size_t begin = 0;
      const size_t end = sorted.size();
      const auto strip_edges = std::minmax_element(
          sorted.begin(), sorted.end(), [](const T& a, const T& b) { return a.x_strip < b.x_strip; });
      const int first_strip = strip_edges.first->x_strip;
      const int last_strip = strip_edges.second->x_strip;
      const uint8_t x_code = static_cast<uint8_t>(first_strip + last_strip - 1);
      // Adjacent RPC rolls can fire the same strip number. Both cluster finders guarantee contiguous strips.
      const uint8_t cluster_size = static_cast<uint8_t>(last_strip - first_strip + 1);

      int first_y = sorted[begin].y_segment;
      int last_y = first_y;
      for (size_t i = begin + 1; i < end; ++i) {
        if (sorted[i].y_segment < first_y) {
          first_y = sorted[i].y_segment;
        }
        last_y = std::max(last_y, sorted[i].y_segment);
      }

      if (is_irpc) {
        // Firmware reserves zero. Internal segment indices still start at zero.
        const uint8_t y_code = static_cast<uint8_t>(first_y + last_y + 1);
        const auto earliest =
            std::min_element(sorted.begin() + begin, sorted.begin() + end, [](const T& a, const T& b) {
              return a.corrected_time_half_ticks < b.corrected_time_half_ticks;
            });
        const auto encoded_time = emtf::phase2::irpc::encodeTPTimeHalfTicks(earliest->corrected_time_half_ticks);
        auto& count = irpc_clusters_per_bx[encoded_time.bx];
        if (count >= irpc_max_clusters_per_roll_bx)
          continue;
        ++count;
        output.push_back(RPCFirmwareCluster::makeIRPC(rawid,
                                                      encoded_time.bx,
                                                      x_code,
                                                      y_code,
                                                      encoded_time.code >> 2,
                                                      encoded_time.code & 0x3,
                                                      cluster_size));
      } else {
        const auto& earliest =
            *std::min_element(sorted.begin() + begin, sorted.begin() + end, [](const T& a, const T& b) {
              if (a.bx != b.bx)
                return a.bx < b.bx;
              return a.sub_bx < b.sub_bx;
            });
        output.push_back(RPCFirmwareCluster::makeRPC(rawid,
                                                     earliest.bx,
                                                     x_code,
                                                     static_cast<uint8_t>(first_y + last_y),
                                                     earliest.sub_bx,
                                                     cluster_size));
      }
    }
  }
}  // namespace

RPCTPProducerBase::RPCTPProducerBase(const edm::ParameterSet& config, int detector_type)
    : detector_type_(detector_type),
      rpc_token_(detector_type == 2
                     ? edm::EDGetTokenT<RPCDigiPhase2Collection>()
                     : consumes<RPCDigiPhase2Collection>(config.getParameter<edm::InputTag>("rpcInput"))),
      irpc_token_(detector_type == 1 ? edm::EDGetTokenT<IRPCDigiCollection>()
                                     : consumes<IRPCDigiCollection>(config.getParameter<edm::InputTag>("irpcInput"))),
      geometry_token_(esConsumes<RPCGeometry, MuonGeometryRecord>()),
      hr_at_positive_y_end_(config.getUntrackedParameter<bool>("HRAtPositiveYEnd", true)),
      irpc_signal_speed_(config.existsAs<double>("signalPropagationSpeed")
                             ? config.getParameter<double>("signalPropagationSpeed") * 29.9792458
                             : 0.572 * 29.9792458),
      irpc_time_window_ns_(config.existsAs<double>("irpcTimeWindowNs") ? config.getParameter<double>("irpcTimeWindowNs")
                                                                       : 3.0),
      irpc_max_y_span_(config.existsAs<unsigned int>("irpcMaxYSegmentSpan")
                           ? config.getParameter<unsigned int>("irpcMaxYSegmentSpan")
                           : 1),
      irpc_max_clusters_per_roll_bx_(config.existsAs<unsigned int>("irpcMaxClustersPerRollBX")
                                         ? config.getParameter<unsigned int>("irpcMaxClustersPerRollBX")
                                         : 4) {
  if (!std::isfinite(irpc_signal_speed_) || !(irpc_signal_speed_ > 0.))
    throw cms::Exception("Configuration") << "signalPropagationSpeed must be finite and positive";
  if (!std::isfinite(irpc_time_window_ns_) || !(irpc_time_window_ns_ > 0.) ||
      irpc_max_y_span_ >= emtf::phase2::irpc::kYSegments)
    throw cms::Exception("Configuration") << "Invalid iRPC cluster time window or y-segment span";
  const double threshold = std::ceil(irpc_time_window_ns_ / emtf::phase2::irpc::kHalfTdcFineTickNs);
  if (threshold > std::numeric_limits<int32_t>::max())
    throw cms::Exception("Configuration") << "iRPC cluster time window is too large";
  // For discrete half ticks, span < T is equivalent to span < ceil(T/tick).
  irpc_time_window_half_ticks_ = static_cast<int32_t>(threshold);
  if (irpc_max_clusters_per_roll_bx_ < 1 || irpc_max_clusters_per_roll_bx_ > 4)
    throw cms::Exception("Configuration") << "irpcMaxClustersPerRollBX must be between 1 and 4";
  produces<RPCFirmwareClusterCollection>();
}

RPCTPProducerBase::~RPCTPProducerBase() = default;

void RPCTPProducerBase::fillDescriptions(edm::ConfigurationDescriptions& descriptions) {
  edm::ParameterSetDescription desc;
  desc.add<edm::InputTag>("rpcInput", edm::InputTag("simMuonRPCDigisPhase2"));
  desc.add<edm::InputTag>("irpcInput", edm::InputTag("simMuonIRPCDigis"));
  desc.addUntracked<bool>("HRAtPositiveYEnd", true)->setComment("Whether the high-radius end is at positive local y");
  desc.add<double>("signalPropagationSpeed", 0.572)->setComment("Signal speed in units of c");
  desc.add<double>("irpcTimeWindowNs", 3.0)->setComment("Maximum iRPC cluster time span in ns");
  desc.add<unsigned int>("irpcMaxYSegmentSpan", 1)->setComment("Maximum iRPC cluster y-segment span");
  desc.add<unsigned int>("irpcMaxClustersPerRollBX", 4)->setComment("Maximum iRPC clusters per roll and BX");
  descriptions.addWithDefaultLabel(desc);
}

void RPCTPProducerBase::produce(edm::Event& event, const edm::EventSetup& setup) {
  if (geometry_watcher_.check(setup))
    propagation_ticks_.clear();
  const auto& geometry = setup.getData(geometry_token_);
  auto output = std::make_unique<RPCFirmwareClusterCollection>();
  std::map<GroupKey, std::vector<Hit>> groups;
  if (detector_type_ != 2) {
    const auto& digis = event.get(rpc_token_);
    for (auto det = digis.begin(); det != digis.end(); ++det) {
      const auto id = (*det).first;
      if (id.region() == 0)
        continue;
      for (auto digi = (*det).second.first; digi != (*det).second.second; ++digi) {
        if (digi->strip() < 1)
          continue;
        const double time = 25. * digi->bx() + (25. / 16.) * digi->sbx();
        Hit hit;
        hit.rawid = id.rawId();
        hit.bx = static_cast<int>(std::floor((time + 12.5) / 25.));
        hit.sub_bx = static_cast<int>(std::floor((time - 25. * hit.bx + 12.5) / (25. / 16.)));
        hit.roll = id.roll();
        hit.y_segment = id.roll() - 1;
        hit.x_strip = digi->strip();
        if (hit.y_segment < 0 || hit.y_segment >= 3)
          continue;
        groups[GroupKey{id.chamberId().rawId(), hit.bx}].push_back(hit);
      }
    }
  }
  if (detector_type_ != 1) {
    const auto& digis = event.get(irpc_token_);
    for (auto det = digis.begin(); det != digis.end(); ++det) {
      const auto id = (*det).first;
      const auto* roll = geometry.roll(id);
      if (roll == nullptr || !roll->isIRPC())
        throw cms::Exception("InvalidIRPCDigiInput") << "Invalid iRPC geometry for DetId " << id;
      for (auto digi = (*det).second.first; digi != (*det).second.second; ++digi) {
        if (digi->strip() < 1 || digi->strip() > roll->nstrips() ||
            digi->strip() > emtf::phase2::irpc::kChamberStrips)
          throw cms::Exception("InvalidIRPCDigiInput") << "Invalid strip " << digi->strip() << " for DetId " << id;
        Hit hit;
        hit.rawid = id.rawId();
        hit.is_irpc = true;
        hit.roll = id.roll();
        hit.x_strip = digi->strip();
        const uint8_t packed = emtf::phase2::irpc::packLUTTimeDifference(
            digi->coarseHR(), digi->fineHR(), digi->coarseLR(), digi->fineLR());
        const ::rpc::stripgeom::Strip stripGeometry(*roll, digi->strip());
        const auto key = std::make_pair(id.rawId(), static_cast<uint16_t>(digi->strip()));
        auto delay = propagation_ticks_.find(key);
        if (delay == propagation_ticks_.end())
          delay =
              propagation_ticks_
                  .emplace(key,
                           emtf::phase2::irpc::quantizePropagationDelayTicks(stripGeometry.length / irpc_signal_speed_))
                  .first;
        hit.corrected_time_half_ticks = emtf::phase2::irpc::correctedMeanTimeHalfTicks(
            digi->coarseHR(), digi->fineHR(), digi->coarseLR(), digi->fineLR(), delay->second);
        hit.y_segment = emtf::phase2::irpc::lookupYSegmentFromDelta(
            packed, stripGeometry.length, irpc_signal_speed_, hr_at_positive_y_end_);
        groups[GroupKey{id.rawId(), 0}].push_back(hit);
      }
    }
  }

  for (const auto& item : groups) {
    const auto& hits = item.second;
    if (hits.empty())
      continue;
    const bool is_irpc = hits.front().is_irpc;
    const uint32_t rawid = hits.front().rawid;
    if (is_irpc) {
      appendClusters(
          hits, *output, true, rawid, irpc_time_window_half_ticks_, irpc_max_y_span_, irpc_max_clusters_per_roll_bx_);
    } else {
      appendClusters(
          hits, *output, false, rawid, irpc_time_window_half_ticks_, irpc_max_y_span_, irpc_max_clusters_per_roll_bx_);
    }
  }
  event.put(std::move(output));
}
