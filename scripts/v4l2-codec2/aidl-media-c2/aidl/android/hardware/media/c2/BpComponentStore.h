/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\IComponentStore.aidl
 */
#pragma once

#include "aidl/android/hardware/media/c2/IComponentStore.h"

#include <android/binder_ibinder.h>

namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace c2 {
class BpComponentStore : public ::ndk::BpCInterface<IComponentStore> {
public:
  explicit BpComponentStore(const ::ndk::SpAIBinder& binder);
  virtual ~BpComponentStore();

  ::ndk::ScopedAStatus copyBuffer(const ::aidl::android::hardware::media::c2::Buffer& in_src, const ::aidl::android::hardware::media::c2::Buffer& in_dst) override;
  ::ndk::ScopedAStatus createComponent(const std::string& in_name, const std::shared_ptr<::aidl::android::hardware::media::c2::IComponentListener>& in_listener, const std::shared_ptr<::aidl::android::hardware::media::bufferpool2::IClientManager>& in_pool, std::shared_ptr<::aidl::android::hardware::media::c2::IComponent>* _aidl_return) override;
  ::ndk::ScopedAStatus createInterface(const std::string& in_name, std::shared_ptr<::aidl::android::hardware::media::c2::IComponentInterface>* _aidl_return) override;
  ::ndk::ScopedAStatus getConfigurable(std::shared_ptr<::aidl::android::hardware::media::c2::IConfigurable>* _aidl_return) override;
  ::ndk::ScopedAStatus getPoolClientManager(std::shared_ptr<::aidl::android::hardware::media::bufferpool2::IClientManager>* _aidl_return) override;
  ::ndk::ScopedAStatus getStructDescriptors(const std::vector<int32_t>& in_indices, std::vector<::aidl::android::hardware::media::c2::StructDescriptor>* _aidl_return) override;
  ::ndk::ScopedAStatus listComponents(std::vector<::aidl::android::hardware::media::c2::IComponentStore::ComponentTraits>* _aidl_return) override;
  ::ndk::ScopedAStatus createInputSurface(std::shared_ptr<::aidl::android::hardware::media::c2::IInputSurface>* _aidl_return) override;
  ::ndk::ScopedAStatus getInterfaceVersion(int32_t* _aidl_return) override;
  int32_t _aidl_cached_version = -1;
};
}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
