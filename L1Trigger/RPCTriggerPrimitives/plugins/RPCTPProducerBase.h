#ifndef L1Trigger_RPCTriggerPrimitives_RPCTPProducerBase_h
#define L1Trigger_RPCTriggerPrimitives_RPCTPProducerBase_h

#include <cstdint>
#include <map>
#include <utility>

#include "DataFormats/RPCDigi/interface/IRPCDigiCollection.h"
#include "DataFormats/RPCDigi/interface/RPCDigiPhase2Collection.h"
#include "FWCore/Framework/interface/ESWatcher.h"
#include "FWCore/Framework/interface/stream/EDProducer.h"
#include "FWCore/ParameterSet/interface/ConfigurationDescriptions.h"
#include "FWCore/ParameterSet/interface/ParameterSet.h"
#include "FWCore/Utilities/interface/EDGetToken.h"
#include "FWCore/Utilities/interface/ESGetToken.h"
#include "Geometry/Records/interface/MuonGeometryRecord.h"
#include "Geometry/RPCGeometry/interface/RPCGeometry.h"

/**
 * \class RPCTPProducerBase
 * \brief Shared RPC/iRPC cluster finding and TP encoding for the software emulator.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group,
 *         Institute of High Energy Physics (IHEP).
 * \note Package separation follows Klaudji's rpc-tp-emtf layout.
 *       Cluster selection and TP encoding are this project's implementation.
 */
class RPCTPProducerBase : public edm::stream::EDProducer<> {
public:
  explicit RPCTPProducerBase(const edm::ParameterSet& config, int detector_type);
  ~RPCTPProducerBase() override;

  static void fillDescriptions(edm::ConfigurationDescriptions& descriptions);
  void produce(edm::Event& event, const edm::EventSetup& setup) override;

private:
  const int detector_type_;
  edm::EDGetTokenT<RPCDigiPhase2Collection> rpc_token_;
  edm::EDGetTokenT<IRPCDigiCollection> irpc_token_;
  edm::ESGetToken<RPCGeometry, MuonGeometryRecord> geometry_token_;
  bool hr_at_positive_y_end_;
  double irpc_signal_speed_;
  double irpc_time_window_ns_;
  int32_t irpc_time_window_half_ticks_{0};
  edm::ESWatcher<MuonGeometryRecord> geometry_watcher_;
  std::map<std::pair<uint32_t, uint16_t>, uint16_t> propagation_ticks_;
  unsigned int irpc_max_y_span_;
  unsigned int irpc_max_clusters_per_roll_bx_;
};

#endif
