// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// How work ends early, and how it repeats what failed. Everything that can take
// long looks at a flag: requests, waiting, disk access. Whoever starts the work
// chooses the flag. The engine has one more of its own for each run, which it
// also sets after an error. interrupt.h has the flag that Ctrl-C sets.
#ifndef VERB_S3_CANCEL_H_
#define VERB_S3_CANCEL_H_

#include <atomic>
#include <string>

#include "util.h"

namespace verb_s3 {

// Tells work that takes long to end early. Any thread can set it.
using CancelFlag = std::atomic<bool>;

// Says that a function ended early because somebody set the flag that it looks
// at, such as `interrupted` after Ctrl-C.
class Interrupted : public Error {
 public:
  // `details` follow the word "interrupted".
  explicit Interrupted(const std::string& details = "")
      : Error("interrupted" + details) {}
};

// How often a request is sent at most, if it fails for a reason that may pass.
inline constexpr int kMaxAttempts = 4;

// Returns how many seconds to wait before another attempt, after so many failed
// ones: 0.1, 0.4, 1.6, and then 5 every time.
double RetryDelay(int failures);

}  // namespace verb_s3

#endif  // VERB_S3_CANCEL_H_
