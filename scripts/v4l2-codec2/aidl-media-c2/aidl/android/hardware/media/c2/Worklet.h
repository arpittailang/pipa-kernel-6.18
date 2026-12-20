/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\Worklet.aidl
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
#include <aidl/android/hardware/media/c2/SettingResult.h>
#ifdef BINDER_STABILITY_SUPPORT
#include <android/binder_stability.h>
#endif  // BINDER_STABILITY_SUPPORT

namespace aidl::android::hardware::media::c2 {
class FrameData;
class SettingResult;
}  // namespace aidl::android::hardware::media::c2
namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace c2 {
class Worklet {
public:
  typedef std::false_type fixed_size;
  static const char* descriptor;

  int32_t componentId = 0;
  std::vector<uint8_t> tunings;
  std::vector<::aidl::android::hardware::media::c2::SettingResult> failures;
  ::aidl::android::hardware::media::c2::FrameData output;

  binder_status_t readFromParcel(const AParcel* parcel);
  binder_status_t writeToParcel(AParcel* parcel) const;

  inline bool operator==(const Worklet& _rhs) const {
    return std::tie(componentId, tunings, failures, output) == std::tie(_rhs.componentId, _rhs.tunings, _rhs.failures, _rhs.output);
  }
  inline bool operator<(const Worklet& _rhs) const {
    return std::tie(componentId, tunings, failures, output) < std::tie(_rhs.componentId, _rhs.tunings, _rhs.failures, _rhs.output);
  }
  inline bool operator!=(const Worklet& _rhs) const {
    return !(*this == _rhs);
  }
  inline bool operator>(const Worklet& _rhs) const {
    return _rhs < *this;
  }
  inline bool operator>=(const Worklet& _rhs) const {
    return !(*this < _rhs);
  }
  inline bool operator<=(const Worklet& _rhs) const {
    return !(_rhs < *this);
  }

  static const ::ndk::parcelable_stability_t _aidl_stability = ::ndk::STABILITY_VINTF;
  inline std::string toString() const {
    std::ostringstream _aidl_os;
    _aidl_os << "Worklet{";
    _aidl_os << "componentId: " << ::android::internal::ToString(componentId);
    _aidl_os << ", tunings: " << ::android::internal::ToString(tunings);
    _aidl_os << ", failures: " << ::android::internal::ToString(failures);
    _aidl_os << ", output: " << ::android::internal::ToString(output);
    _aidl_os << "}";
    return _aidl_os.str();
  }
};
}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
