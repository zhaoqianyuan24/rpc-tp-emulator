#include <cassert>
#include <iostream>
#include <map>

#include "L1Trigger/L1TMuonEndCapPhase2/interface/Utils/RPCNNFeatureUtils.h"

using namespace emtf::phase2;

int main() {
  EMTFHitCollection hits(3);
  for (unsigned int i = 0; i < hits.size(); ++i) {
    hits[i].setId(i);
    hits[i].setSubsystem(L1TMuon::kRPC);
    hits[i].setFlagValid(true);
    hits[i].setBx(1);
  }
  hits[0].setStation(1);
  hits[0].setRing(2);
  hits[0].setBx(0);
  hits[0].setEmtfTime(8);  // ordinary RPC: 0 ns, must still be marked valid
  hits[1].setStation(3);
  hits[1].setRing(1);
  hits[1].setEmtfTime((2 << 4) | 5);  // iRPC: 26.25 ns
  hits[2].setStation(4);
  hits[2].setRing(1);
  hits[2].setBx(2);
  hits[2].setEmtfTime((2 << 4) | 1);  // iRPC: 41.25 ns

  track_t track{};
  for (auto& mask : track.site_mask)
    mask = 0;
  track.site_mask[5] = 1;
  track.site_mask[7] = 1;
  track.site_mask[8] = 1;
  track.site_segs[5] = 10;
  track.site_segs[7] = 11;
  track.site_segs[8] = 12;
  const std::map<int, int> links{{10, 0}, {11, 1}, {12, 2}};
  const auto x = rpcnn::makeTimingFeatures(track, links, hits, 0, true);
  assert((x == rpcnn::TimingFeatures{0, 0, 84, 132, 1, 0, 1, 1}));
  assert((rpcnn::makeTimingFeatures(track, links, hits, 0, false) == rpcnn::TimingFeatures{}));

  hits[1].setBx(0);
  hits[1].setEmtfTime((3 << 4) | 4);  // -0.625 ns
  assert(rpcnn::firmwareTimeTicks(hits[1], 0) == -2);
  for (int input_bx : {-1, 0, 1}) {
    for (int coarse = 0; coarse < 10; ++coarse) {
      for (int fine = 0; fine < 4; ++fine) {
        // Decode the centered phase even when receiving it on a shifted clock.
        constexpr int rpc_shift = 2;
        hits[1].setBx(input_bx + rpc_shift);
        hits[1].setEmtfTime((fine << 4) | coarse);
        assert(rpcnn::firmwareTimeTicks(hits[1], rpc_shift) == 80 * input_bx + 8 * coarse + 2 * fine - 40);
      }
    }
  }
  hits[0].setEmtfTime(7);  // -1.5625 ns
  assert(rpcnn::firmwareTimeTicks(hits[0], 0) == -5);
  hits[1].setBx(2);
  hits[1].setEmtfTime(5);
  assert(rpcnn::firmwareTimeTicks(hits[1], 2) == 0);

  hits[1].setEmtfTime(10);
  bool rejected = false;
  try {
    rpcnn::firmwareTimeTicks(hits[1], 0);
  } catch (const cms::Exception&) {
    rejected = true;
  }
  assert(rejected);
  std::cout << "RPC NN timing feature tests passed\n";
}
