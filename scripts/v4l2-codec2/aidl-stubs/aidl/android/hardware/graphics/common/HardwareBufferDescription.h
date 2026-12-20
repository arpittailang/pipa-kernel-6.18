#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <aidl/android/hardware/graphics/common/BufferUsage.h>
#include <aidl/android/hardware/graphics/common/PixelFormat.h>

namespace aidl::android::hardware::graphics::common {

struct HardwareBufferDescription final {
  int32_t width = 0;
  int32_t height = 0;
  int32_t layers = 0;
  PixelFormat format = {};
  BufferUsage usage = {};
  int32_t stride = 0;
};

}  // namespace aidl::android::hardware::graphics::common
