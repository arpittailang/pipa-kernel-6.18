/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\IInputSurfaceConnection.aidl
 */
#pragma once

#include "aidl/android/hardware/media/c2/IInputSurfaceConnection.h"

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
class BnInputSurfaceConnection : public ::ndk::BnCInterface<IInputSurfaceConnection> {
public:
  BnInputSurfaceConnection();
  virtual ~BnInputSurfaceConnection();
protected:
  ::ndk::SpAIBinder createBinder() override;
private:
};
class IInputSurfaceConnectionDelegator : public BnInputSurfaceConnection {
public:
  explicit IInputSurfaceConnectionDelegator(const std::shared_ptr<IInputSurfaceConnection> &impl) : _impl(impl) {
  }

  ::ndk::ScopedAStatus disconnect() override {
    return _impl->disconnect();
  }
  ::ndk::ScopedAStatus signalEndOfStream() override {
    return _impl->signalEndOfStream();
  }
protected:
private:
  std::shared_ptr<IInputSurfaceConnection> _impl;
};

}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
