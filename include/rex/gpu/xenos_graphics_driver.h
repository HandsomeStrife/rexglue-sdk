/**
 * @file        gpu/xenos_graphics_driver.h
 *
 * @copyright   Copyright (c) 2026 Tom Clay <tomc@tctechstuff.com>
 *              All rights reserved.
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#pragma once

#include <chrono>
#include <stop_token>

#include <rex/gpu/graphics_driver.h>
#include <rex/gpu/pipeline_precompile.h>
#include <rex/types.h>
#include <rex/utility.h>

namespace rex::gpu {

/**
 * A Xenos GPU. It adds what the guest kernel needs beyond presenting. GraphicsSystem routes the
 * kernel's calls here only when the title requires the Xenos family.
 */
class IXenosGraphicsDriver : public IGraphicsDriver {
 public:
  IXenosGraphicsDriver* AsXenos() final { return this; }

  /**
   * Starts reading commands from the guest ring buffer. Guest thread.
   *
   * @param size_log2 Log2 of its size in quadwords.
   */
  virtual void InitializeRingBuffer(u32 address, u32 size_log2) = 0;

  /**
   * Writes the ring's read pointer to guest memory as commands complete. Guest thread.
   *
   * @param address Guest physical address to write it to.
   * @param block_size_log2 Log2 of the quadwords between writes.
   */
  virtual void EnableReadPointerWriteBack(u32 address, u32 block_size_log2) = 0;

  /** Reads a GPU register for the guest. Any guest thread. */
  virtual u32 ReadRegister(u32 index) = 0;

  /** Writes a GPU register for the guest. Any guest thread. */
  virtual void WriteRegister(u32 index, u32 value) = 0;

  /** See IGraphicsSystem::GetPipelinePrecompileProgress. Any thread. */
  virtual PipelinePrecompileProgress GetPipelinePrecompileProgress() const { return {}; }

  /** See IGraphicsSystem::OnPipelinePrecompileProgress. */
  [[nodiscard]] virtual ScopeGuard OnPipelinePrecompileProgress(
      [[maybe_unused]] MoveOnlyFunction<void(const PipelinePrecompileProgress&)> fn) {
    return {};
  }

  /** See IGraphicsSystem::ReleaseTitleHold. Any thread. */
  virtual void ReleaseTitleHold() {}

  /** True when gpu.xenos.precompile_hold_title holds the attached title. */
  virtual bool IsTitleStartHeld() const { return false; }

  /**
   * Blocks until the title may start: at once unless gpu.xenos.precompile_hold_title holds it,
   * else until the stored pipelines exist, ReleaseTitleHold, the hold timeout, or a stop request.
   * Called once per launch by the title runtime on its own thread, never the UI thread.
   *
   * @param stop Ends the wait without starting the title, for an unload during the hold.
   * @return False when stopped.
   */
  virtual bool WaitForTitleStart([[maybe_unused]] const std::stop_token& stop) { return true; }

  /** See IGraphicsSystem::GetHostGpuInfo. */
  virtual HostGpuInfo GetHostGpuInfo() const { return {}; }

  /** See IGraphicsSystem::GetShaderStorageInfo. */
  virtual ShaderStorageInfo GetShaderStorageInfo() const { return {}; }
};

}  // namespace rex::gpu
