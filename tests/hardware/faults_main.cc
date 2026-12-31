// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// Usage: faults_test s3://bucket/prefix/ [nics]
#include "console_notes.h"
#include "hardware/faults.h"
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
    throw Error("usage: faults_test s3://bucket/prefix/ [nics]");
  }
  const S3Url parent = ParseTestPrefix(argv[1]);
  Options options;
  options.nics = argc == 3 ? argv[2] : "";
  ConsoleNotes notes(options.verbosity);
  const Session session(SessionSettingsFor(options, &notes));
  return RunFaultsTest(TargetOf(session, parent), FaultsSettings());
}

}  // namespace
}  // namespace verb_s3

int main(int argc, char** argv) {
  return verb_s3::HardwareTestMain("faults_test",
                                   [&] { return verb_s3::Test(argc, argv); });
}
