/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\IComponentListener.aidl
 */
#pragma once

#include "aidl/android/hardware/media/c2/IComponentListener.h"

#include <android/binder_ibinder.h>
#include <cassert>

#ifndef __BIONIC__
#ifndef __assert2
#define __assert2(a,b,c,d) ((void)0)
#endif
#endif

namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace c2 {
class BnComponentListener : public ::ndk::BnCInterface<IComponentListener> {
public:
  BnComponentListener();
  virtual ~BnComponentListener();
  ::ndk::ScopedAStatus getInterfaceVersion(int32_t* _aidl_return) final;
protected:
  ::ndk::SpAIBinder createBinder() override;
private:
};
class IComponentListenerDelegator : public BnComponentListener {
public:
  explicit IComponentListenerDelegator(const std::shared_ptr<IComponentListener> &impl) : _impl(impl) {
     int32_t _impl_ver = 0;
     if (!impl->getInterfaceVersion(&_impl_ver).isOk()) {;
        __assert2(__FILE__, __LINE__, __PRETTY_FUNCTION__, "Delegator failed to get version of the implementation.");
     }
     if (_impl_ver != IComponentListener::version) {
        __assert2(__FILE__, __LINE__, __PRETTY_FUNCTION__, "Mismatched versions of delegator and implementation is not allowed.");
     }
  }

  ::ndk::ScopedAStatus onError(const ::aidl::android::hardware::media::c2::Status& in_status, int32_t in_errorCode) override {
    return _impl->onError(in_status, in_errorCode);
  }
  ::ndk::ScopedAStatus onFramesRendered(const std::vector<::aidl::android::hardware::media::c2::IComponentListener::RenderedFrame>& in_renderedFrames) override {
    return _impl->onFramesRendered(in_renderedFrames);
  }
  ::ndk::ScopedAStatus onInputBuffersReleased(const std::vector<::aidl::android::hardware::media::c2::IComponentListener::InputBuffer>& in_inputBuffers) override {
    return _impl->onInputBuffersReleased(in_inputBuffers);
  }
  ::ndk::ScopedAStatus onTripped(const std::vector<::aidl::android::hardware::media::c2::SettingResult>& in_settingResults) override {
    return _impl->onTripped(in_settingResults);
  }
  ::ndk::ScopedAStatus onWorkDone(const ::aidl::android::hardware::media::c2::WorkBundle& in_workBundle) override {
    return _impl->onWorkDone(in_workBundle);
  }
protected:
private:
  std::shared_ptr<IComponentListener> _impl;
};

}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
