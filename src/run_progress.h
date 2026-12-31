// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// How far a run of the engine is, for whoever shows it.
#ifndef VERB_S3_RUN_PROGRESS_H_
#define VERB_S3_RUN_PROGRESS_H_

#include <cstddef>
#include <cstdint>

namespace verb_s3 {

// Engine::Run() calls these on the thread that called it. What they throw
// ends the run as its first error.
class RunProgress {
 public:
  RunProgress(const RunProgress&) = delete;
  RunProgress& operator=(const RunProgress&) = delete;
  virtual ~RunProgress() = default;

  // Takes how much is done by now. That comes many times a second.
  virtual void Update(uint64_t bytes, size_t files) = 0;
  // Takes how much was done when the work ended, and how long it took. This
  // is the last call of a run, also of one that failed or was interrupted. It
  // doesn't come if Update() threw.
  virtual void Finish(uint64_t bytes, size_t files, double seconds) = 0;

 protected:
  RunProgress() = default;
};

}  // namespace verb_s3

#endif  // VERB_S3_RUN_PROGRESS_H_
