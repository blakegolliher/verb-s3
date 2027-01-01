// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// The test of a single path between this machine and the server.
#ifndef VERB_S3_PATH_CHECK_H_
#define VERB_S3_PATH_CHECK_H_

#include <cstddef>
#include <string>
#include <vector>

#include "nic.h"
#include "rdma.h"
#include "s3_config.h"
#include "s3_url.h"

namespace verb_s3 {

// What to test. What the pointers point to must outlive the test.
struct CheckTarget {
  // None of these three may be null.
  const S3Config* s3 = nullptr;
  // Path::rdma_nic is an index of this.
  const std::vector<Nic>* nics = nullptr;
  Rdma* rdma = nullptr;
  // The test object gets a random name below this.
  S3Url parent;
  // Where the counters of the NICs are. Only tests have another one.
  std::string sysfs = "/sys";
  // See Options::verbosity.
  int verbosity = 0;
};

// How many steps of a test didn't pass, and what is left of it.
struct CheckResult {
  // Steps with a wrong result.
  int failed = 0;
  // Steps that could not be done, because the NIC has no counters.
  int unconfirmed = 0;
  // True if the test object could not be deleted.
  bool object_left = false;
};

// Uploads, checks and downloads one object over one path, and deletes it again.
// Prints every step. Throws Error if there is no way to go on, or Interrupted.
CheckResult CheckPath(const CheckTarget& target, size_t path_index);

}  // namespace verb_s3

#endif  // VERB_S3_PATH_CHECK_H_
