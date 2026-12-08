/**
 * @file        gpu/xenos/pipeline_precompile_tracker.h
 *
 * @copyright   Copyright (c) 2026 Tom Clay <tomc@tctechstuff.com>
 *              All rights reserved.
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#pragma once

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <stop_token>
#include <thread>
#include <vector>

#include <rex/gpu/pipeline_precompile.h>
#include <rex/types.h>
#include <rex/utility.h>

#include "gpu/xenos/xenos_export.h"

namespace rex::gpu {

/**
 * Progress of creating the stored pipelines of one title launch, and the hold that keeps the
 * title's main thread from starting until they exist. The pipeline cache reports into it from the
 * command processor and creation threads; the app reads it from any thread.
 */
class REX_GPU_XENOS_API PipelinePrecompileTracker {
 public:
  using Progress = PipelinePrecompileProgress;

  PipelinePrecompileTracker();
  ~PipelinePrecompileTracker();

  /** Back to kNotStarted for a new title launch, with the hold set as given. */
  void Reset(bool hold_title, std::chrono::seconds hold_timeout);

  /**
   * Starts kTranslating. Command processor thread.
   *
   * @param storage_kind The middle of the pipeline storage file name, such as rtv.d3d12: a string
   *        literal, kept until the next Reset.
   */
  void BeginTranslating(const char* storage_kind);

  /** The storage kind of this launch, or null before kTranslating. Any thread. */
  const char* GetStorageKind() const { return storage_kind_.load(std::memory_order_acquire); }

  /**
   * Starts kCreating for a list of stored pipelines, or goes to kDone when it is empty.
   *
   * @param total Stored pipelines queued for creation.
   */
  void BeginCreating(u32 total);

  /**
   * Counts one stored pipeline as created or failed, going to kDone with the last one. Any thread.
   *
   * @param failed True when creation failed.
   */
  void CountPipeline(bool failed);

  /** Goes to kDone, for storage that ends early, such as nothing to load or a shutdown. */
  void Finish();

  Progress Get() const;

  /**
   * Registers a progress callback. The function runs on the thread that changed the progress, the
   * command processor or a creation thread, so it must not block. It may reset its own guard. The
   * guard may outlive the tracker.
   */
  ScopeGuard Subscribe(MoveOnlyFunction<void(const Progress&)> fn);

  void ReleaseHold();

  /** True while the title must wait: the hold is set and not released or finished. */
  bool IsHoldRequested() const;

  /** See IXenosGraphicsDriver::WaitForTitleStart. */
  bool WaitForTitleStart(const std::stop_token& stop);

 private:
  struct Subscriber;
  struct Subscribers;

  /** Calls the subscribers, always on a phase change and otherwise at most every 50 ms. */
  void Notify(bool phase_changed);
  /** Wakes a waiting WaitForTitleStart. */
  void WakeWaiters();

  std::atomic<Progress::Phase> phase_{Progress::Phase::kNotStarted};
  std::atomic<u32> total_{0};
  std::atomic<u32> done_{0};
  std::atomic<u32> failed_{0};
  /** steady_clock ticks of the kTranslating start, and of kDone or 0 while running. */
  std::atomic<i64> start_ticks_{0};
  std::atomic<i64> end_ticks_{0};
  std::atomic<i64> last_notify_ticks_{0};

  std::atomic<const char*> storage_kind_{nullptr};
  std::atomic<bool> hold_{false};
  std::atomic<bool> held_{false};
  std::chrono::seconds hold_timeout_{0};

  std::mutex wait_mutex_;
  std::condition_variable wait_cond_;

  /** Held while taking a snapshot and delivering it, so callbacks see the progress in order. */
  std::mutex notify_mutex_;
  /** Shared with the guards, which may outlive the tracker. */
  std::shared_ptr<Subscribers> subscribers_;
};

}  // namespace rex::gpu
