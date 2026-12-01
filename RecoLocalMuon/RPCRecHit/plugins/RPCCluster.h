/**
 * iRPC cluster quantities use paired Digi measurements; see the prior two-ended RecHit work below.
 * \note Prior two-ended RecHit work: Juhee Song, Hanyang University and Vrije Universiteit Brussel.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, Institute of High Energy Physics (IHEP).
 */
#include <cstdint>
#ifndef RecoLocalMuon_RPCCluster_h
#define RecoLocalMuon_RPCCluster_h
class RPCCluster {
public:
  RPCCluster();
  RPCCluster(int fs, int ls, int bx);
  ~RPCCluster();

  int firstStrip() const;
  int lastStrip() const;
  int clusterSize() const;
  float meanStrip() const;
  int bx() const;

  bool hasTime() const;
  float time() const;
  float timeRMS() const;
  // Measurement uncertainty of the hit that supplied earliestTime(), or -1.
  float earliestTimeError() const;

  bool hasY() const;
  float y() const;
  float yRMS() const;
  // Propagated uncertainty of the unweighted mean, or -1 when unavailable.
  float yError() const;

  // extremes used for iRPC cluster building (y span / time span cuts,
  // earliest time as the cluster time)
  float earliestTime() const;
  float latestTime() const;
  float minY() const;
  float maxY() const;

  void addTime(float time, float timeError = -1);
  void addY(float y, float yError = -1);
  void merge(const RPCCluster& cl);
  void mergeIRPC(const RPCCluster& cl);
  void mergeAcrossMaskedStrip(const RPCCluster& cl);

  bool operator<(const RPCCluster& cl) const;
  bool operator==(const RPCCluster& cl) const;
  bool isAdjacent(const RPCCluster& cl) const;

private:
  void addProperties(const RPCCluster& cl);

  uint16_t fstrip;
  uint16_t lstrip;
  int16_t bunchx;
  float sumStrip_;
  uint16_t nStrips_;

  float sumTime, sumTime2;
  uint16_t nTime;
  float tmin, tmax, earliestTimeError_;

  float sumY, sumY2;
  uint16_t nY;
  float ymin, ymax;
  float sumYError2;
  uint16_t nYErrors;
};
#endif
