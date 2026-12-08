/**
 * @file        gpu/pipeline_precompile.h
 *
 * @copyright   Copyright (c) 2026 Tom Clay <tomc@tctechstuff.com>
 *              All rights reserved.
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#pragma once

#include <string>

#include <rex/types.h>

namespace rex::gpu {

/**
 * Progress of creating the pipelines of the title's stored pipeline list (the .xpso shader
 * storage) when the title attaches. A snapshot, see IGraphicsSystem::GetPipelinePrecompileProgress.
 */
struct PipelinePrecompileProgress {
  enum class Phase : u8 {
    /** No title attached yet, no Xenos driver, or gpu.xenos.store_shaders is off. */
    kNotStarted,
    /** Reading the stored shaders and translating them, tens of milliseconds. */
    kTranslating,
    /** Creating the pipelines of the stored list. */
    kCreating,
    /** Every stored pipeline has been created or has failed. */
    kDone,
  };

  Phase phase = Phase::kNotStarted;
  /** Stored pipelines to create, known from kCreating on. Pipelines found in play don't count. */
  u32 pipelines_total = 0;
  /** Created or failed so far, from 0 to pipelines_total. */
  u32 pipelines_done = 0;
  /** Driver failures, included in pipelines_done. Draws using these pipelines are skipped. */
  u32 pipelines_failed = 0;
  /** Milliseconds since kTranslating started, stopping at kDone. */
  f64 elapsed_ms = 0.0;
  /** True while the title's main thread waits for kDone or IGraphicsSystem::ReleaseTitleHold. */
  bool title_held = false;

  bool IsDone() const { return phase == Phase::kDone; }
};

/**
 * The host GPU the Xenos driver renders with, for telling whether the driver's own compiled shader
 * cache is probably still warm. See IGraphicsSystem::GetHostGpuInfo.
 */
struct HostGpuInfo {
  /** d3d12 or vulkan, empty without a Xenos driver. */
  std::string api;
  /** The adapter or physical device name, UTF-8. */
  std::string adapter_name;
  u32 vendor_id = 0;
  u32 device_id = 0;
  /**
   * The graphics driver version as the vendor writes it: the user-mode driver version a.b.c.d on
   * D3D12, VkPhysicalDeviceProperties::driverVersion decoded per vendor on Vulkan. Empty when the
   * driver doesn't report one.
   */
  std::string driver_version;
};

/**
 * The format of the shader storage files in <cache_root>/shaders/shareable, for tools that write
 * them before the title attaches. See IGraphicsSystem::GetShaderStorageInfo.
 */
struct ShaderStorageInfo {
  /** Header version of this driver's pipeline storage (.xpso) files; 0 without a Xenos driver. */
  u32 pipeline_version = 0;
  /** Header version of the shader storage (.xsh) file; 0 without a Xenos driver. */
  u32 shader_version = 0;
  /**
   * Bytes per .xpso record after the 12-byte header: the 8-byte description hash and the
   * description. 0 without a Xenos driver.
   */
  u32 pipeline_record_size = 0;
  /**
   * The middle of the pipeline storage file name the attached title uses, such as rtv.d3d12 in
   * 445007EB.rtv.d3d12.xpso (rov.d3d12, fbo.vk and fsi.vk are the others). Known once the stored
   * list starts loading (phase kTranslating, shortly after the title attaches); empty before that
   * and for a launch without shader storage.
   */
  std::string pipeline_storage_kind;
};

}  // namespace rex::gpu
