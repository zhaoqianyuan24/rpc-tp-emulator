/**
 * Persist RPC/iRPC TP words shared by the trigger producers and EMTF.
 * Producers build centered iRPC words through makeIRPC; the original iRPC
 * discriminator identifies archived floor-BX words without altering EDM layout.
 * Time fields need decoding in their own format. isValid checks field ranges.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, Institute of High Energy Physics (IHEP).
 */
#ifndef DataFormats_L1TMuonPhase2_RPCFirmwareCluster_h
#define DataFormats_L1TMuonPhase2_RPCFirmwareCluster_h

#include <cstdint>

class RPCFirmwareCluster {
public:
  enum DetectorType : uint8_t { kRPC = 0, kiRPC = 1 };

  RPCFirmwareCluster() = default;
  // The positional constructor uses the original iRPC phase origin.
  RPCFirmwareCluster(uint32_t rawid,
                     int16_t bx,
                     uint8_t x_code,
                     uint8_t y_code,
                     uint8_t time_coarse,
                     uint8_t time_fine,
                     uint8_t size,
                     uint8_t half_chamber)
      : rawid_(rawid),
        bx_(bx),
        x_code_(x_code),
        y_code_(y_code),
        time_coarse_(time_coarse),
        time_fine_(time_fine),
        size_(size),
        half_chamber_(half_chamber),
        detector_type_(kiRPC) {}

  static RPCFirmwareCluster makeRPC(
      uint32_t rawid, int16_t bx, uint8_t x_code, uint8_t y_code, uint8_t subbx, uint8_t size) {
    RPCFirmwareCluster result(rawid, bx, x_code, y_code, subbx, 0, size, 0);
    result.detector_type_ = kRPC;
    return result;
  }

  static RPCFirmwareCluster makeIRPC(uint32_t rawid,
                                     int16_t bx,
                                     uint8_t x_code,
                                     uint8_t y_code,
                                     uint8_t time_coarse,
                                     uint8_t time_fine,
                                     uint8_t size,
                                     uint8_t half_chamber) {
    RPCFirmwareCluster result(rawid, bx, x_code, y_code, time_coarse, time_fine, size, half_chamber);
    result.detector_type_ = kCenteredIRPC;
    return result;
  }

  uint32_t rawId() const { return rawid_; }
  int16_t bx() const { return bx_; }
  uint8_t xCode() const { return x_code_; }
  uint8_t yCode() const { return y_code_; }
  uint8_t timeCoarse() const { return time_coarse_; }
  uint8_t timeFine() const { return time_fine_; }
  uint8_t size() const { return size_; }
  uint8_t halfChamber() const { return half_chamber_; }
  uint8_t detectorType() const { return hasCenteredIRPCBX() ? static_cast<uint8_t>(kiRPC) : detector_type_; }
  bool isRPC() const { return detector_type_ == kRPC; }
  bool isIRPC() const { return detectorType() == kiRPC; }
  bool hasCenteredIRPCBX() const { return detector_type_ == kCenteredIRPC; }
  uint8_t subBX() const { return time_coarse_; }

  bool isValid() const {
    if (rawid_ == 0 || size_ < 1 || size_ > 8)
      return false;
    if (isRPC())
      return x_code_ >= 2 && x_code_ <= 64 && y_code_ <= 4 && time_coarse_ < 16 && time_fine_ == 0 &&
             half_chamber_ == 0;
    return isIRPC() && x_code_ >= 2 && x_code_ <= 96 && y_code_ <= 30 && time_coarse_ < 10 && time_fine_ < 4 &&
           half_chamber_ < 2;
  }

private:
  static constexpr uint8_t kCenteredIRPC = 2;
  uint32_t rawid_{0};
  int16_t bx_{0};
  uint8_t x_code_{0};
  uint8_t y_code_{0};
  uint8_t time_coarse_{0};
  uint8_t time_fine_{0};
  uint8_t size_{0};
  uint8_t half_chamber_{0};
  uint8_t detector_type_{kiRPC};
};

#endif
