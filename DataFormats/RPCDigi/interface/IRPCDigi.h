#ifndef DataFormats_RPCDigi_IRPCDigi_h
#define DataFormats_RPCDigi_IRPCDigi_h

/** \class IRPCDigi
 * Common per-strip iRPC readout for offline reconstruction and TP emulation.
 * \author Borislav Pavlov - University of Sofia
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, Institute of High Energy Physics (IHEP).
 */

#include <cstdint>
#include <iosfwd>

class IRPCDigi {
public:
  IRPCDigi(int strip, uint16_t coarseLR, uint16_t coarseHR, uint8_t fineLR, uint8_t fineHR);
  // Compatibility constructor for the former BX/sub-BX endpoint interface.
  IRPCDigi(int strip, int bxLR, int bxHR, int sbxLR, int sbxHR, int fineLR, int fineHR);
  IRPCDigi();

  bool operator==(const IRPCDigi& digi) const;
  bool operator<(const IRPCDigi& digi) const;
  void print() const;
  int strip() const { return strip_; }
  uint16_t coarseLR() const { return coarseLR_; }
  uint16_t coarseHR() const { return coarseHR_; }
  int fineLR() const { return fineLR_; }
  int fineHR() const { return fineHR_; }

  // The current MC uses a signed relative-time epoch for the 16-bit word.
  // The hardware counter epoch is a separate interface convention.
  static constexpr int32_t signedCoarse(uint16_t coarse) {
    return coarse < 0x8000 ? int32_t(coarse) : int32_t(coarse) - 0x10000;
  }
  // Use this only when a consumer needs a 25 ns grouping key for one endpoint.
  static constexpr int bxFromCoarse(uint16_t coarse) {
    const auto count = signedCoarse(coarse);
    return count >= 0 ? count / 10 : (count - 9) / 10;
  }
  // Legacy source-compatibility views. New code should read the coarse/fine
  // fields directly. These values describe an endpoint in the software epoch;
  // they are not a propagation-corrected hit BX or an EMTF assignment BX.
  // bx()/sbx() are aliases for the LR endpoint. Fine remains a separate word.
  int bx() const { return bxLR(); }
  int sbx() const { return sbxLR(); }
  int bxLR() const { return bxFromCoarse(coarseLR_); }
  int bxHR() const { return bxFromCoarse(coarseHR_); }
  int sbxLR() const { return signedCoarse(coarseLR_) - 10 * bxLR(); }
  int sbxHR() const { return signedCoarse(coarseHR_) - 10 * bxHR(); }

private:
  uint16_t strip_;
  uint16_t coarseLR_;
  uint16_t coarseHR_;
  uint8_t fineLR_;
  uint8_t fineHR_;
};

std::ostream& operator<<(std::ostream& o, const IRPCDigi& digi);
#endif
