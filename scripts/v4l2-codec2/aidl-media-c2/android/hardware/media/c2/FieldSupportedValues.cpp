/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\FieldSupportedValues.aidl
 */
#include "aidl/android/hardware/media/c2/FieldSupportedValues.h"

#include <android/binder_parcel_utils.h>

namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace c2 {
const char* FieldSupportedValues::descriptor = "android.hardware.media.c2.FieldSupportedValues";

binder_status_t FieldSupportedValues::readFromParcel(const AParcel* _parcel) {
  binder_status_t _aidl_ret_status;
  int32_t _aidl_tag;
  if ((_aidl_ret_status = ::ndk::AParcel_readData(_parcel, &_aidl_tag)) != STATUS_OK) return _aidl_ret_status;
  switch (static_cast<Tag>(_aidl_tag)) {
  case empty: {
    bool _aidl_value;
    if ((_aidl_ret_status = ::ndk::AParcel_readData(_parcel, &_aidl_value)) != STATUS_OK) return _aidl_ret_status;
    if constexpr (std::is_trivially_copyable_v<bool>) {
      set<empty>(_aidl_value);
    } else {
      // NOLINTNEXTLINE(performance-move-const-arg)
      set<empty>(std::move(_aidl_value));
    }
    return STATUS_OK; }
  case range: {
    ::aidl::android::hardware::media::c2::ValueRange _aidl_value;
    if ((_aidl_ret_status = ::ndk::AParcel_readData(_parcel, &_aidl_value)) != STATUS_OK) return _aidl_ret_status;
    if constexpr (std::is_trivially_copyable_v<::aidl::android::hardware::media::c2::ValueRange>) {
      set<range>(_aidl_value);
    } else {
      // NOLINTNEXTLINE(performance-move-const-arg)
      set<range>(std::move(_aidl_value));
    }
    return STATUS_OK; }
  case values: {
    std::vector<int64_t> _aidl_value;
    if ((_aidl_ret_status = ::ndk::AParcel_readData(_parcel, &_aidl_value)) != STATUS_OK) return _aidl_ret_status;
    if constexpr (std::is_trivially_copyable_v<std::vector<int64_t>>) {
      set<values>(_aidl_value);
    } else {
      // NOLINTNEXTLINE(performance-move-const-arg)
      set<values>(std::move(_aidl_value));
    }
    return STATUS_OK; }
  case flags: {
    std::vector<int64_t> _aidl_value;
    if ((_aidl_ret_status = ::ndk::AParcel_readData(_parcel, &_aidl_value)) != STATUS_OK) return _aidl_ret_status;
    if constexpr (std::is_trivially_copyable_v<std::vector<int64_t>>) {
      set<flags>(_aidl_value);
    } else {
      // NOLINTNEXTLINE(performance-move-const-arg)
      set<flags>(std::move(_aidl_value));
    }
    return STATUS_OK; }
  }
  return STATUS_BAD_VALUE;
}
binder_status_t FieldSupportedValues::writeToParcel(AParcel* _parcel) const {
  binder_status_t _aidl_ret_status = ::ndk::AParcel_writeData(_parcel, static_cast<int32_t>(getTag()));
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;
  switch (getTag()) {
  case empty: return ::ndk::AParcel_writeData(_parcel, get<empty>());
  case range: return ::ndk::AParcel_writeData(_parcel, get<range>());
  case values: return ::ndk::AParcel_writeData(_parcel, get<values>());
  case flags: return ::ndk::AParcel_writeData(_parcel, get<flags>());
  }
  __assert2(__FILE__, __LINE__, __PRETTY_FUNCTION__, "can't reach here");
}

}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
