// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
#ifndef VERB_S3_SYNC_H_
#define VERB_S3_SYNC_H_

#include "options.h"

namespace verb_s3 {

// Runs "verb-s3 sync": uploads a directory tree. Returns the exit code. Throws
// Error or Interrupted.
int RunSync(const Options& options);

}  // namespace verb_s3

#endif  // VERB_S3_SYNC_H_
