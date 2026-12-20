/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: C:\Users\Arpit\AppData\Local\Temp\kilo\build-tools-win\android-15\aidl.exe --lang=ndk --structured --stability=vintf --version=1 -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\c2\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\graphics\common\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\common\fmq\aidl -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\core\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\fwb\graphics\java -IC:\Users\Arpit\AppData\Local\Temp\kilo\native\aidl\gui -ID:\KiloCode\Pipa\out\aidl-stub-fw -o D:\KiloCode\Pipa\out\aidl-gen-test -h D:\KiloCode\Pipa\out\aidl-gen-test C:\Users\Arpit\AppData\Local\Temp\kilo\aosp\interfaces\media\bufferpool\aidl\android\hardware\media\bufferpool2\IObserver.aidl
 */
#include "aidl/android/hardware/media/bufferpool2/IObserver.h"

#include <android/binder_parcel_utils.h>
#include <aidl/android/hardware/media/bufferpool2/BnObserver.h>
#include <aidl/android/hardware/media/bufferpool2/BpObserver.h>

namespace aidl {
namespace android {
namespace hardware {
namespace media {
namespace bufferpool2 {
static binder_status_t _aidl_android_hardware_media_bufferpool2_IObserver_onTransact(AIBinder* _aidl_binder, transaction_code_t _aidl_code, const AParcel* _aidl_in, AParcel* _aidl_out) {
  (void)_aidl_in;
  (void)_aidl_out;
  binder_status_t _aidl_ret_status = STATUS_UNKNOWN_TRANSACTION;
  std::shared_ptr<BnObserver> _aidl_impl = std::static_pointer_cast<BnObserver>(::ndk::ICInterface::asInterface(_aidl_binder));
  switch (_aidl_code) {
    case (FIRST_CALL_TRANSACTION + 0 /*onMessage*/): {
      int64_t in_connectionId;
      int32_t in_msgId;

      _aidl_ret_status = ::ndk::AParcel_readData(_aidl_in, &in_connectionId);
      if (_aidl_ret_status != STATUS_OK) break;

      _aidl_ret_status = ::ndk::AParcel_readData(_aidl_in, &in_msgId);
      if (_aidl_ret_status != STATUS_OK) break;

      ::ndk::ScopedAStatus _aidl_status = _aidl_impl->onMessage(in_connectionId, in_msgId);
      _aidl_ret_status = STATUS_OK;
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

static AIBinder_Class* _g_aidl_android_hardware_media_bufferpool2_IObserver_clazz = ::ndk::ICInterface::defineClass(IObserver::descriptor, _aidl_android_hardware_media_bufferpool2_IObserver_onTransact);

BpObserver::BpObserver(const ::ndk::SpAIBinder& binder) : BpCInterface(binder) {}
BpObserver::~BpObserver() {}

::ndk::ScopedAStatus BpObserver::onMessage(int64_t in_connectionId, int32_t in_msgId) {
  binder_status_t _aidl_ret_status = STATUS_OK;
  ::ndk::ScopedAStatus _aidl_status;
  ::ndk::ScopedAParcel _aidl_in;
  ::ndk::ScopedAParcel _aidl_out;

  _aidl_ret_status = AIBinder_prepareTransaction(asBinder().get(), _aidl_in.getR());
  if (_aidl_ret_status != STATUS_OK) goto _aidl_error;

  _aidl_ret_status = ::ndk::AParcel_writeData(_aidl_in.get(), in_connectionId);
  if (_aidl_ret_status != STATUS_OK) goto _aidl_error;

  _aidl_ret_status = ::ndk::AParcel_writeData(_aidl_in.get(), in_msgId);
  if (_aidl_ret_status != STATUS_OK) goto _aidl_error;

  _aidl_ret_status = AIBinder_transact(
    asBinder().get(),
    (FIRST_CALL_TRANSACTION + 0 /*onMessage*/),
    _aidl_in.getR(),
    _aidl_out.getR(),
    FLAG_ONEWAY
    #ifdef BINDER_STABILITY_SUPPORT
    | FLAG_PRIVATE_LOCAL
    #endif  // BINDER_STABILITY_SUPPORT
    );
  if (_aidl_ret_status == STATUS_UNKNOWN_TRANSACTION && IObserver::getDefaultImpl()) {
    _aidl_status = IObserver::getDefaultImpl()->onMessage(in_connectionId, in_msgId);
    goto _aidl_status_return;
  }
  if (_aidl_ret_status != STATUS_OK) goto _aidl_error;

  _aidl_error:
  _aidl_status.set(AStatus_fromStatus(_aidl_ret_status));
  _aidl_status_return:
  return _aidl_status;
}
::ndk::ScopedAStatus BpObserver::getInterfaceVersion(int32_t* _aidl_return) {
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
  if (_aidl_ret_status == STATUS_UNKNOWN_TRANSACTION && IObserver::getDefaultImpl()) {
    _aidl_status = IObserver::getDefaultImpl()->getInterfaceVersion(_aidl_return);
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
// Source for BnObserver
BnObserver::BnObserver() {}
BnObserver::~BnObserver() {}
::ndk::SpAIBinder BnObserver::createBinder() {
  AIBinder* binder = AIBinder_new(_g_aidl_android_hardware_media_bufferpool2_IObserver_clazz, static_cast<void*>(this));
  #ifdef BINDER_STABILITY_SUPPORT
  AIBinder_markVintfStability(binder);
  #endif  // BINDER_STABILITY_SUPPORT
  return ::ndk::SpAIBinder(binder);
}
::ndk::ScopedAStatus BnObserver::getInterfaceVersion(int32_t* _aidl_return) {
  *_aidl_return = IObserver::version;
  return ::ndk::ScopedAStatus(AStatus_newOk());
}
// Source for IObserver
const char* IObserver::descriptor = "android.hardware.media.bufferpool2.IObserver";
IObserver::IObserver() {}
IObserver::~IObserver() {}


std::shared_ptr<IObserver> IObserver::fromBinder(const ::ndk::SpAIBinder& binder) {
  if (!AIBinder_associateClass(binder.get(), _g_aidl_android_hardware_media_bufferpool2_IObserver_clazz)) {
    #if __ANDROID_API__ >= 31
    const AIBinder_Class* originalClass = AIBinder_getClass(binder.get());
    if (originalClass == nullptr) return nullptr;
    if (0 == strcmp(AIBinder_Class_getDescriptor(originalClass), descriptor)) {
      return ::ndk::SharedRefBase::make<BpObserver>(binder);
    }
    #endif
    return nullptr;
  }
  std::shared_ptr<::ndk::ICInterface> interface = ::ndk::ICInterface::asInterface(binder.get());
  if (interface) {
    return std::static_pointer_cast<IObserver>(interface);
  }
  return ::ndk::SharedRefBase::make<BpObserver>(binder);
}

binder_status_t IObserver::writeToParcel(AParcel* parcel, const std::shared_ptr<IObserver>& instance) {
  return AParcel_writeStrongBinder(parcel, instance ? instance->asBinder().get() : nullptr);
}
binder_status_t IObserver::readFromParcel(const AParcel* parcel, std::shared_ptr<IObserver>* instance) {
  ::ndk::SpAIBinder binder;
  binder_status_t status = AParcel_readStrongBinder(parcel, binder.getR());
  if (status != STATUS_OK) return status;
  *instance = IObserver::fromBinder(binder);
  return STATUS_OK;
}
bool IObserver::setDefaultImpl(const std::shared_ptr<IObserver>& impl) {
  // Only one user of this interface can use this function
  // at a time. This is a heuristic to detect if two different
  // users in the same process use this function.
  assert(!IObserver::default_impl);
  if (impl) {
    IObserver::default_impl = impl;
    return true;
  }
  return false;
}
const std::shared_ptr<IObserver>& IObserver::getDefaultImpl() {
  return IObserver::default_impl;
}
std::shared_ptr<IObserver> IObserver::default_impl = nullptr;
::ndk::ScopedAStatus IObserverDefault::onMessage(int64_t /*in_connectionId*/, int32_t /*in_msgId*/) {
  ::ndk::ScopedAStatus _aidl_status;
  _aidl_status.set(AStatus_fromStatus(STATUS_UNKNOWN_TRANSACTION));
  return _aidl_status;
}
::ndk::ScopedAStatus IObserverDefault::getInterfaceVersion(int32_t* _aidl_return) {
  *_aidl_return = 0;
  return ::ndk::ScopedAStatus(AStatus_newOk());
}
::ndk::SpAIBinder IObserverDefault::asBinder() {
  return ::ndk::SpAIBinder();
}
bool IObserverDefault::isRemote() {
  return false;
}
}  // namespace bufferpool2
}  // namespace media
}  // namespace hardware
}  // namespace android
}  // namespace aidl
