/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\IPooledGraphicBufferAllocator.aidl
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
#include <aidl/android/hardware/media/c2/IPooledGraphicBufferAllocator.h>
#ifdef BINDER_STABILITY_SUPPORT
#include <android/binder_stability.h>
#endif  // BINDER_STABILITY_SUPPORT

namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace c2 {
class IPooledGraphicBufferAllocatorDelegator;

class IPooledGraphicBufferAllocator : public ::ndk::ICInterface {
public:
  typedef IPooledGraphicBufferAllocatorDelegator DefaultDelegator;
  static const char* descriptor;
  IPooledGraphicBufferAllocator();
  virtual ~IPooledGraphicBufferAllocator();

  class Allocation {
  public:
    typedef std::false_type fixed_size;
    static const char* descriptor;

    int32_t bufferId = 0;
    ::ndk::ScopedFileDescriptor fence;

    binder_status_t readFromParcel(const AParcel* parcel);
    binder_status_t writeToParcel(AParcel* parcel) const;

    inline bool operator==(const Allocation& _rhs) const {
      return std::tie(bufferId, fence) == std::tie(_rhs.bufferId, _rhs.fence);
    }
    inline bool operator<(const Allocation& _rhs) const {
      return std::tie(bufferId, fence) < std::tie(_rhs.bufferId, _rhs.fence);
    }
    inline bool operator!=(const Allocation& _rhs) const {
      return !(*this == _rhs);
    }
    inline bool operator>(const Allocation& _rhs) const {
      return _rhs < *this;
    }
    inline bool operator>=(const Allocation& _rhs) const {
      return !(*this < _rhs);
    }
    inline bool operator<=(const Allocation& _rhs) const {
      return !(_rhs < *this);
    }

    static const ::ndk::parcelable_stability_t _aidl_stability = ::ndk::STABILITY_VINTF;
    inline std::string toString() const {
      std::ostringstream _aidl_os;
      _aidl_os << "Allocation{";
      _aidl_os << "bufferId: " << ::android::internal::ToString(bufferId);
      _aidl_os << ", fence: " << ::android::internal::ToString(fence);
      _aidl_os << "}";
      return _aidl_os.str();
    }
  };
  class Description {
  public:
    typedef std::false_type fixed_size;
    static const char* descriptor;

    int32_t widthPixels = 0;
    int32_t heightPixels = 0;
    int32_t format = 0;
    int64_t usage = 0L;

    binder_status_t readFromParcel(const AParcel* parcel);
    binder_status_t writeToParcel(AParcel* parcel) const;

    inline bool operator==(const Description& _rhs) const {
      return std::tie(widthPixels, heightPixels, format, usage) == std::tie(_rhs.widthPixels, _rhs.heightPixels, _rhs.format, _rhs.usage);
    }
    inline bool operator<(const Description& _rhs) const {
      return std::tie(widthPixels, heightPixels, format, usage) < std::tie(_rhs.widthPixels, _rhs.heightPixels, _rhs.format, _rhs.usage);
    }
    inline bool operator!=(const Description& _rhs) const {
      return !(*this == _rhs);
    }
    inline bool operator>(const Description& _rhs) const {
      return _rhs < *this;
    }
    inline bool operator>=(const Description& _rhs) const {
      return !(*this < _rhs);
    }
    inline bool operator<=(const Description& _rhs) const {
      return !(_rhs < *this);
    }

    static const ::ndk::parcelable_stability_t _aidl_stability = ::ndk::STABILITY_VINTF;
    inline std::string toString() const {
      std::ostringstream _aidl_os;
      _aidl_os << "Description{";
      _aidl_os << "widthPixels: " << ::android::internal::ToString(widthPixels);
      _aidl_os << ", heightPixels: " << ::android::internal::ToString(heightPixels);
      _aidl_os << ", format: " << ::android::internal::ToString(format);
      _aidl_os << ", usage: " << ::android::internal::ToString(usage);
      _aidl_os << "}";
      return _aidl_os.str();
    }
  };
  static inline const int32_t version = 1;
  static constexpr uint32_t TRANSACTION_allocate = FIRST_CALL_TRANSACTION + 0;
  static constexpr uint32_t TRANSACTION_deallocate = FIRST_CALL_TRANSACTION + 1;

  static std::shared_ptr<IPooledGraphicBufferAllocator> fromBinder(const ::ndk::SpAIBinder& binder);
  static binder_status_t writeToParcel(AParcel* parcel, const std::shared_ptr<IPooledGraphicBufferAllocator>& instance);
  static binder_status_t readFromParcel(const AParcel* parcel, std::shared_ptr<IPooledGraphicBufferAllocator>* instance);
  static bool setDefaultImpl(const std::shared_ptr<IPooledGraphicBufferAllocator>& impl);
  static const std::shared_ptr<IPooledGraphicBufferAllocator>& getDefaultImpl();
  virtual ::ndk::ScopedAStatus allocate(const ::aidl::android::hardware::media::c2::IPooledGraphicBufferAllocator::Description& in_desc, ::aidl::android::hardware::media::c2::IPooledGraphicBufferAllocator::Allocation* _aidl_return) = 0;
  virtual ::ndk::ScopedAStatus deallocate(int32_t in_id, bool* _aidl_return) = 0;
  virtual ::ndk::ScopedAStatus getInterfaceVersion(int32_t* _aidl_return) = 0;
private:
  static std::shared_ptr<IPooledGraphicBufferAllocator> default_impl;
};
class IPooledGraphicBufferAllocatorDefault : public IPooledGraphicBufferAllocator {
public:
  ::ndk::ScopedAStatus allocate(const ::aidl::android::hardware::media::c2::IPooledGraphicBufferAllocator::Description& in_desc, ::aidl::android::hardware::media::c2::IPooledGraphicBufferAllocator::Allocation* _aidl_return) override;
  ::ndk::ScopedAStatus deallocate(int32_t in_id, bool* _aidl_return) override;
  ::ndk::ScopedAStatus getInterfaceVersion(int32_t* _aidl_return) override;
  ::ndk::SpAIBinder asBinder() override;
  bool isRemote() override;
};
}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
