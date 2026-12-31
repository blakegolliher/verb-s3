// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// An environment for commands that doesn't depend on who runs the tests.
#ifndef VERB_S3_TESTS_SUPPORT_FAKE_HOME_H_
#define VERB_S3_TESTS_SUPPORT_FAKE_HOME_H_

#include <string>

#include "support/temporary_directory.h"

namespace verb_s3 {

// What a command finds when a new user runs it: an empty home directory, and
// nothing about S3 in the environment. The environment stays like that, because
// every test has a process of its own.
class FakeHome {
 public:
  // Throws Error.
  FakeHome();
  FakeHome(const FakeHome&) = delete;
  FakeHome& operator=(const FakeHome&) = delete;

  // Sets an environment variable.
  void Set(const char* name, const std::string& value) const;
  // Puts keys for S3 into the environment. FakeStore accepts all.
  void SetKeys() const;

  const TemporaryDirectory& directory() const { return directory_; }

 private:
  const TemporaryDirectory directory_;
};

}  // namespace verb_s3

#endif  // VERB_S3_TESTS_SUPPORT_FAKE_HOME_H_
