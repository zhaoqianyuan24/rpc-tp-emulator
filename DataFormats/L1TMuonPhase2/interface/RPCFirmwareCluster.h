/**
 * Persist RPC/iRPC TP words shared by the trigger producers and EMTF.
 * DataFormats owns only the word layout. Producers encode one-based strips,
 * readers use xCode() and stripRange() before applying geometry. Never add a half-chamber offset.
 * Factories take physical strip counts by value. Check isValid() before reading the detector-specific fields.
 * RPC stores a two-bit size group. The X parity disambiguates the strip count. iRPC keeps the exact count.
 * BX is centered on 25 ns clock ticks. X = first + last - 2 for one-based strip numbers.
 * X starts at zero on strip 1. Even codes mark strip centers and odd codes mark gaps.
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

  // Encode 1..8 contiguous strips once per strip number, even across rolls. A strip center implies an odd count.
  // Pass X 0..62, Y 1..5 and phase 0..15 by value. Invalid inputs fail isValid() without throwing.
  static RPCFirmwareCluster makeRPC(
      uint32_t rawid, int16_t bx, uint8_t x_code, uint8_t y_code, uint8_t subbx, uint8_t strip_count) {
    if (strip_count < 1 || strip_count > 8 || (strip_count & 1) == (x_code & 1))
      return RPCFirmwareCluster(rawid, bx, x_code, y_code, subbx, 0, 0, kInvalid);
    const uint8_t size_code = (strip_count - 1) / 2;
    return RPCFirmwareCluster(rawid, bx, x_code, y_code, subbx, 0, size_code, kRPCOneBasedY);
  }

  // Copy one full-chamber iRPC word by value. X spans 0..190, Y spans 1..31 and size spans 1..8.
  // The centered phase uses 2.5 ns coarse ticks (0..9) and 0.625 ns fine ticks (0..3).
  static RPCFirmwareCluster makeIRPC(
      uint32_t rawid, int16_t bx, uint8_t x_code, uint8_t y_code, uint8_t time_coarse, uint8_t time_fine, uint8_t size) {
    return RPCFirmwareCluster(rawid, bx, x_code, y_code, time_coarse, time_fine, size, kIRPCZeroBasedX);
  }

  // Accessors copy the encoded fields without validation, mutation or exceptions.
  uint32_t rawId() const { return rawid_; }
  int16_t bx() const { return bx_; }
  uint8_t xCode() const { return x_code_; }
  uint8_t yCode() const { return y_code_; }
  uint8_t timeCoarse() const { return time_coarse_; }
  uint8_t timeFine() const { return time_fine_; }
  uint8_t sizeCode() const { return size_; }
  uint8_t detectorType() const { return isRPC() ? kRPC : (isIRPC() ? kiRPC : kInvalid); }
  bool isRPC() const { return detector_type_ == kRPCOneBasedY; }
  bool isIRPC() const { return detector_type_ == kIRPCZeroBasedX; }
  uint8_t subBX() const { return time_coarse_; }

  // Return the physical count for endpoint recovery. Unsupported formats and invalid size fields yield zero.
  // For RPC, X is odd at a gap, selecting the even member of each pair (1/2, 3/4, 5/6, 7/8).
  uint8_t size() const {
    if (isRPC())
      return size_ <= 3 ? 2 * size_ + 1 + (x_code_ & 1) : 0;
    return isIRPC() && size_ <= 8 ? size_ : 0;
  }

  // Pack one conventional RPC slot by value for firmware comparisons. BX and detector ID are external.
  // Invalid or non-RPC inputs yield the reserved roll code 7 without throwing. Y zero is reserved.
  uint16_t rpcWord() const {
    if (!isRPC() || !isValid())
      return 0x0007;
    return static_cast<uint16_t>((subBX() << 11) | (xCode() << 5) | (sizeCode() << 3) | yCode());
  }

  // Recover inclusive one-based strip numbers by value without geometry or state changes.
  // A half-strip center requires an even size. Invalid formats, parity or bounds return (0,0).
  std::pair<int, int> stripRange() const {
    const int strip_count = size();
    if (strip_count == 0)
      return {0, 0};
    const int twice_center = x_code_ + 2;
    const int twice_first = twice_center - (strip_count - 1);
    if (twice_first < 2 || twice_first % 2 != 0)
      return {0, 0};
    const int first = twice_first / 2;
    const int last = first + strip_count - 1;
    if (last > (isRPC() ? 32 : 96))
      return {0, 0};
    return {first, last};
  }

  // Reject unsupported formats and inconsistent fields before geometry lookup. No exceptions.
  bool isValid() const {
    if (rawid_ == 0 || stripRange().first == 0)
      return false;
    if (isRPC())
      return y_code_ >= 1 && y_code_ <= 5 && time_coarse_ < 16 && time_fine_ == 0;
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

  // Format 11 used Y 0..4. Reusing its tag would map codes 1..4 to the wrong roll positions.
  static constexpr uint8_t kRPCOneBasedY = 12;
  static constexpr uint8_t kIRPCZeroBasedX = 9;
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
