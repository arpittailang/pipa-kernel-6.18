/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\IGraphicBufferAllocator.aidl
 */
#pragma once

#include "aidl/android/hardware/media/c2/IGraphicBufferAllocator.h"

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
class BnGraphicBufferAllocator : public ::ndk::BnCInterface<IGraphicBufferAllocator> {
public:
  BnGraphicBufferAllocator();
  virtual ~BnGraphicBufferAllocator();
  ::ndk::ScopedAStatus getInterfaceVersion(int32_t* _aidl_return) final;
protected:
  ::ndk::SpAIBinder createBinder() override;
private:
};
class IGraphicBufferAllocatorDelegator : public BnGraphicBufferAllocator {
public:
  explicit IGraphicBufferAllocatorDelegator(const std::shared_ptr<IGraphicBufferAllocator> &impl) : _impl(impl) {
     int32_t _impl_ver = 0;
     if (!impl->getInterfaceVersion(&_impl_ver).isOk()) {;
        __assert2(__FILE__, __LINE__, __PRETTY_FUNCTION__, "Delegator failed to get version of the implementation.");
     }
     if (_impl_ver != IGraphicBufferAllocator::version) {
        __assert2(__FILE__, __LINE__, __PRETTY_FUNCTION__, "Mismatched versions of delegator and implementation is not allowed.");
     }
  }

  ::ndk::ScopedAStatus allocate(const ::aidl::android::hardware::media::c2::IGraphicBufferAllocator::Description& in_desc, ::aidl::android::hardware::media::c2::IGraphicBufferAllocator::Allocation* _aidl_return) override {
    return _impl->allocate(in_desc, _aidl_return);
  }
  ::ndk::ScopedAStatus deallocate(int64_t in_id, bool* _aidl_return) override {
    return _impl->deallocate(in_id, _aidl_return);
  }
  ::ndk::ScopedAStatus getWaitableFd(::ndk::ScopedFileDescriptor* _aidl_return) override {
    return _impl->getWaitableFd(_aidl_return);
  }
protected:
private:
  std::shared_ptr<IGraphicBufferAllocator> _impl;
};

}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
