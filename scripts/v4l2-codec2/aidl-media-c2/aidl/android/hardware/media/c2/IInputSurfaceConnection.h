/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\IInputSurfaceConnection.aidl
 */
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <android/binder_interface_utils.h>
#ifdef BINDER_STABILITY_SUPPORT
#include <android/binder_stability.h>
#endif  // BINDER_STABILITY_SUPPORT

namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace c2 {
class IInputSurfaceConnectionDelegator;

class IInputSurfaceConnection : public ::ndk::ICInterface {
public:
  typedef IInputSurfaceConnectionDelegator DefaultDelegator;
  static const char* descriptor;
  IInputSurfaceConnection();
  virtual ~IInputSurfaceConnection();

  static inline const int32_t version = 1;
  static constexpr uint32_t TRANSACTION_disconnect = FIRST_CALL_TRANSACTION + 0;
  static constexpr uint32_t TRANSACTION_signalEndOfStream = FIRST_CALL_TRANSACTION + 1;

  static std::shared_ptr<IInputSurfaceConnection> fromBinder(const ::ndk::SpAIBinder& binder);
  static binder_status_t writeToParcel(AParcel* parcel, const std::shared_ptr<IInputSurfaceConnection>& instance);
  static binder_status_t readFromParcel(const AParcel* parcel, std::shared_ptr<IInputSurfaceConnection>* instance);
  static bool setDefaultImpl(const std::shared_ptr<IInputSurfaceConnection>& impl);
  static const std::shared_ptr<IInputSurfaceConnection>& getDefaultImpl();
  virtual ::ndk::ScopedAStatus disconnect() = 0;
  virtual ::ndk::ScopedAStatus signalEndOfStream() = 0;
  virtual ::ndk::ScopedAStatus getInterfaceVersion(int32_t* _aidl_return) = 0;
private:
  static std::shared_ptr<IInputSurfaceConnection> default_impl;
};
class IInputSurfaceConnectionDefault : public IInputSurfaceConnection {
public:
  ::ndk::ScopedAStatus disconnect() override;
  ::ndk::ScopedAStatus signalEndOfStream() override;
  ::ndk::ScopedAStatus getInterfaceVersion(int32_t* _aidl_return) override;
  ::ndk::SpAIBinder asBinder() override;
  bool isRemote() override;
};
}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
