/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl\android\hardware\media\c2\IComponentInterface.aidl
 */
#include "aidl/android/hardware/media/c2/IComponentInterface.h"

#include <android/binder_parcel_utils.h>
#include <aidl/android/hardware/media/c2/BnComponentInterface.h>
#include <aidl/android/hardware/media/c2/BnConfigurable.h>
#include <aidl/android/hardware/media/c2/BpComponentInterface.h>
#include <aidl/android/hardware/media/c2/BpConfigurable.h>
#include <aidl/android/hardware/media/c2/IConfigurable.h>

namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace c2 {
static binder_status_t _aidl_android_hardware_media_c2_IComponentInterface_onTransact(AIBinder* _aidl_binder, transaction_code_t _aidl_code, const AParcel* _aidl_in, AParcel* _aidl_out) {
  (void)_aidl_in;
  (void)_aidl_out;
  binder_status_t _aidl_ret_status = STATUS_UNKNOWN_TRANSACTION;
  std::shared_ptr<BnComponentInterface> _aidl_impl = std::static_pointer_cast<BnComponentInterface>(::ndk::ICInterface::asInterface(_aidl_binder));
  switch (_aidl_code) {
    case (FIRST_CALL_TRANSACTION + 0 /*getConfigurable*/): {
      std::shared_ptr<::aidl::android::hardware::media::c2::IConfigurable> _aidl_return;

      ::ndk::ScopedAStatus _aidl_status = _aidl_impl->getConfigurable(&_aidl_return);
      _aidl_ret_status = AParcel_writeStatusHeader(_aidl_out, _aidl_status.get());
      if (_aidl_ret_status != STATUS_OK) break;

      if (!AStatus_isOk(_aidl_status.get())) break;

      _aidl_ret_status = ::ndk::AParcel_writeData(_aidl_out, _aidl_return);
      if (_aidl_ret_status != STATUS_OK) break;

      break;
    }
    case (FIRST_CALL_TRANSACTION + 16777214 /*getInterfaceVersion*/): {
      int32_t _aidl_return;

      ::ndk::ScopedAStatus _aidl_status = _aidl_impl->getInterfaceVersion(&_aidl_return);
      _aidl_ret_status = AParcel_writeStatusHeader(_aidl_out, _aidl_status.get());
      if (_aidl_ret_status != STATUS_OK) break;

      if (!AStatus_isOk(_aidl_status.get())) break;

      _aidl_ret_status = ::ndk::AParcel_writeData(_aidl_out, _aidl_return);
      if (_aidl_ret_status != STATUS_OK) break;

      break;
    }
  }
  return _aidl_ret_status;
}

static AIBinder_Class* _g_aidl_android_hardware_media_c2_IComponentInterface_clazz = ::ndk::ICInterface::defineClass(IComponentInterface::descriptor, _aidl_android_hardware_media_c2_IComponentInterface_onTransact);

BpComponentInterface::BpComponentInterface(const ::ndk::SpAIBinder& binder) : BpCInterface(binder) {}
BpComponentInterface::~BpComponentInterface() {}

::ndk::ScopedAStatus BpComponentInterface::getConfigurable(std::shared_ptr<::aidl::android::hardware::media::c2::IConfigurable>* _aidl_return) {
  binder_status_t _aidl_ret_status = STATUS_OK;
  ::ndk::ScopedAStatus _aidl_status;
  ::ndk::ScopedAParcel _aidl_in;
  ::ndk::ScopedAParcel _aidl_out;

  _aidl_ret_status = AIBinder_prepareTransaction(asBinder().get(), _aidl_in.getR());
  if (_aidl_ret_status != STATUS_OK) goto _aidl_error;

  _aidl_ret_status = AIBinder_transact(
    asBinder().get(),
    (FIRST_CALL_TRANSACTION + 0 /*getConfigurable*/),
    _aidl_in.getR(),
    _aidl_out.getR(),
    0
    #ifdef BINDER_STABILITY_SUPPORT
    | FLAG_PRIVATE_LOCAL
    #endif  // BINDER_STABILITY_SUPPORT
    );
  if (_aidl_ret_status == STATUS_UNKNOWN_TRANSACTION && IComponentInterface::getDefaultImpl()) {
    _aidl_status = IComponentInterface::getDefaultImpl()->getConfigurable(_aidl_return);
    goto _aidl_status_return;
  }
  if (_aidl_ret_status != STATUS_OK) goto _aidl_error;

  _aidl_ret_status = AParcel_readStatusHeader(_aidl_out.get(), _aidl_status.getR());
  if (_aidl_ret_status != STATUS_OK) goto _aidl_error;

  if (!AStatus_isOk(_aidl_status.get())) goto _aidl_status_return;
  _aidl_ret_status = ::ndk::AParcel_readData(_aidl_out.get(), _aidl_return);
  if (_aidl_ret_status != STATUS_OK) goto _aidl_error;

  _aidl_error:
  _aidl_status.set(AStatus_fromStatus(_aidl_ret_status));
  _aidl_status_return:
  return _aidl_status;
}
::ndk::ScopedAStatus BpComponentInterface::getInterfaceVersion(int32_t* _aidl_return) {
  binder_status_t _aidl_ret_status = STATUS_OK;
  ::ndk::ScopedAStatus _aidl_status;
  if (_aidl_cached_version != -1) {
    *_aidl_return = _aidl_cached_version;
    _aidl_status.set(AStatus_fromStatus(_aidl_ret_status));
    return _aidl_status;
  }
  ::ndk::ScopedAParcel _aidl_in;
  ::ndk::ScopedAParcel _aidl_out;

  _aidl_ret_status = AIBinder_prepareTransaction(asBinder().get(), _aidl_in.getR());
  if (_aidl_ret_status != STATUS_OK) goto _aidl_error;

  _aidl_ret_status = AIBinder_transact(
    asBinder().get(),
    (FIRST_CALL_TRANSACTION + 16777214 /*getInterfaceVersion*/),
    _aidl_in.getR(),
    _aidl_out.getR(),
    0
    #ifdef BINDER_STABILITY_SUPPORT
    | FLAG_PRIVATE_LOCAL
    #endif  // BINDER_STABILITY_SUPPORT
    );
  if (_aidl_ret_status == STATUS_UNKNOWN_TRANSACTION && IComponentInterface::getDefaultImpl()) {
    _aidl_status = IComponentInterface::getDefaultImpl()->getInterfaceVersion(_aidl_return);
    goto _aidl_status_return;
  }
  if (_aidl_ret_status != STATUS_OK) goto _aidl_error;

  _aidl_ret_status = AParcel_readStatusHeader(_aidl_out.get(), _aidl_status.getR());
  if (_aidl_ret_status != STATUS_OK) goto _aidl_error;

  if (!AStatus_isOk(_aidl_status.get())) goto _aidl_status_return;
  _aidl_ret_status = ::ndk::AParcel_readData(_aidl_out.get(), _aidl_return);
  if (_aidl_ret_status != STATUS_OK) goto _aidl_error;

  _aidl_cached_version = *_aidl_return;
  _aidl_error:
  _aidl_status.set(AStatus_fromStatus(_aidl_ret_status));
  _aidl_status_return:
  return _aidl_status;
}
// Source for BnComponentInterface
BnComponentInterface::BnComponentInterface() {}
BnComponentInterface::~BnComponentInterface() {}
::ndk::SpAIBinder BnComponentInterface::createBinder() {
  AIBinder* binder = AIBinder_new(_g_aidl_android_hardware_media_c2_IComponentInterface_clazz, static_cast<void*>(this));
  #ifdef BINDER_STABILITY_SUPPORT
  AIBinder_markVintfStability(binder);
  #endif  // BINDER_STABILITY_SUPPORT
  return ::ndk::SpAIBinder(binder);
}
::ndk::ScopedAStatus BnComponentInterface::getInterfaceVersion(int32_t* _aidl_return) {
  *_aidl_return = IComponentInterface::version;
  return ::ndk::ScopedAStatus(AStatus_newOk());
}
// Source for IComponentInterface
const char* IComponentInterface::descriptor = "android.hardware.media.c2.IComponentInterface";
IComponentInterface::IComponentInterface() {}
IComponentInterface::~IComponentInterface() {}


std::shared_ptr<IComponentInterface> IComponentInterface::fromBinder(const ::ndk::SpAIBinder& binder) {
  if (!AIBinder_associateClass(binder.get(), _g_aidl_android_hardware_media_c2_IComponentInterface_clazz)) {
    #if __ANDROID_API__ >= 31
    const AIBinder_Class* originalClass = AIBinder_getClass(binder.get());
    if (originalClass == nullptr) return nullptr;
    if (0 == strcmp(AIBinder_Class_getDescriptor(originalClass), descriptor)) {
      return ::ndk::SharedRefBase::make<BpComponentInterface>(binder);
    }
    #endif
    return nullptr;
  }
  std::shared_ptr<::ndk::ICInterface> interface = ::ndk::ICInterface::asInterface(binder.get());
  if (interface) {
    return std::static_pointer_cast<IComponentInterface>(interface);
  }
  return ::ndk::SharedRefBase::make<BpComponentInterface>(binder);
}

binder_status_t IComponentInterface::writeToParcel(AParcel* parcel, const std::shared_ptr<IComponentInterface>& instance) {
  return AParcel_writeStrongBinder(parcel, instance ? instance->asBinder().get() : nullptr);
}
binder_status_t IComponentInterface::readFromParcel(const AParcel* parcel, std::shared_ptr<IComponentInterface>* instance) {
  ::ndk::SpAIBinder binder;
  binder_status_t status = AParcel_readStrongBinder(parcel, binder.getR());
  if (status != STATUS_OK) return status;
  *instance = IComponentInterface::fromBinder(binder);
  return STATUS_OK;
}
bool IComponentInterface::setDefaultImpl(const std::shared_ptr<IComponentInterface>& impl) {
  // Only one user of this interface can use this function
  // at a time. This is a heuristic to detect if two different
  // users in the same process use this function.
  assert(!IComponentInterface::default_impl);
  if (impl) {
    IComponentInterface::default_impl = impl;
    return true;
  }
  return false;
}
const std::shared_ptr<IComponentInterface>& IComponentInterface::getDefaultImpl() {
  return IComponentInterface::default_impl;
}
std::shared_ptr<IComponentInterface> IComponentInterface::default_impl = nullptr;
::ndk::ScopedAStatus IComponentInterfaceDefault::getConfigurable(std::shared_ptr<::aidl::android::hardware::media::c2::IConfigurable>* /*_aidl_return*/) {
  ::ndk::ScopedAStatus _aidl_status;
  _aidl_status.set(AStatus_fromStatus(STATUS_UNKNOWN_TRANSACTION));
  return _aidl_status;
}
::ndk::ScopedAStatus IComponentInterfaceDefault::getInterfaceVersion(int32_t* _aidl_return) {
  *_aidl_return = 0;
  return ::ndk::ScopedAStatus(AStatus_newOk());
}
::ndk::SpAIBinder IComponentInterfaceDefault::asBinder() {
  return ::ndk::SpAIBinder();
}
bool IComponentInterfaceDefault::isRemote() {
  return false;
}
}  // namespace c2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
