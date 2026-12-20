/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl\android\hardware\media\bufferpool2\IClientManager.aidl
 */
#pragma once

#include "aidl/android/hardware/media/bufferpool2/IClientManager.h"

#include <android/binder_ibinder.h>

namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace bufferpool2 {
class BpClientManager : public ::ndk::BpCInterface<IClientManager> {
public:
  explicit BpClientManager(const ::ndk::SpAIBinder& binder);
  virtual ~BpClientManager();

  ::ndk::ScopedAStatus registerSender(const std::shared_ptr<::aidl::android::hardware::media::bufferpool2::IAccessor>& in_bufferPool, ::aidl::android::hardware::media::bufferpool2::IClientManager::Registration* _aidl_return) override;
  ::ndk::ScopedAStatus registerPassiveSender(const std::shared_ptr<::aidl::android::hardware::media::bufferpool2::IAccessor>& in_bufferPool, ::aidl::android::hardware::media::bufferpool2::IClientManager::Registration* _aidl_return) override;
  ::ndk::ScopedAStatus getInterfaceVersion(int32_t* _aidl_return) override;
  int32_t _aidl_cached_version = -1;
};
}  // namespace bufferpool2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
