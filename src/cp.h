// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
#ifndef VERB_S3_CP_H_
#define VERB_S3_CP_H_

#include "options.h"

namespace verb_s3 {

// Runs "verb-s3 cp": copies one file to a bucket, or one object from it.
// Returns the exit code. Throws Error or Interrupted.
int RunCp(const Options& options);

}  // namespace verb_s3

#endif  // VERB_S3_CP_H_
