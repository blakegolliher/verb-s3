// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// Moves threads to the CPUs and the memory that are close to the NICs.
#ifndef VERB_S3_NUMA_H_
#define VERB_S3_NUMA_H_

#include <string>
#include <vector>

#include "nic.h"

namespace verb_s3 {

// Keeps the calling thread, and so all threads that it starts later and the
// memory that they touch first, on the NUMA node of the NICs. Uses only CPUs
// that it may already use, because somebody may have chosen them, for example
// with taskset. Nothing changes if the NICs are on several nodes, if nobody
// knows on which, or if there is no such CPU. This only makes things faster, so
// it doesn't report a failure. Only tests have another `sysfs`.
void StayCloseTo(const std::vector<Nic>& nics,
                 const std::string& sysfs = "/sys");

}  // namespace verb_s3

#endif  // VERB_S3_NUMA_H_
