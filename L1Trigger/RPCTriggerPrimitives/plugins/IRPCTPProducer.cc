/**
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group,
 *         Institute of High Energy Physics (IHEP).
 */
#include "RPCTPProducerBase.h"
#include "FWCore/Framework/interface/MakerMacros.h"

class IRPCTPProducer : public RPCTPProducerBase {
public:
  explicit IRPCTPProducer(const edm::ParameterSet& config) : RPCTPProducerBase(config, 2) {}
};
DEFINE_FWK_MODULE(IRPCTPProducer);

// Preserve the plugin type used by earlier job configurations.
using iRPCTPproducer = IRPCTPProducer;
DEFINE_FWK_MODULE(iRPCTPproducer);
