/**
 * iRPC cluster quantities use paired Digi measurements; see the prior two-ended RecHit work below.
 * \note Prior two-ended RecHit work: Juhee Song, Hanyang University and Vrije Universiteit Brussel.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, Institute of High Energy Physics (IHEP).
 */
#include "RPCCluster.h"
#include <iostream>
#include <fstream>
#include <cmath>
#include <limits>

using namespace std;

RPCCluster::RPCCluster()
    : fstrip(0),
      lstrip(0),
      bunchx(0),
      sumStrip_(0),
      nStrips_(0),
      sumTime(0),
      sumTime2(0),
      nTime(0),
      tmin(std::numeric_limits<float>::max()),
      tmax(-std::numeric_limits<float>::max()),
      earliestTimeError_(-1),
      sumY(0),
      sumY2(0),
      nY(0),
      ymin(std::numeric_limits<float>::max()),
      ymax(-std::numeric_limits<float>::max()),
      sumYError2(0),
      nYErrors(0) {}

RPCCluster::RPCCluster(int fs, int ls, int bx)
    : fstrip(fs),
      lstrip(ls),
      bunchx(bx),
      sumStrip_((fs + ls) * (ls - fs + 1) / 2.f),
      nStrips_(ls - fs + 1),
      sumTime(0),
      sumTime2(0),
      nTime(0),
      tmin(std::numeric_limits<float>::max()),
      tmax(-std::numeric_limits<float>::max()),
      earliestTimeError_(-1),
      sumY(0),
      sumY2(0),
      nY(0),
      ymin(std::numeric_limits<float>::max()),
      ymax(-std::numeric_limits<float>::max()),
      sumYError2(0),
      nYErrors(0) {}

RPCCluster::~RPCCluster() {}

int RPCCluster::firstStrip() const { return fstrip; }
int RPCCluster::lastStrip() const { return lstrip; }
int RPCCluster::clusterSize() const { return lstrip - fstrip + 1; }
float RPCCluster::meanStrip() const { return nStrips_ ? sumStrip_ / nStrips_ : 0.f; }
int RPCCluster::bx() const { return bunchx; }

bool RPCCluster::hasTime() const { return nTime > 0; }
float RPCCluster::time() const { return hasTime() ? sumTime / nTime : 0; }
float RPCCluster::timeRMS() const {
  return hasTime() ? sqrt(max(0.F, sumTime2 * nTime - sumTime * sumTime)) / nTime : -1;
}

float RPCCluster::earliestTime() const { return hasTime() ? tmin : 0; }
float RPCCluster::earliestTimeError() const { return hasTime() ? earliestTimeError_ : -1; }
float RPCCluster::latestTime() const { return hasTime() ? tmax : 0; }
float RPCCluster::minY() const { return hasY() ? ymin : 0; }
float RPCCluster::maxY() const { return hasY() ? ymax : 0; }

bool RPCCluster::hasY() const { return nY > 0; }
float RPCCluster::y() const { return hasY() ? sumY / nY : 0; }
float RPCCluster::yRMS() const { return hasY() ? sqrt(max(0.F, sumY2 * nY - sumY * sumY)) / nY : -1; }
float RPCCluster::yError() const { return hasY() && nYErrors == nY ? sqrt(sumYError2) / nY : -1; }

bool RPCCluster::isAdjacent(const RPCCluster& cl) const {
  return ((cl.firstStrip() == this->firstStrip() - 1) && (cl.bx() == this->bx()));
}

void RPCCluster::addTime(const float time, const float timeError) {
  ++nTime;
  sumTime += time;
  sumTime2 += time * time;
  if (time < tmin) {
    tmin = time;
    earliestTimeError_ = std::isfinite(timeError) && timeError > 0 ? timeError : -1;
  }
  if (time > tmax)
    tmax = time;
}

void RPCCluster::addY(const float y, const float yError) {
  ++nY;
  sumY += y;
  sumY2 += y * y;
  if (y < ymin)
    ymin = y;
  if (y > ymax)
    ymax = y;
  if (std::isfinite(yError) && yError > 0) {
    sumYError2 += yError * yError;
    ++nYErrors;
  }
}

void RPCCluster::merge(const RPCCluster& cl) {
  if (!this->isAdjacent(cl))
    return;
  fstrip = cl.firstStrip();
  addProperties(cl);
}

void RPCCluster::mergeIRPC(const RPCCluster& cl) {
  // The caller verifies adjacency, mask status, and full-cluster y/time spans.
  fstrip = std::min(fstrip, cl.fstrip);
  lstrip = std::max(lstrip, cl.lstrip);
  addProperties(cl);
}

void RPCCluster::mergeAcrossMaskedStrip(const RPCCluster& cl) {
  if (cl.bx() != this->bx() || this->firstStrip() - cl.lastStrip() != 2)
    return;
  fstrip = cl.firstStrip();
  addProperties(cl);
}

void RPCCluster::addProperties(const RPCCluster& cl) {
  sumStrip_ += cl.sumStrip_;
  nStrips_ += cl.nStrips_;
  nTime += cl.nTime;
  sumTime += cl.sumTime;
  sumTime2 += cl.sumTime2;
  if (cl.nTime > 0) {
    if (cl.tmin < tmin) {
      tmin = cl.tmin;
      earliestTimeError_ = cl.earliestTimeError_;
    }
    if (cl.tmax > tmax)
      tmax = cl.tmax;
  }

  nY += cl.nY;
  sumY += cl.sumY;
  sumY2 += cl.sumY2;
  sumYError2 += cl.sumYError2;
  nYErrors += cl.nYErrors;
  if (cl.nY > 0) {
    if (cl.ymin < ymin)
      ymin = cl.ymin;
    if (cl.ymax > ymax)
      ymax = cl.ymax;
  }
}

bool RPCCluster::operator<(const RPCCluster& cl) const {
  if (cl.bx() != this->bx())
    return cl.bx() < this->bx();
  if (cl.firstStrip() != this->firstStrip())
    return cl.firstStrip() < this->firstStrip();

  // Distinct iRPC clusters may start on the same strip in the same BX,
  // but differ in their two-ended reconstructed time or local y.
  if (hasY() != cl.hasY())
    return hasY() < cl.hasY();
  if (hasY()) {
    if (hasTime() != cl.hasTime())
      return hasTime() < cl.hasTime();
    if (hasTime() && earliestTime() != cl.earliestTime())
      return earliestTime() < cl.earliestTime();
    if (y() != cl.y())
      return y() < cl.y();
    if (lastStrip() != cl.lastStrip())
      return lastStrip() < cl.lastStrip();
  }
  return false;
}

bool RPCCluster::operator==(const RPCCluster& cl) const {
  return ((this->clusterSize() == cl.clusterSize()) && (this->bx() == cl.bx()) &&
          (this->firstStrip() == cl.firstStrip()));
}
