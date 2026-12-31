// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// Changes what this process may lock, and finds out what it really can. Every
// test has a process of its own, so nothing has to be changed back.
#ifndef VERB_S3_TESTS_SUPPORT_LOCKED_MEMORY_H_
#define VERB_S3_TESTS_SUPPORT_LOCKED_MEMORY_H_

#include <cstddef>
#include <cstdint>

namespace verb_s3 {

// Does what `ulimit -l` does. Throws Error.
void SetLockLimit(uint64_t bytes);

// Locks this memory. Returns true if the kernel allowed that.
bool TryToLock(const void* memory, size_t size);

}  // namespace verb_s3

#endif  // VERB_S3_TESTS_SUPPORT_LOCKED_MEMORY_H_
