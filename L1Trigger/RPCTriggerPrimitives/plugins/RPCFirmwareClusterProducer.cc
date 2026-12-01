/**
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group,
 *         Institute of High Energy Physics (IHEP).
 */
#include "RPCTPProducerBase.h"
#include "FWCore/Framework/interface/MakerMacros.h"

// Combined RPC/iRPC entry point retained for existing configurations.
class RPCFirmwareClusterProducer : public RPCTPProducerBase {
public:
  explicit RPCFirmwareClusterProducer(const edm::ParameterSet& config) : RPCTPProducerBase(config, 0) {}
};
DEFINE_FWK_MODULE(RPCFirmwareClusterProducer);
