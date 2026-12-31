// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
#ifndef VERB_S3_THREAD_H_
#define VERB_S3_THREAD_H_

#include <string>
#include <system_error>
#include <thread>
#include <utility>

#include "util.h"

namespace verb_s3 {

// Starts a thread like the constructor of std::jthread, but throws an Error
// that says what failed. The function must not throw.
template <typename Function>
std::jthread StartThread(Function&& function) {
  try {
    return std::jthread(std::forward<Function>(function));
  } catch (const std::system_error& e) {
    throw Error(std::string("cannot start a thread: ") + e.what());
  }
}

}  // namespace verb_s3

#endif  // VERB_S3_THREAD_H_
