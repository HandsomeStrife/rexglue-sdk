/**
 ******************************************************************************
 * Xenia : Xbox 360 Emulator Research Project                                 *
 ******************************************************************************
 * Copyright 2022 Ben Vanik. All rights reserved.                             *
 * Released under the BSD license - see LICENSE in the root for more details. *
 ******************************************************************************
 *
 * @modified    Tom Clay, 2026 - Adapted for ReXGlue runtime
 */

#include <format>
#include <rex/driver_context.h>
#include <rex/settings_registry.h>

#include "gpu/xenos/vulkan/command_processor.h"
#include "gpu/xenos/vulkan/vulkan_xenos_graphics_driver.h"
#include "gpu/xenos/host/vulkan/vulkan_provider.h"
#include "gpu/xenos/vulkan/pipeline_cache.h"

namespace rex::gpu::vulkan {

VulkanXenosGraphicsDriver::VulkanXenosGraphicsDriver() {}

VulkanXenosGraphicsDriver::~VulkanXenosGraphicsDriver() {
  Shutdown();
}

Result<void> VulkanXenosGraphicsDriver::Initialize(IDriverContext& context) {
  if (vulkan_registry_ != nullptr) {
    return Ok();
  }
  if (auto base = XenosGraphicsDriverBase::Initialize(context); !base) {
    return base;
  }
  if (auto registered = context.GetSettingsRegistry().Register(vulkan_settings_); !registered) {
    XenosGraphicsDriverBase::Shutdown();
    return Err(ErrorCategory::kConfig,
               std::format("gpu.vulkan settings: {}", registered.error().message));
  }
  vulkan_registry_ = &context.GetSettingsRegistry();
  return Ok();
}

void VulkanXenosGraphicsDriver::Shutdown() {
  XenosGraphicsDriverBase::Shutdown();
  if (vulkan_registry_ != nullptr) {
    vulkan_registry_->Unregister(vulkan_settings_);
    vulkan_registry_ = nullptr;
  }
}

namespace {

/** driverVersion is vendor-defined; these are the encodings the vendors document. */
std::string FormatVulkanDriverVersion(u32 vendor_id, u32 version) {
  if (vendor_id == 0x10DE) {  // NVIDIA: 10.8.8.6 bits.
    return std::format("{}.{}.{}.{}", version >> 22, (version >> 14) & 0xFF, (version >> 6) & 0xFF,
                       version & 0x3F);
  }
#if REX_PLATFORM_WIN32
  if (vendor_id == 0x8086) {  // Intel on Windows: 18.14 bits.
    return std::format("{}.{}", version >> 14, version & 0x3FFF);
  }
#endif
  return std::format("{}.{}.{}", VK_API_VERSION_MAJOR(version), VK_API_VERSION_MINOR(version),
                     VK_API_VERSION_PATCH(version));
}

}  // namespace

HostGpuInfo VulkanXenosGraphicsDriver::GetHostGpuInfo() const {
  HostGpuInfo info;
  info.api = "vulkan";
  if (const auto* provider = static_cast<const VulkanProvider*>(provider_.get())) {
    if (const VulkanDevice* device = provider->GetVulkanDevice()) {
      const VulkanDevice::Properties& properties = device->GetProperties();
      info.adapter_name = properties.deviceName;
      info.vendor_id = properties.vendorID;
      info.device_id = properties.deviceID;
      info.driver_version = FormatVulkanDriverVersion(properties.vendorID, properties.driverVersion);
    }
  }
  return info;
}

ShaderStorageInfo VulkanXenosGraphicsDriver::GetShaderStorageInfo() const {
  ShaderStorageInfo info;
  info.pipeline_version = VulkanPipelineCache::GetPipelineStorageVersion();
  info.shader_version = VulkanPipelineCache::GetShaderStorageVersion();
  info.pipeline_record_size = VulkanPipelineCache::GetPipelineStorageRecordSize();
  if (command_processor_) {
    info.pipeline_storage_kind = std::string(command_processor_->GetPipelineStorageKind());
  }
  return info;
}

void VulkanXenosGraphicsDriver::CreateProvider(bool with_presentation) {
  provider_ = rex::gpu::vulkan::VulkanProvider::Create(
      true, with_presentation, vulkan_settings_.device.Get(), vulkan_settings_);
}

std::unique_ptr<CommandProcessor> VulkanXenosGraphicsDriver::CreateCommandProcessor() {
  return std::make_unique<VulkanCommandProcessor>(this, title_info_, *physical_memory_,
                                                  *write_watch_, *guest_interrupts_);
}

}  // namespace rex::gpu::vulkan
