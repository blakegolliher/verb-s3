// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
#ifndef VERB_S3_BENCH_H_
#define VERB_S3_BENCH_H_

#include "options.h"

namespace verb_s3 {

// Runs "verb-s3 bench": measures transfers from memory to memory, without a
// disk. Returns the exit code. Throws Error or Interrupted.
int RunBench(const Options& options);

}  // namespace verb_s3

#endif  // VERB_S3_BENCH_H_
