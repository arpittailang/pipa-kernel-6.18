/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\IConfigurable.aidl
 */
#pragma once

#include "aidl/android/hardware/media/c2/IConfigurable.h"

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
class BnConfigurable : public ::ndk::BnCInterface<IConfigurable> {
public:
  BnConfigurable();
  virtual ~BnConfigurable();
  ::ndk::ScopedAStatus getInterfaceVersion(int32_t* _aidl_return) final;
protected:
  ::ndk::SpAIBinder createBinder() override;
private:
};
class IConfigurableDelegator : public BnConfigurable {
public:
  explicit IConfigurableDelegator(const std::shared_ptr<IConfigurable> &impl) : _impl(impl) {
     int32_t _impl_ver = 0;
     if (!impl->getInterfaceVersion(&_impl_ver).isOk()) {;
        __assert2(__FILE__, __LINE__, __PRETTY_FUNCTION__, "Delegator failed to get version of the implementation.");
     }
     if (_impl_ver != IConfigurable::version) {
        __assert2(__FILE__, __LINE__, __PRETTY_FUNCTION__, "Mismatched versions of delegator and implementation is not allowed.");
     }
  }

  ::ndk::ScopedAStatus config(const ::aidl::android::hardware::media::c2::Params& in_inParams, bool in_mayBlock, ::aidl::android::hardware::media::c2::IConfigurable::ConfigResult* _aidl_return) override {
    return _impl->config(in_inParams, in_mayBlock, _aidl_return);
  }
  ::ndk::ScopedAStatus getId(int32_t* _aidl_return) override {
    return _impl->getId(_aidl_return);
  }
  ::ndk::ScopedAStatus getName(std::string* _aidl_return) override {
    return _impl->getName(_aidl_return);
  }
  ::ndk::ScopedAStatus query(const std::vector<int32_t>& in_indices, bool in_mayBlock, ::aidl::android::hardware::media::c2::IConfigurable::QueryResult* _aidl_return) override {
    return _impl->query(in_indices, in_mayBlock, _aidl_return);
  }
  ::ndk::ScopedAStatus querySupportedParams(int32_t in_start, int32_t in_count, std::vector<::aidl::android::hardware::media::c2::ParamDescriptor>* _aidl_return) override {
    return _impl->querySupportedParams(in_start, in_count, _aidl_return);
  }
  ::ndk::ScopedAStatus querySupportedValues(const std::vector<::aidl::android::hardware::media::c2::FieldSupportedValuesQuery>& in_inFields, bool in_mayBlock, ::aidl::android::hardware::media::c2::IConfigurable::QuerySupportedValuesResult* _aidl_return) override {
    return _impl->querySupportedValues(in_inFields, in_mayBlock, _aidl_return);
  }
protected:
private:
  std::shared_ptr<IConfigurable> _impl;
};

}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
