// Check the L1 muon RPCData adapter with owned inputs and no event or geometry services.
// main() compares inclusive strip numbers, unshifted BX and times in ns. Failures propagate as exceptions.
// Legacy inputs must never be interpreted as firmware codes, including X code zero.
#include <stdexcept>

#include "DataFormats/L1TMuon/interface/CPPFDigi.h"
#include "DataFormats/L1TMuonPhase2/interface/RPCFirmwareCluster.h"
#include "DataFormats/MuonDetId/interface/RPCDetId.h"
#include "DataFormats/RPCDigi/interface/RPCDigi.h"
#include "DataFormats/RPCRecHit/interface/RPCRecHit.h"
#include "FWCore/Utilities/interface/Exception.h"
#include "L1Trigger/L1TMuon/interface/MuonTriggerPrimitive.h"

namespace {
  using TP = L1TMuon::TriggerPrimitive;
  using Firmware = TP::RPCData::Firmware;

  void require(bool condition, const char* message) {
    if (!condition)
      throw std::runtime_error(message);
  }

  void requireRejected(const RPCDetId& id, const RPCFirmwareCluster& word) {
    try {
      const TP tp(id, word);
    } catch (const cms::Exception& ex) {
      if (ex.category() != "InvalidRPCTP")
        throw;
      return;
    }
    throw std::runtime_error("Malformed RPC word reached the trigger");
  }
}  // namespace

int main() {
  const RPCDetId rpc(1, 2, 2, 1, 1, 1, 1);
  const RPCDetId irpc(-1, 1, 3, 1, 1, 1, 1);
  for (int bx : {-1, 0, 1}) {
    for (int phase = 0; phase < 16; ++phase) {
      const TP tp(rpc, RPCFirmwareCluster::makeRPC(rpc.rawId(), bx, 7, 2, phase, 2));
      const auto data = tp.getRPCData();
      require(data.firmware == Firmware::kRPC && data.valid && !data.isCPPF, "RPC source");
      require(data.strip_low == 4 && data.strip_hi == 5 && tp.getStrip() == 4, "RPC strip interval");
      require(data.x_code == 7 && data.y_code == 2, "RPC roll gap");
      require(data.time_code == phase && tp.getBX() == bx && data.time == 25. * bx + (phase - 8) * 1.5625,
              "RPC phase or unshifted BX");
    }
    for (int phase = 0; phase < 40; ++phase) {
      const TP tp(irpc, RPCFirmwareCluster::makeIRPC(irpc.rawId(), bx, 95, 16, phase / 4, phase % 4, 2));
      const auto data = tp.getRPCData();
      require(data.firmware == Firmware::kiRPC && data.valid && !data.isCPPF, "iRPC source");
      require(data.strip_low == 48 && data.strip_hi == 49 && tp.getStrip() == 48, "iRPC chamber midpoint");
      require(data.x_code == 95 && data.y_code == 16, "iRPC position codes");
      require(data.time_code == phase && tp.getBX() == bx && data.time == 25. * bx + (phase - 20) * 0.625,
              "iRPC coarse/fine packing or unshifted BX");
      TP copy(tp);
      TP assigned;
      assigned = copy;
      require(assigned == tp && assigned.getRPCData().time_code == phase, "RPCData copy or assignment");
    }
  }

  for (int count = 1; count <= 8; ++count) {
    const auto word = RPCFirmwareCluster::makeRPC(rpc.rawId(), 0, 2 * (12 - 1) + count - 1, 3, 8, count);
    const auto data = TP(rpc, word).getRPCData();
    require(data.strip_low == 12 && data.strip_hi == 12 + count - 1, "RPCData must use the decoded strip count");
  }
  const TP rpcFirst(rpc, RPCFirmwareCluster::makeRPC(rpc.rawId(), 0, 0, 1, 0, 1));
  const TP rpcLast(rpc, RPCFirmwareCluster::makeRPC(rpc.rawId(), 0, 62, 5, 15, 1));
  require(rpcFirst.getRPCData().valid && rpcFirst.getRPCData().x_code == 0 && rpcFirst.getStrip() == 1, "RPC strip 1");
  require(rpcLast.getStrip() == 32 && rpcLast.getRPCData().x_code == 62, "RPC strip 32");
  require(rpcFirst.getRPCData().y_code == 1 && rpcLast.getRPCData().y_code == 5, "RPC outer rolls");
  requireRejected(rpc, RPCFirmwareCluster::makeRPC(rpc.rawId(), 0, 63, 1, 0, 2));
  for (int bad : {0, 6, 7})
    requireRejected(rpc, RPCFirmwareCluster::makeRPC(rpc.rawId(), 0, 0, bad, 0, 1));
  const TP zero(irpc, RPCFirmwareCluster::makeIRPC(irpc.rawId(), 0, 0, 1, 0, 0, 1));
  require(zero.getRPCData().valid && zero.getRPCData().x_code == 0 && zero.getStrip() == 1, "iRPC strip 1");
  requireRejected(irpc, RPCFirmwareCluster::makeIRPC(irpc.rawId(), 0, 191, 1, 0, 0, 2));
  const TP first(irpc, RPCFirmwareCluster::makeIRPC(irpc.rawId(), 0, 190, 1, 0, 0, 1));
  const TP last(irpc, RPCFirmwareCluster::makeIRPC(irpc.rawId(), 0, 190, 31, 0, 0, 1));
  require(!(first == last) && last.getStrip() == 96, "iRPC Y code lost at strip 96");
  TP changed(first);
  changed.accessRPCData().time_code = 1;
  require(!(changed == first), "time code missing from comparison");
  requireRejected(irpc, RPCFirmwareCluster::makeIRPC(irpc.rawId(), 0, 0, 0, 4, 0, 1));
  requireRejected(rpc, RPCFirmwareCluster::makeIRPC(irpc.rawId(), 0, 0, 1, 4, 0, 1));
  requireRejected(rpc, RPCFirmwareCluster::makeIRPC(rpc.rawId(), 0, 0, 1, 4, 0, 1));

  const auto digi = TP(rpc, RPCDigi(12, -1)).getRPCData();
  require(digi.firmware == Firmware::kNone && digi.strip == 12 && digi.bx == -1, "legacy RPCDigi");
  RPCRecHit hit(irpc, 0, 4, 3, LocalPoint(1.f, 2.f, 0.f), LocalError());
  hit.setTimeAndError(-2.f, 0.5f);
  const auto rec = TP(irpc, hit).getRPCData();
  require(rec.firmware == Firmware::kNone && rec.strip_low == 4 && rec.strip_hi == 6 && rec.x == 1.f &&
              rec.y == 2.f && rec.time == -2.f,
          "legacy RPCRecHit");
  const l1t::CPPFDigi input(rpc, 1, 23, 12, 1, 0, 0, 1, 2, 4, 2, 0.f, 0.f);
  const auto cppf = TP(rpc, input).getRPCData();
  require(cppf.firmware == Firmware::kNone && cppf.isCPPF && cppf.phi_int == 23 && cppf.theta_int == 12,
          "legacy CPPF");
}
