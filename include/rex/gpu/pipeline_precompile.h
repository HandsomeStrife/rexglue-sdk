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

}  // namespace rex::gpu
