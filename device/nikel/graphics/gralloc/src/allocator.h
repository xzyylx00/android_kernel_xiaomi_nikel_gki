#pragma once

#include <aidl/android/hardware/graphics/allocator/AllocationResult.h>
#include <aidl/android/hardware/graphics/allocator/BnAllocator.h>
#include <aidl/android/hardware/graphics/allocator/BufferDescriptorInfo.h>

#include <string>
#include <vector>

namespace aidl::android::hardware::graphics::allocator::impl {

class Allocator final : public BnAllocator {
  public:
    ndk::ScopedAStatus allocate(const std::vector<uint8_t>& descriptor, int32_t count,
                                AllocationResult* outResult) override;
    ndk::ScopedAStatus allocate2(const BufferDescriptorInfo& descriptor, int32_t count,
                                 AllocationResult* outResult) override;
    ndk::ScopedAStatus isSupported(const BufferDescriptorInfo& descriptor, bool* outResult) override;
    ndk::ScopedAStatus getIMapperLibrarySuffix(std::string* outResult) override;
};

}  // namespace aidl::android::hardware::graphics::allocator::impl
