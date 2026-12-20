/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\IConfigurable.aidl
 */
#pragma once

#include "aidl/android/hardware/media/c2/IConfigurable.h"

#include <android/binder_ibinder.h>

namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace c2 {
class BpConfigurable : public ::ndk::BpCInterface<IConfigurable> {
public:
  explicit BpConfigurable(const ::ndk::SpAIBinder& binder);
  virtual ~BpConfigurable();

  ::ndk::ScopedAStatus config(const ::aidl::android::hardware::media::c2::Params& in_inParams, bool in_mayBlock, ::aidl::android::hardware::media::c2::IConfigurable::ConfigResult* _aidl_return) override;
  ::ndk::ScopedAStatus getId(int32_t* _aidl_return) override;
  ::ndk::ScopedAStatus getName(std::string* _aidl_return) override;
  ::ndk::ScopedAStatus query(const std::vector<int32_t>& in_indices, bool in_mayBlock, ::aidl::android::hardware::media::c2::IConfigurable::QueryResult* _aidl_return) override;
  ::ndk::ScopedAStatus querySupportedParams(int32_t in_start, int32_t in_count, std::vector<::aidl::android::hardware::media::c2::ParamDescriptor>* _aidl_return) override;
  ::ndk::ScopedAStatus querySupportedValues(const std::vector<::aidl::android::hardware::media::c2::FieldSupportedValuesQuery>& in_inFields, bool in_mayBlock, ::aidl::android::hardware::media::c2::IConfigurable::QuerySupportedValuesResult* _aidl_return) override;
  ::ndk::ScopedAStatus getInterfaceVersion(int32_t* _aidl_return) override;
  int32_t _aidl_cached_version = -1;
};
}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
