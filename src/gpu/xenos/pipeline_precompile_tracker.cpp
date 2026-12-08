/**
 * @file        gpu/xenos/pipeline_precompile_tracker.cpp
 *
 * @copyright   Copyright (c) 2026 Tom Clay <tomc@tctechstuff.com>
 *              All rights reserved.
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#include "gpu/xenos/pipeline_precompile_tracker.h"

#include <algorithm>
#include <utility>

namespace rex::gpu {

namespace {

using Clock = std::chrono::steady_clock;

i64 NowTicks() {
  return Clock::now().time_since_epoch().count();
}

f64 TicksToMs(i64 ticks) {
  return std::chrono::duration<f64, std::milli>(Clock::duration(ticks)).count();
}

constexpr i64 kNotifyIntervalTicks =
    std::chrono::duration_cast<Clock::duration>(std::chrono::milliseconds(50)).count();

}  // namespace

struct PipelinePrecompileTracker::Subscriber {
  explicit Subscriber(MoveOnlyFunction<void(const Progress&)> fn) : fn(std::move(fn)) {}

  /** Serializes the calls of this subscriber and its removal. */
  std::mutex mutex;
  MoveOnlyFunction<void(const Progress&)> fn;
  bool removed = false;
  /** The thread inside fn, so a guard reset from the callback itself doesn't relock mutex. */
  std::atomic<std::thread::id> calling{};
};

struct PipelinePrecompileTracker::Subscribers {
  std::mutex mutex;
  std::vector<std::shared_ptr<Subscriber>> list;
};

PipelinePrecompileTracker::PipelinePrecompileTracker()
    : subscribers_(std::make_shared<Subscribers>()) {}

PipelinePrecompileTracker::~PipelinePrecompileTracker() {
  ReleaseHold();
}

void PipelinePrecompileTracker::Reset(bool hold_title, std::chrono::seconds hold_timeout) {
  {
    std::lock_guard lock(wait_mutex_);
    hold_.store(hold_title, std::memory_order_release);
    held_.store(false, std::memory_order_release);
    hold_timeout_ = hold_timeout;
  }
  storage_kind_.store(nullptr, std::memory_order_release);
  total_.store(0, std::memory_order_relaxed);
  done_.store(0, std::memory_order_relaxed);
  failed_.store(0, std::memory_order_relaxed);
  start_ticks_.store(0, std::memory_order_relaxed);
  end_ticks_.store(0, std::memory_order_relaxed);
  last_notify_ticks_.store(0, std::memory_order_relaxed);
  phase_.store(Progress::Phase::kNotStarted, std::memory_order_release);
  WakeWaiters();
  // Callback-driven UIs also see the reset, such as after DetachTitle stopped a creation.
  Notify(true);
}

void PipelinePrecompileTracker::BeginTranslating(const char* storage_kind) {
  storage_kind_.store(storage_kind, std::memory_order_release);
  start_ticks_.store(NowTicks(), std::memory_order_relaxed);
  end_ticks_.store(0, std::memory_order_relaxed);
  phase_.store(Progress::Phase::kTranslating, std::memory_order_release);
  Notify(true);
}

void PipelinePrecompileTracker::BeginCreating(u32 total) {
  total_.store(total, std::memory_order_relaxed);
  done_.store(0, std::memory_order_relaxed);
  failed_.store(0, std::memory_order_relaxed);
  if (!total) {
    Finish();
    return;
  }
  phase_.store(Progress::Phase::kCreating, std::memory_order_release);
  Notify(true);
}

void PipelinePrecompileTracker::CountPipeline(bool failed) {
  if (failed) {
    failed_.fetch_add(1, std::memory_order_relaxed);
  }
  const u32 done = done_.fetch_add(1, std::memory_order_acq_rel) + 1;
  if (done >= total_.load(std::memory_order_relaxed)) {
    Finish();
  } else {
    Notify(false);
  }
}

void PipelinePrecompileTracker::Finish() {
  if (phase_.exchange(Progress::Phase::kDone, std::memory_order_acq_rel) ==
      Progress::Phase::kDone) {
    return;
  }
  if (!start_ticks_.load(std::memory_order_relaxed)) {
    start_ticks_.store(NowTicks(), std::memory_order_relaxed);
  }
  end_ticks_.store(NowTicks(), std::memory_order_relaxed);
  WakeWaiters();
  Notify(true);
}

PipelinePrecompileTracker::Progress PipelinePrecompileTracker::Get() const {
  Progress progress;
  progress.phase = phase_.load(std::memory_order_acquire);
  progress.pipelines_total = total_.load(std::memory_order_relaxed);
  progress.pipelines_done =
      std::min(done_.load(std::memory_order_relaxed), progress.pipelines_total);
  progress.pipelines_failed = failed_.load(std::memory_order_relaxed);
  const i64 start = start_ticks_.load(std::memory_order_relaxed);
  if (start) {
    const i64 end = end_ticks_.load(std::memory_order_relaxed);
    progress.elapsed_ms = TicksToMs((end ? end : NowTicks()) - start);
  }
  progress.title_held = held_.load(std::memory_order_acquire);
  return progress;
}

ScopeGuard PipelinePrecompileTracker::Subscribe(MoveOnlyFunction<void(const Progress&)> fn) {
  auto subscriber = std::make_shared<Subscriber>(std::move(fn));
  {
    std::lock_guard lock(subscribers_->mutex);
    subscribers_->list.push_back(subscriber);
  }
  return ScopeGuard([weak_subscribers = std::weak_ptr<Subscribers>(subscribers_), subscriber] {
    if (subscriber->calling.load(std::memory_order_acquire) == std::this_thread::get_id()) {
      // Reset from inside the callback, on the thread that already holds subscriber->mutex.
      subscriber->removed = true;
    } else {
      // Waits for a call in progress, so the function is never called after the guard resets.
      std::lock_guard call_lock(subscriber->mutex);
      subscriber->removed = true;
    }
    if (auto subscribers = weak_subscribers.lock()) {
      std::lock_guard lock(subscribers->mutex);
      std::erase(subscribers->list, subscriber);
    }
  });
}

void PipelinePrecompileTracker::Notify(bool phase_changed) {
  const i64 now = NowTicks();
  if (!phase_changed) {
    i64 last = last_notify_ticks_.load(std::memory_order_relaxed);
    if (now - last < kNotifyIntervalTicks ||
        !last_notify_ticks_.compare_exchange_strong(last, now, std::memory_order_relaxed)) {
      return;
    }
  } else {
    last_notify_ticks_.store(now, std::memory_order_relaxed);
  }
  std::vector<std::shared_ptr<Subscriber>> subscribers;
  {
    std::lock_guard lock(subscribers_->mutex);
    if (subscribers_->list.empty()) {
      return;
    }
    subscribers = subscribers_->list;
  }
  // The snapshot is taken under the lock, so a late throttled update can't be delivered after a
  // newer one such as kDone.
  std::lock_guard notify_lock(notify_mutex_);
  const Progress progress = Get();
  for (const std::shared_ptr<Subscriber>& subscriber : subscribers) {
    std::lock_guard call_lock(subscriber->mutex);
    if (!subscriber->removed && subscriber->fn) {
      subscriber->calling.store(std::this_thread::get_id(), std::memory_order_release);
      subscriber->fn(progress);
      subscriber->calling.store(std::thread::id(), std::memory_order_release);
    }
  }
}

void PipelinePrecompileTracker::ReleaseHold() {
  {
    std::lock_guard lock(wait_mutex_);
    hold_.store(false, std::memory_order_release);
  }
  wait_cond_.notify_all();
}

bool PipelinePrecompileTracker::IsHoldRequested() const {
  return hold_.load(std::memory_order_acquire) &&
         phase_.load(std::memory_order_acquire) != Progress::Phase::kDone;
}

void PipelinePrecompileTracker::WakeWaiters() {
  {
    // Taking the mutex orders the state change before a waiter's predicate check.
    std::lock_guard lock(wait_mutex_);
  }
  wait_cond_.notify_all();
}

bool PipelinePrecompileTracker::WaitForTitleStart(const std::stop_token& stop) {
  if (!hold_.load(std::memory_order_acquire)) {
    return !stop.stop_requested();
  }
  // Registered before taking the lock: with a stop already requested it runs at once in this
  // thread, and it takes the lock itself.
  std::stop_callback wake_on_stop(stop, [this] { WakeWaiters(); });
  std::unique_lock lock(wait_mutex_);
  held_.store(true, std::memory_order_release);
  const auto done = [&] {
    return stop.stop_requested() || !hold_.load(std::memory_order_acquire) ||
           phase_.load(std::memory_order_acquire) == Progress::Phase::kDone;
  };
  if (hold_timeout_.count() > 0) {
    wait_cond_.wait_for(lock, hold_timeout_, done);
  } else {
    wait_cond_.wait(lock, done);
  }
  held_.store(false, std::memory_order_release);
  lock.unlock();
  Notify(true);
  return !stop.stop_requested();
}

}  // namespace rex::gpu
