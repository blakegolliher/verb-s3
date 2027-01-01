// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// Usage: soak_test s3://bucket/prefix/ <seconds> [nics]
#include <cstdio>

#include "console_notes.h"
#include "hardware/hardware_tests.h"
#include "hardware/soak.h"
#include "options.h"
#include "s3_url.h"
#include "session.h"
#include "transfer.h"
#include "util.h"

namespace verb_s3 {
namespace {

bool Test(int argc, char** argv) {
  if (argc != 3 && argc != 4) {
    throw Error("usage: soak_test s3://bucket/prefix/ <seconds> [nics]");
  }
  const S3Url parent = ParseTestPrefix(argv[1]);
  SoakSettings settings;
  settings.seconds = ParseSeconds(argv[2]);
  Options options;
  options.nics = argc == 4 ? argv[3] : "";
  ConsoleNotes notes(options.verbosity);
  const Session session(SessionSettingsFor(options, &notes));
  std::fputs(session.About().c_str(), stdout);
  return RunSoakTest(TargetOf(session, parent), settings);
}

}  // namespace
}  // namespace verb_s3

int main(int argc, char** argv) {
  return verb_s3::HardwareTestMain("soak_test",
                                   [&] { return verb_s3::Test(argc, argv); });
}
