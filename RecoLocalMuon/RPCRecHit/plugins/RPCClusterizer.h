#ifndef RecoLocalMuon_RPCClusterizer_h
#define RecoLocalMuon_RPCClusterizer_h
/** \class RPCClusterizer
 *  \author M. Maggi -- INFN Bari
 * \note Prior two-ended RecHit work: Juhee Song, Hanyang University and Vrije Universiteit Brussel.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, Institute of High Energy Physics (IHEP).
*/

#include "RPCClusterContainer.h"
#include "RPCCluster.h"
#include "RPCRollMask.h"
#include "DataFormats/RPCDigi/interface/RPCDigiCollection.h"

class RPCClusterizer {
public:
  RPCClusterizer() {}
  ~RPCClusterizer() {}
  RPCClusterContainer doAction(const RPCDigiCollection::Range& digiRange);
  RPCClusterContainer doIRPCAction(const RPCDigiCollection::Range& digiRange, const RollMask& mask);
  static bool compatibleIRPC(const RPCCluster& a, const RPCCluster& b);
};
#endif
