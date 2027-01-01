// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2027 Blake Golliher (github.com/blakegolliher)
//
// Moves objects with buffers that the program keeps (ProgramBuffer), so that a
// payload goes straight between the server and that memory.
//
// First without failures: every token has to name the memory of the program,
// and the engine must need no buffer of its own. Then every buffer gets one
// request with a bad token, whose RDMA operation fails. From then on no server
// may reach the buffer, not even with a token that was good before, and the
// buffer has to go on working, at the price of a copy. All data is compared
// byte for byte.
#ifndef VERB_S3_TESTS_HARDWARE_BUFFERS_H_
#define VERB_S3_TESTS_HARDWARE_BUFFERS_H_

#include <cstddef>

#include "hardware/hardware_tests.h"
#include "util.h"

namespace verb_s3 {

// How much a run moves. There is one buffer for every request that can run at
// the same time.
struct BuffersSettings {
  int threads = 4;
  int requests_per_thread = 4;
  size_t objects = 200;
  size_t object_size = 3 * kMib;
};

// Runs the test and prints what it finds. Returns true if everything passed.
// Throws Error if it can't start.
bool RunBuffersTest(const TestTarget& target, const BuffersSettings& settings);

}  // namespace verb_s3

#endif  // VERB_S3_TESTS_HARDWARE_BUFFERS_H_
