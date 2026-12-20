/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\IComponent.aidl
 */
#pragma once

#include "aidl/android/hardware/media/c2/IComponent.h"

#include <android/binder_ibinder.h>

namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace c2 {
class BpComponent : public ::ndk::BpCInterface<IComponent> {
public:
  explicit BpComponent(const ::ndk::SpAIBinder& binder);
  virtual ~BpComponent();

  ::ndk::ScopedAStatus configureVideoTunnel(int32_t in_avSyncHwId, ::aidl::android::hardware::common::NativeHandle* _aidl_return) override;
  ::ndk::ScopedAStatus createBlockPool(const ::aidl::android::hardware::media::c2::IComponent::BlockPoolAllocator& in_allocator, ::aidl::android::hardware::media::c2::IComponent::BlockPool* _aidl_return) override;
  ::ndk::ScopedAStatus destroyBlockPool(int64_t in_blockPoolId) override;
  ::ndk::ScopedAStatus drain(bool in_withEos) override;
  ::ndk::ScopedAStatus flush(::aidl::android::hardware::media::c2::WorkBundle* _aidl_return) override;
  ::ndk::ScopedAStatus getInterface(std::shared_ptr<::aidl::android::hardware::media::c2::IComponentInterface>* _aidl_return) override;
  ::ndk::ScopedAStatus queue(const ::aidl::android::hardware::media::c2::WorkBundle& in_workBundle) override;
  ::ndk::ScopedAStatus release() override;
  ::ndk::ScopedAStatus reset() override;
  ::ndk::ScopedAStatus start() override;
  ::ndk::ScopedAStatus stop() override;
  ::ndk::ScopedAStatus connectToInputSurface(const std::shared_ptr<::aidl::android::hardware::media::c2::IInputSurface>& in_inputSurface, std::shared_ptr<::aidl::android::hardware::media::c2::IInputSurfaceConnection>* _aidl_return) override;
  ::ndk::ScopedAStatus asInputSink(std::shared_ptr<::aidl::android::hardware::media::c2::IInputSink>* _aidl_return) override;
  ::ndk::ScopedAStatus getInterfaceVersion(int32_t* _aidl_return) override;
  int32_t _aidl_cached_version = -1;
};
}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
