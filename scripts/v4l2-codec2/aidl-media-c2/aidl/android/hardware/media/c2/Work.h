/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\Work.aidl
 */
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <android/binder_interface_utils.h>
#include <android/binder_parcelable_utils.h>
#include <android/binder_to_string.h>
#include <aidl/android/hardware/media/c2/FrameData.h>
#include <aidl/android/hardware/media/c2/Status.h>
#include <aidl/android/hardware/media/c2/Worklet.h>
#ifdef BINDER_STABILITY_SUPPORT
#include <android/binder_stability.h>
#endif  // BINDER_STABILITY_SUPPORT

namespace aidl::android::hardware::media::c2 {
class FrameData;
class Status;
class Worklet;
}  // namespace aidl::android::hardware::media::c2
namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace c2 {
class Work {
public:
  typedef std::false_type fixed_size;
  static const char* descriptor;

  std::vector<uint8_t> chainInfo;
  ::aidl::android::hardware::media::c2::FrameData input;
  std::vector<::aidl::android::hardware::media::c2::Worklet> worklets;
  int32_t workletsProcessed = 0;
  ::aidl::android::hardware::media::c2::Status result;

  binder_status_t readFromParcel(const AParcel* parcel);
  binder_status_t writeToParcel(AParcel* parcel) const;

  inline bool operator==(const Work& _rhs) const {
    return std::tie(chainInfo, input, worklets, workletsProcessed, result) == std::tie(_rhs.chainInfo, _rhs.input, _rhs.worklets, _rhs.workletsProcessed, _rhs.result);
  }
  inline bool operator<(const Work& _rhs) const {
    return std::tie(chainInfo, input, worklets, workletsProcessed, result) < std::tie(_rhs.chainInfo, _rhs.input, _rhs.worklets, _rhs.workletsProcessed, _rhs.result);
  }
  inline bool operator!=(const Work& _rhs) const {
    return !(*this == _rhs);
  }
  inline bool operator>(const Work& _rhs) const {
    return _rhs < *this;
  }
  inline bool operator>=(const Work& _rhs) const {
    return !(*this < _rhs);
  }
  inline bool operator<=(const Work& _rhs) const {
    return !(_rhs < *this);
  }

  static const ::ndk::parcelable_stability_t _aidl_stability = ::ndk::STABILITY_VINTF;
  inline std::string toString() const {
    std::ostringstream _aidl_os;
    _aidl_os << "Work{";
    _aidl_os << "chainInfo: " << ::android::internal::ToString(chainInfo);
    _aidl_os << ", input: " << ::android::internal::ToString(input);
    _aidl_os << ", worklets: " << ::android::internal::ToString(worklets);
    _aidl_os << ", workletsProcessed: " << ::android::internal::ToString(workletsProcessed);
    _aidl_os << ", result: " << ::android::internal::ToString(result);
    _aidl_os << "}";
    return _aidl_os.str();
  }
};
}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
