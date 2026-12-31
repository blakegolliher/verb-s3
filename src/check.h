// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
#ifndef VERB_S3_CHECK_H_
#define VERB_S3_CHECK_H_

#include "options.h"

namespace verb_s3 {

// Runs "verb-s3 check": proves on every path that object data really moves over
// RDMA, in both directions. Returns the exit code. Throws Error or Interrupted.
int RunCheck(const Options& options);

}  // namespace verb_s3

#endif  // VERB_S3_CHECK_H_
