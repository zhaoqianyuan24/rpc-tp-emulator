// TrackFinder calls collect(event, bxMap) to group inputs by shifted BX before sector selection.
// Both RPC types supply firmware words. Offline RecHits never enter the trigger path.
// Read the configured EDM collection and propagate product errors. Leave geometry lookup to GeometryTranslator.
#include "FWCore/Framework/interface/Event.h"
#include "FWCore/Utilities/interface/Exception.h"
#include "FWCore/Framework/interface/ConsumesCollector.h"

#include "L1Trigger/L1TMuonEndCapPhase2/interface/EMTFConfiguration.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/EMTFConstants.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/EMTFContext.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/DAQ/RPCTPCollector.h"
#include "DataFormats/RPCDigi/interface/RPCDigi.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/DAQ/TPrimitives.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/Utils/DebugUtils.h"
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/IRPCFirmwareUtils.h"
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/RPCFirmwareUtils.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/Utils/RPCUtils.h"

using namespace emtf::phase2;

RPCTPCollector::RPCTPCollector(const EMTFContext& context, edm::ConsumesCollector& i_consumes_collector)
    : context_(context),
      firmware_input_token_(
          i_consumes_collector.consumes<RPCFirmwareClusterCollection>(context.config_.rpc_firmware_input_)) {}

// Append accepted TPs to the caller's per-event map once. The event owns the input products,
// and missing products propagate. Reject obsolete TP formats explicitly so a study cannot
// silently count an unsupported collection as zero iRPC efficiency.
void RPCTPCollector::collect(const edm::Event& i_event, BXTPCMap& bx_tpc_map) const {
  const auto& clusters = i_event.get(firmware_input_token_);
  for (const auto& cluster : clusters) {
    if (!cluster.isValid())
      throw cms::Exception("InvalidRPCTP") << "Cannot collect invalid or unsupported RPC TP for DetId "
                                           << cluster.rawId() << " in event " << i_event.id()
                                           << ". Regenerate TPs from Digis with the current producers.";

    const RPCDetId tp_det_id(cluster.rawId());
    const int tp_region = tp_det_id.region();                    // 0: barrel, +/-1: endcap
    const int tp_endcap = (tp_region == -1) ? 2 : tp_region;     // 1: +endcap, 2: -endcap
    const int tp_endcap_pm = (tp_endcap == 2) ? -1 : tp_endcap;  // 1: +endcap, -1: -endcap

    // RPC sector is rotated by -20 deg relative to CSC sector.
    // RPC sector 1 starts at -5 deg, CSC sector 1 starts at 15 deg.
    const int tp_rpc_sector = tp_det_id.sector();  // 1 - 6 (60 degrees in phi, sector 1 begins at -5 deg)

    // RPC subsector is defined differently than CSC subsector.
    // RPC subsector is used to label the chamber within a sector.
    const int tp_rpc_subsector = tp_det_id.subsector();

    const int tp_station = tp_det_id.station();  // 1 - 4
    const int tp_ring = tp_det_id.ring();
    const int tp_roll =
        tp_det_id.roll();  // 1 - 3 (decreasing theta; aka A - C; space between rolls is 9 - 15 in theta_fp)
    const int tp_layer = tp_det_id.layer();  // Always 1 in the Endcap, 1 or 2 in the Barrel

    if (tp_region == 0 || (tp_station <= 2 && tp_ring == 3))
      continue;

    const bool is_irpc = tp_station >= 3 && tp_ring == 1;
    if (is_irpc != cluster.isIRPC() || (is_irpc && !context_.config_.irpc_en_))
      continue;

    const auto tp_rpc_type = is_irpc ? rpc::Type::kiRPC : rpc::Type::kRPC;
    const bool tp_is_substitute = tp_ring == 3;
    const auto [strip_low, strip_high] = cluster.stripRange();
    const int tp_strip = (strip_low + strip_high) / 2;

    const int input_bx = cluster.bx();
    const int tp_bx = input_bx + context_.config_.rpc_bx_shift_;

    // Calculate EMTF Info
    int tp_chamber;

    if (tp_rpc_type == rpc::Type::kiRPC) {
      tp_chamber = (tp_rpc_sector - 1) * 3 + tp_rpc_subsector;
    } else {
      tp_chamber = (tp_rpc_sector - 1) * 6 + tp_rpc_subsector;
    }

    const int tp_sector = csc::getTriggerSector(tp_station, tp_ring, tp_chamber);
    const int tp_subsector = csc::getTriggerSubsector(tp_station, tp_chamber);
    const int tp_csc_id = csc::getId(tp_station, tp_ring, tp_chamber);
    const auto tp_csc_facing = csc::getFaceDirection(tp_station, tp_ring, tp_chamber);

    // Assertion checks
    emtf_assert(kMinEndcap <= tp_endcap && tp_endcap <= kMaxEndcap);
    emtf_assert(kMinTrigSector <= tp_sector && tp_sector <= kMaxTrigSector);
    emtf_assert(0 <= tp_subsector && tp_subsector <= 2);
    emtf_assert(1 <= tp_station && tp_station <= 4);
    emtf_assert(1 <= tp_chamber && tp_chamber <= 36);
    emtf_assert((1 <= tp_csc_id) and (tp_csc_id <= 9));

    if (tp_rpc_type == rpc::Type::kiRPC) {
      emtf_assert(tp_ring == 1);
      emtf_assert(1 <= tp_roll && tp_roll <= 5);
      emtf_assert(1 <= tp_strip && tp_strip <= irpc::kChamberStrips);
    } else {
      emtf_assert(2 <= tp_ring && tp_ring <= 3);
      emtf_assert(1 <= tp_roll && tp_roll <= 3);
      emtf_assert(1 <= tp_strip && tp_strip <= rpcfw::kStripsPerRoll);
    }

    // The common TriggerPrimitive constructor needs a strip and BX. All observables come from the TP word.
    TPEntry tp_entry(tp_det_id, RPCDigi(tp_strip, input_bx));
    auto& data = tp_entry.tp_.accessRPCData();
    data.strip_low = strip_low;
    data.strip_hi = strip_high;
    tp_entry.info_.rpc_cluster = cluster;
    tp_entry.info_.bx = tp_bx;

    tp_entry.info_.endcap = tp_endcap;
    tp_entry.info_.endcap_pm = tp_endcap_pm;
    tp_entry.info_.sector = tp_sector;
    tp_entry.info_.subsector = tp_subsector;
    tp_entry.info_.station = tp_station;
    tp_entry.info_.ring = tp_ring;
    tp_entry.info_.roll = tp_roll;
    tp_entry.info_.layer = tp_layer;
    tp_entry.info_.chamber = tp_chamber;

    tp_entry.info_.csc_id = tp_csc_id;
    tp_entry.info_.csc_facing = tp_csc_facing;

    tp_entry.info_.rpc_type = tp_rpc_type;

    tp_entry.info_.flag_substitute = tp_is_substitute;

    bx_tpc_map[tp_bx].push_back(tp_entry);
  }
}
