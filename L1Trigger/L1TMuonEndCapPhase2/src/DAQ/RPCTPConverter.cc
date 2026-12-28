// SectorProcessor converts selected RPC inputs through this adapter using geometry and EMTF LUTs.
// convert(tp, info, hit) fills one caller-owned hit. Keep input filtering in the collector and clustering upstream.
// GeometryTranslator supplies global points in cm. Propagate geometry errors and preserve the TP clock in ns.
#include "L1Trigger/L1TMuonEndCapPhase2/interface/EMTFConfiguration.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/EMTFConstants.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/EMTFContext.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/Data/HostLut.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/Data/SiteLut.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/Data/ZoneLut.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/Utils/DebugUtils.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/Utils/CSCUtils.h"
#include "L1Trigger/RPCTriggerPrimitives/interface/Utils/IRPCFirmwareUtils.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/Utils/RPCUtils.h"
#include "L1Trigger/L1TMuonEndCapPhase2/interface/Utils/TPUtils.h"

#include "L1Trigger/L1TMuonEndCapPhase2/interface/DAQ/RPCTPConverter.h"

using namespace emtf::phase2;

RPCTPConverter::RPCTPConverter(const EMTFContext& context, const int& endcap, const int& sector)
    : context_(context), endcap_(endcap), sector_(sector) {}

// Borrow a valid TP and its matching sector metadata for this call. Fill the supplied hit in place
// with global angles in degrees and integer EMTF coordinates, without retaining event state.
void RPCTPConverter::convert(const TriggerPrimitive& tp, const TPInfo& tp_info, EMTFHit& hit) const {
  // Unpack Id
  const auto& tp_hit_id = tp_info.hit_id;
  const auto& tp_segment_id = tp_info.segment_id;

  // Unpack trigger primitive
  const auto& tp_det_id = tp.detId<RPCDetId>();
  const auto& tp_data = tp.getRPCData();

  // Unpack detector info
  const auto tp_subsystem = L1TMuon::kRPC;

  const int tp_raw_id = tp_det_id.rawId();

  const int tp_endcap_pm = tp_info.endcap_pm;
  const int tp_subsector = tp_info.subsector;
  const int tp_station = tp_info.station;
  const int tp_ring = tp_info.ring;
  const int tp_roll = tp_info.roll;
  const int tp_layer = tp_info.layer;
  const int tp_chamber = tp_info.chamber;

  const auto tp_csc_facing = tp_info.csc_facing;
  const int tp_csc_id = tp_info.csc_id;
  const auto tp_rpc_type = tp_info.rpc_type;

  // Unpack data
  const bool is_irpc = tp_rpc_type == rpc::Type::kiRPC;
  const int tp_strip = (tp_data.strip_low + tp_data.strip_hi) / 2;
  const int tp_bx = tp_info.bx;
  const auto& cluster = tp_info.rpc_cluster;
  const int tp_time_code =
      is_irpc ? irpc::packTPTimeFields(cluster.timeCoarse(), cluster.timeFine()) : cluster.subBX();
  // Global time refers to the input clock, before the optional EMTF BX shift.
  const float tp_time = is_irpc ? irpc::decodeTPTime(tp_data.bx, tp_time_code)
                                : 25. * tp_data.bx + (tp_time_code - 8) * (25. / 16.);
  const auto tp_selection = tp_info.selection;
  const int tp_ilink = tp_info.ilink;
  // A conventional RPC strip is 1.5 times as wide as an iRPC strip.
  const int tp_quality = is_irpc ? cluster.size() : cluster.size() * 3 / 2;

  const GlobalPoint point = context_.geometry_translator_.getGlobalPoint(cluster);
  const float glob_phi = tp::radToDeg(point.phi().value());
  const float glob_theta = tp::radToDeg(point.theta().value());

  // Calculate EMTF Values
  const int emtf_phi = tp::calcPhiInt(sector_, glob_phi);
  const int emtf_bend = 0;
  const int emtf_theta = tp::calcThetaInt(tp_endcap_pm, glob_theta);
  const int emtf_qual = 0;
  const int emtf_site = context_.site_lut_.lookup({tp_subsystem, tp_station, tp_ring});
  const int emtf_host = context_.host_lut_.lookup({tp_subsystem, tp_station, tp_ring});
  const int emtf_zones = context_.zone_lut_.getZones(emtf_host, emtf_theta);

  emtf_assert((0 <= emtf_phi) and (emtf_phi < 5040));
  emtf_assert((1 <= emtf_theta) and (emtf_theta < 128));

  // Get flags
  const bool tp_flag_neighbor = (tp_selection == TPSelection::kNeighbor);
  const bool tp_flag_substitute = tp_info.flag_substitute;
  const bool tp_flag_valid = tp_data.valid;

  // Set all the variables
  hit.setId(tp_hit_id);

  hit.setRawDetId(tp_raw_id);
  hit.setSubsystem(tp_subsystem);
  hit.setEndcap(tp_endcap_pm);
  hit.setSector(sector_);
  hit.setSubsector(tp_subsector);
  hit.setStation(tp_station);
  hit.setRing(tp_ring);
  hit.setLayer(tp_layer);
  hit.setChamber(tp_chamber);

  hit.setCscId(tp_csc_id);
  hit.setCscFR(tp_csc_facing == csc::Facing::kRear);

  hit.setStrip(tp_strip);
  hit.setStripLo(tp_data.strip_low);
  hit.setStripHi(tp_data.strip_hi);

  hit.setWire1(tp_roll);
  hit.setWire2(0);

  hit.setBend(0);

  hit.setBx(tp_bx);
  hit.setSubbx(tp_time_code);
  hit.setEmtfTime(tp_time_code);

  hit.setQuality(tp_quality);
  hit.setPattern(0);

  hit.setGlobPhi(glob_phi);
  hit.setGlobTheta(glob_theta);
  hit.setGlobPerp(point.perp());
  hit.setGlobZ(point.z());
  hit.setGlobTime(tp_time);

  hit.setEmtfChamber(tp_ilink);
  hit.setEmtfSegment(tp_segment_id);
  hit.setEmtfPhi(emtf_phi);
  hit.setEmtfBend(emtf_bend);
  hit.setEmtfTheta1(emtf_theta);
  hit.setEmtfTheta2(0);
  hit.setEmtfQual1(emtf_qual);
  hit.setEmtfQual2(0);
  hit.setEmtfSite(emtf_site);
  hit.setEmtfHost(emtf_host);
  hit.setEmtfZones(emtf_zones);

  hit.setFlagNeighbor(tp_flag_neighbor);
  hit.setFlagSubstitute(tp_flag_substitute);
  hit.setFlagValid(tp_flag_valid);
}
