// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
#include <cstdio>
#include <exception>

#include "bench.h"
#include "check.h"
#include "cp.h"
#include "exit_code.h"
#include "interrupt.h"
#include "options.h"
#include "sync.h"

namespace verb_s3 {
namespace {

// Runs the command. Returns the exit code of the program.
int Run(const Options& options) {
  switch (options.command) {
    case Command::kCheck:
      return RunCheck(options);
    case Command::kCp:
      return RunCp(options);
    case Command::kSync:
      return RunSync(options);
    case Command::kBench:
      return RunBench(options);
    case Command::kHelp:
      std::fputs(Usage().c_str(), stdout);
      return 0;
    case Command::kVersion:
      std::printf("verb-s3 %s\n", VERB_S3_VERSION);
      return 0;
    case Command::kNone:
      break;
  }
  if (!options.arguments.empty()) {
    std::fprintf(stderr, "verb-s3: unknown command '%s'\n\n",
                 options.arguments.front().c_str());
  }
  std::fputs(Usage().c_str(), stderr);
  return kUsageExitCode;
}

}  // namespace
}  // namespace verb_s3

int main(int argc, char** argv) {
  verb_s3::InstallSignalHandlers();
  try {
    return verb_s3::Run(verb_s3::ParseArguments({argv + 1, argv + argc}));
  } catch (const std::exception& e) {
    std::fflush(stdout);
    std::fprintf(stderr, "verb-s3: %s\n", e.what());
    return verb_s3::interrupted ? verb_s3::kInterruptedExitCode
                                : verb_s3::kFailureExitCode;
  }
}
