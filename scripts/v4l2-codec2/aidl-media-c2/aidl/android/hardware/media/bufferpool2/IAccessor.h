/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl\android\hardware\media\bufferpool2\IAccessor.aidl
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
#include <aidl/android/hardware/common/fmq/MQDescriptor.h>
#include <aidl/android/hardware/common/fmq/SynchronizedReadWrite.h>
#include <aidl/android/hardware/common/fmq/UnsynchronizedWrite.h>
#include <aidl/android/hardware/media/bufferpool2/BufferInvalidationMessage.h>
#include <aidl/android/hardware/media/bufferpool2/BufferStatusMessage.h>
#include <aidl/android/hardware/media/bufferpool2/IAccessor.h>
#include <aidl/android/hardware/media/bufferpool2/IConnection.h>
#include <aidl/android/hardware/media/bufferpool2/IObserver.h>
#ifdef BINDER_STABILITY_SUPPORT
#include <android/binder_stability.h>
#endif  // BINDER_STABILITY_SUPPORT

namespace aidl::android::hardware::common::fmq {
template <typename T, typename Flavor>
class MQDescriptor;
}  // namespace aidl::android::hardware::common::fmq
namespace aidl::android::hardware::media::bufferpool2 {
class BufferInvalidationMessage;
class BufferStatusMessage;
class IConnection;
class IObserver;
}  // namespace aidl::android::hardware::media::bufferpool2
namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace bufferpool2 {
class IAccessorDelegator;

class IAccessor : public ::ndk::ICInterface {
public:
  typedef IAccessorDelegator DefaultDelegator;
  static const char* descriptor;
  IAccessor();
  virtual ~IAccessor();

  class ConnectionInfo {
  public:
    typedef std::false_type fixed_size;
    static const char* descriptor;

    std::shared_ptr<::aidl::android::hardware::media::bufferpool2::IConnection> connection;
    int64_t connectionId = 0L;
    int32_t msgId = 0;
    ::aidl::android::hardware::common::fmq::MQDescriptor<::aidl::android::hardware::media::bufferpool2::BufferStatusMessage, ::aidl::android::hardware::common::fmq::SynchronizedReadWrite> toFmqDesc;
    ::aidl::android::hardware::common::fmq::MQDescriptor<::aidl::android::hardware::media::bufferpool2::BufferInvalidationMessage, ::aidl::android::hardware::common::fmq::UnsynchronizedWrite> fromFmqDesc;

    binder_status_t readFromParcel(const AParcel* parcel);
    binder_status_t writeToParcel(AParcel* parcel) const;

    inline bool operator==(const ConnectionInfo& _rhs) const {
      return std::tie(connection, connectionId, msgId, toFmqDesc, fromFmqDesc) == std::tie(_rhs.connection, _rhs.connectionId, _rhs.msgId, _rhs.toFmqDesc, _rhs.fromFmqDesc);
    }
    inline bool operator<(const ConnectionInfo& _rhs) const {
      return std::tie(connection, connectionId, msgId, toFmqDesc, fromFmqDesc) < std::tie(_rhs.connection, _rhs.connectionId, _rhs.msgId, _rhs.toFmqDesc, _rhs.fromFmqDesc);
    }
    inline bool operator!=(const ConnectionInfo& _rhs) const {
      return !(*this == _rhs);
    }
    inline bool operator>(const ConnectionInfo& _rhs) const {
      return _rhs < *this;
    }
    inline bool operator>=(const ConnectionInfo& _rhs) const {
      return !(*this < _rhs);
    }
    inline bool operator<=(const ConnectionInfo& _rhs) const {
      return !(_rhs < *this);
    }

    static const ::ndk::parcelable_stability_t _aidl_stability = ::ndk::STABILITY_VINTF;
    inline std::string toString() const {
      std::ostringstream _aidl_os;
      _aidl_os << "ConnectionInfo{";
      _aidl_os << "connection: " << ::android::internal::ToString(connection);
      _aidl_os << ", connectionId: " << ::android::internal::ToString(connectionId);
      _aidl_os << ", msgId: " << ::android::internal::ToString(msgId);
      _aidl_os << ", toFmqDesc: " << ::android::internal::ToString(toFmqDesc);
      _aidl_os << ", fromFmqDesc: " << ::android::internal::ToString(fromFmqDesc);
      _aidl_os << "}";
      return _aidl_os.str();
    }
  };
  static inline const int32_t version = 1;
  static constexpr uint32_t TRANSACTION_connect = FIRST_CALL_TRANSACTION + 0;

  static std::shared_ptr<IAccessor> fromBinder(const ::ndk::SpAIBinder& binder);
  static binder_status_t writeToParcel(AParcel* parcel, const std::shared_ptr<IAccessor>& instance);
  static binder_status_t readFromParcel(const AParcel* parcel, std::shared_ptr<IAccessor>* instance);
  static bool setDefaultImpl(const std::shared_ptr<IAccessor>& impl);
  static const std::shared_ptr<IAccessor>& getDefaultImpl();
  virtual ::ndk::ScopedAStatus connect(const std::shared_ptr<::aidl::android::hardware::media::bufferpool2::IObserver>& in_observer, ::aidl::android::hardware::media::bufferpool2::IAccessor::ConnectionInfo* _aidl_return) = 0;
  virtual ::ndk::ScopedAStatus getInterfaceVersion(int32_t* _aidl_return) = 0;
private:
  static std::shared_ptr<IAccessor> default_impl;
};
class IAccessorDefault : public IAccessor {
public:
  ::ndk::ScopedAStatus connect(const std::shared_ptr<::aidl::android::hardware::media::bufferpool2::IObserver>& in_observer, ::aidl::android::hardware::media::bufferpool2::IAccessor::ConnectionInfo* _aidl_return) override;
  ::ndk::ScopedAStatus getInterfaceVersion(int32_t* _aidl_return) override;
  ::ndk::SpAIBinder asBinder() override;
  bool isRemote() override;
};
}  // namespace bufferpool2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
