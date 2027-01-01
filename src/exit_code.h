// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// The exit codes of the program. 0 means that everything worked.
#ifndef VERB_S3_EXIT_CODE_H_
#define VERB_S3_EXIT_CODE_H_

namespace verb_s3 {

inline constexpr int kFailureExitCode = 1;
// The arguments make no sense, or there are none.
inline constexpr int kUsageExitCode = 2;
// After Ctrl-C: 128 plus the number of SIGINT, as shells do it.
inline constexpr int kInterruptedExitCode = 130;

}  // namespace verb_s3

#endif  // VERB_S3_EXIT_CODE_H_
