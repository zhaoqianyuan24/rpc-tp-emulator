/**
 * Persist RPC/iRPC TP words shared by the trigger producers and EMTF.
 * DataFormats owns only the word layout. Producers encode one-based strips,
 * readers use xCode() and stripRange() before applying geometry. Never add a half-chamber offset.
 * Factories copy scalar fields without validation or allocation. Check isValid() before use.
 * BX is centered on 25 ns clock ticks. xCode = first + last - 1. Odd codes mark centers, even codes mark gaps.
 * Both detectors count covered strip numbers once, including when two RPC rolls share a number.
 * \author Qianyuan Zhao <qianyuan.zhao@cern.ch>, CERN RPC Group, Institute of High Energy Physics (IHEP).
 */
#ifndef DataFormats_L1TMuonPhase2_RPCFirmwareCluster_h
#define DataFormats_L1TMuonPhase2_RPCFirmwareCluster_h

#include <cstdint>
#include <utility>

class RPCFirmwareCluster {
public:
  enum DetectorType : uint8_t { kRPC = 0, kiRPC = 1, kInvalid = 255 };

  // ROOT fills a default word during deserialization. It has no valid detector ID until populated.
  RPCFirmwareCluster() = default;

  // Copy an RPC word by value. X spans 1..63 and shared strips count once in size (1..8).
  // The roll code (0..4) carries the other coordinate. Check isValid() before decoding the sub-BX (0..15).
  static RPCFirmwareCluster makeRPC(
      uint32_t rawid, int16_t bx, uint8_t x_code, uint8_t y_code, uint8_t subbx, uint8_t size) {
    return RPCFirmwareCluster(rawid, bx, x_code, y_code, subbx, 0, size, kOneBasedRPC);
  }

  // Copy one full-chamber iRPC word by value. X spans 1..191, Y spans 1..31 and size spans 1..8.
  // The centered phase uses 2.5 ns coarse ticks (0..9) and 0.625 ns fine ticks (0..3).
  static RPCFirmwareCluster makeIRPC(
      uint32_t rawid, int16_t bx, uint8_t x_code, uint8_t y_code, uint8_t time_coarse, uint8_t time_fine, uint8_t size) {
    return RPCFirmwareCluster(rawid, bx, x_code, y_code, time_coarse, time_fine, size, kOneBasedIRPC);
  }

  // Accessors copy the encoded fields without validation, mutation or exceptions.
  uint32_t rawId() const { return rawid_; }
  int16_t bx() const { return bx_; }
  uint8_t xCode() const { return x_code_; }
  uint8_t yCode() const { return y_code_; }
  uint8_t timeCoarse() const { return time_coarse_; }
  uint8_t timeFine() const { return time_fine_; }
  uint8_t size() const { return size_; }
  uint8_t detectorType() const { return isRPC() ? kRPC : (isIRPC() ? kiRPC : kInvalid); }
  bool isRPC() const { return detector_type_ == kOneBasedRPC; }
  bool isIRPC() const { return detector_type_ == kOneBasedIRPC; }
  uint8_t subBX() const { return time_coarse_; }

  // Recover inclusive one-based strip numbers by value without geometry or state changes.
  // A half-strip center requires an even size. Invalid formats, parity or bounds return (0,0).
  std::pair<int, int> stripRange() const {
    if ((!isRPC() && !isIRPC()) || size_ < 1 || size_ > 8)
      return {0, 0};
    const int twice_first = x_code_ - size_ + 2;
    if (twice_first < 2 || twice_first % 2 != 0)
      return {0, 0};
    const int first = twice_first / 2;
    const int last = first + size_ - 1;
    if (last > (isRPC() ? 32 : 96))
      return {0, 0};
    return {first, last};
  }

  // Reject unsupported formats and inconsistent fields before geometry lookup. No exceptions.
  bool isValid() const {
    if (rawid_ == 0 || stripRange().first == 0)
      return false;
    if (isRPC())
      return y_code_ <= 4 && time_coarse_ < 16 && time_fine_ == 0;
    return y_code_ >= 1 && y_code_ <= 31 && time_coarse_ < 10 && time_fine_ < 4;
  }

private:
  RPCFirmwareCluster(uint32_t rawid,
                     int16_t bx,
                     uint8_t x_code,
                     uint8_t y_code,
                     uint8_t time_coarse,
                     uint8_t time_fine,
                     uint8_t size,
                     uint8_t format)
      : rawid_(rawid),
        bx_(bx),
        x_code_(x_code),
        y_code_(y_code),
        time_coarse_(time_coarse),
        time_fine_(time_fine),
        size_(size),
        detector_type_(format) {}

  // Format 7 used Y = 0..30. A new tag prevents a silent half-segment shift on old files.
  static constexpr uint8_t kOneBasedRPC = 6;
  static constexpr uint8_t kOneBasedIRPC = 8;
  uint32_t rawid_{0};
  int16_t bx_{0};
  uint8_t x_code_{0};
  uint8_t y_code_{0};
  uint8_t time_coarse_{0};
  uint8_t time_fine_{0};
  uint8_t size_{0};
  uint8_t detector_type_{kInvalid};
};

#endif
