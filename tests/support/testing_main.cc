// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// The main function of every test program:
//
//   <test program> [part of a test's name]...
#include "support/testing.h"

int main(int argc, char** argv) {
  return verb_s3::testing::RunTests(argc, argv);
}
