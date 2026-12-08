/**
 * @file        gpu/graphics_system.h
 *
 * @copyright   Copyright (c) 2026 Tom Clay <tomc@tctechstuff.com>
 *              All rights reserved.
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#pragma once

#include <string>

#include <rex/gpu/pipeline_precompile.h>
#include <rex/module.h>
#include <rex/platform.h>
#include <rex/setting.h>
#include <rex/settings_registry.h>
#include <rex/types.h>
#include <rex/utility.h>

namespace rex::gpu {

struct FrameStats {
  f64 frame_time_ms = 0.0; /**< Average time between title frames over the last second. */
  f64 fps = 0.0;
  u64 frame_count = 0; /**< Title frames since launch. */
};

class REX_GPU_API GraphicsSettings final : public SettingOwner {
 public:
  GraphicsSettings();

  REX_SETTING(
      std::string, driver, "any",
      "Graphics driver within the title's family. Values are d3d12, vulkan, null, none for no "
      "driver in an app that does not require one, or any for d3d12 on Windows and vulkan "
      "elsewhere",
      kInitOnly);
  REX_SETTING(bool, vsync, true, "Wait for vertical blank when presenting");
  REX_SETTING(f64, frame_limit, 0.0, "Most presents per second, 0 for no limit",
              Range{0.0, 1000.0});
  REX_SETTING(f64, vblank_rate, 0.0,
              "Guest vblank rate in Hz, 0 for the refresh rate of the title's video mode. Ignored "
              "when vsync is off",
              Range{0.0, 1000.0});
  REX_SETTING(i32, resolution_scale_x, 1, "Draw resolution scale X", Range{1, 8}, kRequiresRestart);
  REX_SETTING(i32, resolution_scale_y, 1, "Draw resolution scale Y", Range{1, 8}, kRequiresRestart);
  REX_SETTING(i32, anisotropic_override, 3,
              "Anisotropic filtering, -1 for the title's choice, 0 for off, 1 to 5 for 1x to 16x",
              Range{-1, 5});
};

/**
 * Runs the present thread when a driver exists and routes the guest kernel's
 * Vd calls and GPU register accesses to a Xenos driver. With no driver a project that presents
 * itself calls ReportFrame and UISystem::DrawOverlays from its own present.
 */
REX_DECLARE_INTERFACE(IGraphicsSystem, 5)
  virtual GraphicsSettings& GetSettings() = 0;

  virtual bool HasDriver() const = 0;

  /** Returns the name of the selected driver, with any resolved to d3d12 or vulkan, or none. */
  virtual std::string GetDriverName() const = 0;

  /**
   * Counts one title frame, for a project that presents with its own renderer. Any thread.
   */
  virtual void ReportFrame() = 0;

  /** Returns the frame counters. Any thread. The result is a snapshot. */
  virtual FrameStats GetFrameStats() const = 0;

  /**
   * Returns the progress of creating the title's stored pipelines. Any thread, cheap, meant to be
   * polled once a frame by an "optimising shaders" screen. Not started without a Xenos driver.
   */
  virtual PipelinePrecompileProgress GetPipelinePrecompileProgress() const = 0;

  /**
   * Calls a function on every phase change of the stored pipeline creation, and at most every
   * 50 ms while creating. It runs on a GPU worker thread, so it must copy the value and return
   * without blocking or touching the UI.
   *
   * @param fn The function, called until the guard is reset.
   * @return The guard that unregisters the function. Empty without a Xenos driver.
   */
  [[nodiscard]] virtual ScopeGuard OnPipelinePrecompileProgress(
      MoveOnlyFunction<void(const PipelinePrecompileProgress&)> fn) = 0;

  /**
   * Starts a title held by gpu.xenos.precompile_hold_title now, for a Skip button. Creation goes
   * on in the background. Any thread, any time, and does nothing when the title is not held.
   */
  virtual void ReleaseTitleHold() = 0;

  /**
   * Returns the host GPU and graphics driver version the Xenos driver renders with, known once the
   * app has initialised. Empty without a Xenos driver.
   */
  virtual HostGpuInfo GetHostGpuInfo() const = 0;

  /**
   * Returns the storage file versions of the selected Xenos driver, known once the app has
   * initialised, and the pipeline storage kind once a title has attached. Call it from the thread
   * that launches and unloads titles. Empty without a Xenos driver.
   */
  virtual ShaderStorageInfo GetShaderStorageInfo() const = 0;
};

}  // namespace rex::gpu
