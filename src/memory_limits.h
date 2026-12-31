// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// How much memory the buffers may take.
#ifndef VERB_S3_MEMORY_LIMITS_H_
#define VERB_S3_MEMORY_LIMITS_H_

#include <cstdint>
#include <istream>
#include <optional>

namespace verb_s3 {

// How much memory this process can still use.
struct MemoryLimits {
  // The bytes that programs can still get.
  uint64_t available = 0;
  // The bytes that this process may lock. UINT64_MAX means that there is no
  // limit.
  uint64_t lockable = 0;
};

// Returns the limits of this process at this moment. Throws Error if the system
// doesn't tell. Tests that must not depend on the machine define this function
// themselves.
MemoryLimits CurrentMemoryLimits();

// Returns the bytes that the field MemAvailable of `meminfo` states, or nothing
// if it isn't there or makes no sense. `meminfo` is in the format of
// /proc/meminfo.
std::optional<uint64_t> ParseAvailableMemory(std::istream& meminfo);

}  // namespace verb_s3

#endif  // VERB_S3_MEMORY_LIMITS_H_
