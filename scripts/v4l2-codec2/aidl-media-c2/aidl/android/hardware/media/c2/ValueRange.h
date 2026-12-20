/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\ValueRange.aidl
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
#ifdef BINDER_STABILITY_SUPPORT
#include <android/binder_stability.h>
#endif  // BINDER_STABILITY_SUPPORT

namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace c2 {
class ValueRange {
public:
  typedef std::false_type fixed_size;
  static const char* descriptor;

  int64_t min = 0L;
  int64_t max = 0L;
  int64_t step = 0L;
  int64_t num = 0L;
  int64_t denom = 0L;

  binder_status_t readFromParcel(const AParcel* parcel);
  binder_status_t writeToParcel(AParcel* parcel) const;

  inline bool operator==(const ValueRange& _rhs) const {
    return std::tie(min, max, step, num, denom) == std::tie(_rhs.min, _rhs.max, _rhs.step, _rhs.num, _rhs.denom);
  }
  inline bool operator<(const ValueRange& _rhs) const {
    return std::tie(min, max, step, num, denom) < std::tie(_rhs.min, _rhs.max, _rhs.step, _rhs.num, _rhs.denom);
  }
  inline bool operator!=(const ValueRange& _rhs) const {
    return !(*this == _rhs);
  }
  inline bool operator>(const ValueRange& _rhs) const {
    return _rhs < *this;
  }
  inline bool operator>=(const ValueRange& _rhs) const {
    return !(*this < _rhs);
  }
  inline bool operator<=(const ValueRange& _rhs) const {
    return !(_rhs < *this);
  }

  static const ::ndk::parcelable_stability_t _aidl_stability = ::ndk::STABILITY_VINTF;
  inline std::string toString() const {
    std::ostringstream _aidl_os;
    _aidl_os << "ValueRange{";
    _aidl_os << "min: " << ::android::internal::ToString(min);
    _aidl_os << ", max: " << ::android::internal::ToString(max);
    _aidl_os << ", step: " << ::android::internal::ToString(step);
    _aidl_os << ", num: " << ::android::internal::ToString(num);
    _aidl_os << ", denom: " << ::android::internal::ToString(denom);
    _aidl_os << "}";
    return _aidl_os.str();
  }
};
}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
