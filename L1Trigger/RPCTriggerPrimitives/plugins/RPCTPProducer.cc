/**
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group,
 *         Institute of High Energy Physics (IHEP).
 */
#include "RPCTPProducerBase.h"
#include "FWCore/Framework/interface/MakerMacros.h"

class RPCTPProducer : public RPCTPProducerBase {
public:
  explicit RPCTPProducer(const edm::ParameterSet& config) : RPCTPProducerBase(config, 1) {}
};
DEFINE_FWK_MODULE(RPCTPProducer);

// Preserve the plugin type used by earlier job configurations.
using RPCTPproducer = RPCTPProducer;
DEFINE_FWK_MODULE(RPCTPproducer);
