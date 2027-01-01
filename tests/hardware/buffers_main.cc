// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2027 Blake Golliher (github.com/blakegolliher)
//
// Usage: buffers_test s3://bucket/prefix/ [nics]
#include "console_notes.h"
#include "hardware/buffers.h"
#include "hardware/hardware_tests.h"
#include "options.h"
#include "s3_url.h"
#include "session.h"
#include "transfer.h"
#include "util.h"

namespace verb_s3 {
namespace {

bool Test(int argc, char** argv) {
  if (argc != 2 && argc != 3) {
    throw Error("usage: buffers_test s3://bucket/prefix/ [nics]");
  }
  const S3Url parent = ParseTestPrefix(argv[1]);
  Options options;
  options.nics = argc == 3 ? argv[2] : "";
  ConsoleNotes notes(options.verbosity);
  const Session session(SessionSettingsFor(options, &notes));
  return RunBuffersTest(TargetOf(session, parent), BuffersSettings());
}

}  // namespace
}  // namespace verb_s3

int main(int argc, char** argv) {
  return verb_s3::HardwareTestMain("buffers_test",
                                   [&] { return verb_s3::Test(argc, argv); });
}
