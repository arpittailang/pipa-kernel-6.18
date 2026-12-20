#pragma once
namespace com::android::media::codec::flags {
struct provider_t {
    bool large_audio_frame() const { return false; }
    bool aidl_hal() const { return true; }
};
inline provider_t* provider_ = new provider_t();
}  // namespace com::android::media::codec::flags
