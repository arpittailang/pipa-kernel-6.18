/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\Status.aidl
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
class Status {
public:
  typedef std::false_type fixed_size;
  static const char* descriptor;

  int32_t status = 0;

  binder_status_t readFromParcel(const AParcel* parcel);
  binder_status_t writeToParcel(AParcel* parcel) const;

  inline bool operator==(const Status& _rhs) const {
    return std::tie(status) == std::tie(_rhs.status);
  }
  inline bool operator<(const Status& _rhs) const {
    return std::tie(status) < std::tie(_rhs.status);
  }
  inline bool operator!=(const Status& _rhs) const {
    return !(*this == _rhs);
  }
  inline bool operator>(const Status& _rhs) const {
    return _rhs < *this;
  }
  inline bool operator>=(const Status& _rhs) const {
    return !(*this < _rhs);
  }
  inline bool operator<=(const Status& _rhs) const {
    return !(_rhs < *this);
  }

  static const ::ndk::parcelable_stability_t _aidl_stability = ::ndk::STABILITY_VINTF;
  enum : int32_t { OK = 0 };
  enum : int32_t { BAD_VALUE = -22 };
  enum : int32_t { BAD_INDEX = -75 };
  enum : int32_t { CANNOT_DO = -2147483646 };
  enum : int32_t { DUPLICATE = -17 };
  enum : int32_t { NOT_FOUND = -2 };
  enum : int32_t { BAD_STATE = -38 };
  enum : int32_t { BLOCKING = -9930 };
  enum : int32_t { NO_MEMORY = -12 };
  enum : int32_t { REFUSED = -1 };
  enum : int32_t { TIMED_OUT = -110 };
  enum : int32_t { OMITTED = -74 };
  enum : int32_t { CORRUPTED = -2147483648 };
  enum : int32_t { NO_INIT = -19 };
  inline std::string toString() const {
    std::ostringstream _aidl_os;
    _aidl_os << "Status{";
    _aidl_os << "status: " << ::android::internal::ToString(status);
    _aidl_os << "}";
    return _aidl_os.str();
  }
};
}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
