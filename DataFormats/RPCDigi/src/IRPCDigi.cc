/** \file
 * \author Borislav Pavlov - University of Sofia
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, Institute of High Energy Physics (IHEP).
 */
#include "DataFormats/RPCDigi/interface/IRPCDigi.h"
#include <iostream>

IRPCDigi::IRPCDigi(int strip, uint16_t coarseLR, uint16_t coarseHR, uint8_t fineLR, uint8_t fineHR)
    : strip_(strip), coarseLR_(coarseLR), coarseHR_(coarseHR), fineLR_(fineLR), fineHR_(fineHR) {}

IRPCDigi::IRPCDigi(int strip, int bxLR, int bxHR, int sbxLR, int sbxHR, int fineLR, int fineHR)
    : IRPCDigi(strip,
               static_cast<uint16_t>(10LL * bxLR + sbxLR),
               static_cast<uint16_t>(10LL * bxHR + sbxHR),
               static_cast<uint8_t>(fineLR),
               static_cast<uint8_t>(fineHR)) {}

IRPCDigi::IRPCDigi() : strip_(0), coarseLR_(0), coarseHR_(0), fineLR_(0), fineHR_(0) {}

// Preserve the existing same-strip/LR-BX identity convention using the native word.
bool IRPCDigi::operator==(const IRPCDigi& digi) const {
  return strip_ == digi.strip_ && bxFromCoarse(coarseLR_) == bxFromCoarse(digi.coarseLR_);
}

bool IRPCDigi::operator<(const IRPCDigi& digi) const {
  const int thisBX = bxFromCoarse(coarseLR_);
  const int otherBX = bxFromCoarse(digi.coarseLR_);
  if (otherBX == thisBX)
    return digi.strip_ < strip_;
  return otherBX < thisBX;
}

std::ostream& operator<<(std::ostream& o, const IRPCDigi& digi) {
  return o << "strip " << digi.strip() << " HR " << digi.coarseHR() << ':' << digi.fineHR() << " LR " << digi.coarseLR()
           << ':' << digi.fineLR();
}
void IRPCDigi::print() const { std::cout << *this << std::endl; }
