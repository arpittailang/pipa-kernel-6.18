/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl\android\hardware\media\bufferpool2\BufferStatus.aidl
 */
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <android/binder_enums.h>
#ifdef BINDER_STABILITY_SUPPORT
#include <android/binder_stability.h>
#endif  // BINDER_STABILITY_SUPPORT

namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace bufferpool2 {
enum class BufferStatus : int32_t {
  NOT_USED = 0,
  USED = 1,
  TRANSFER_TO = 2,
  TRANSFER_FROM = 3,
  TRANSFER_TIMEOUT = 4,
  TRANSFER_LOST = 5,
  TRANSFER_FETCH = 6,
  TRANSFER_OK = 7,
  TRANSFER_ERROR = 8,
  INVALIDATION_ACK = 9,
};

}  // namespace bufferpool2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace bufferpool2 {
[[nodiscard]] static inline std::string toString(BufferStatus val) {
  switch(val) {
  case BufferStatus::NOT_USED:
    return "NOT_USED";
  case BufferStatus::USED:
    return "USED";
  case BufferStatus::TRANSFER_TO:
    return "TRANSFER_TO";
  case BufferStatus::TRANSFER_FROM:
    return "TRANSFER_FROM";
  case BufferStatus::TRANSFER_TIMEOUT:
    return "TRANSFER_TIMEOUT";
  case BufferStatus::TRANSFER_LOST:
    return "TRANSFER_LOST";
  case BufferStatus::TRANSFER_FETCH:
    return "TRANSFER_FETCH";
  case BufferStatus::TRANSFER_OK:
    return "TRANSFER_OK";
  case BufferStatus::TRANSFER_ERROR:
    return "TRANSFER_ERROR";
  case BufferStatus::INVALIDATION_ACK:
    return "INVALIDATION_ACK";
  default:
    return std::to_string(static_cast<int32_t>(val));
  }
}
}  // namespace bufferpool2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
namespace ndk {
namespace internal {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc++17-extensions"
template <>
constexpr inline std::array<aidl::android::hardware::media::bufferpool2::BufferStatus, 10> enum_values<aidl::android::hardware::media::bufferpool2::BufferStatus> = {
  aidl::android::hardware::media::bufferpool2::BufferStatus::NOT_USED,
  aidl::android::hardware::media::bufferpool2::BufferStatus::USED,
  aidl::android::hardware::media::bufferpool2::BufferStatus::TRANSFER_TO,
  aidl::android::hardware::media::bufferpool2::BufferStatus::TRANSFER_FROM,
  aidl::android::hardware::media::bufferpool2::BufferStatus::TRANSFER_TIMEOUT,
  aidl::android::hardware::media::bufferpool2::BufferStatus::TRANSFER_LOST,
  aidl::android::hardware::media::bufferpool2::BufferStatus::TRANSFER_FETCH,
  aidl::android::hardware::media::bufferpool2::BufferStatus::TRANSFER_OK,
  aidl::android::hardware::media::bufferpool2::BufferStatus::TRANSFER_ERROR,
  aidl::android::hardware::media::bufferpool2::BufferStatus::INVALIDATION_ACK,
};
#pragma clang diagnostic pop
}  // namespace internal
}  // namespace ndk
