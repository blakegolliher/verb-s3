// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// Mixed uploads and downloads for a long time, with every byte verified.
// Every slot owns some objects. It keeps overwriting them with new contents and
// reads random ranges back, so stale, misplaced and missing data are noticed.
#ifndef VERB_S3_TESTS_HARDWARE_SOAK_H_
#define VERB_S3_TESTS_HARDWARE_SOAK_H_

#include <cstddef>

#include "hardware/hardware_tests.h"
#include "util.h"

namespace verb_s3 {

// How long a run takes, and how much it does at the same time.
struct SoakSettings {
  double seconds = 0;
  int threads = 8;
  int requests_per_thread = 16;
  size_t largest_object = 16 * kMib;
};

// Runs the test and prints what it does. Returns true if everything passed.
// Throws Error if it can't start.
bool RunSoakTest(const TestTarget& target, const SoakSettings& settings);

}  // namespace verb_s3

#endif  // VERB_S3_TESTS_HARDWARE_SOAK_H_
