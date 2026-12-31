// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
#include "interrupt.h"

#include <unistd.h>

#include <csignal>

#include "cancel.h"
#include "exit_code.h"

namespace verb_s3 {
namespace {

void OnSignal(int signal) {
  const bool is_first = !interrupted.exchange(true);
  // A closed terminal can send several SIGHUP, and nobody asked for haste.
  if (!is_first && signal != SIGHUP) {
    _exit(kInterruptedExitCode);
  }
}

}  // namespace

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
CancelFlag interrupted{false};

void InstallSignalHandlers() {
  struct sigaction action{};
  action.sa_handler = OnSignal;
  sigaction(SIGINT, &action, nullptr);
  sigaction(SIGTERM, &action, nullptr);
  // `nohup` ignores it, so that the program goes on without the terminal.
  struct sigaction inherited{};
  sigaction(SIGHUP, nullptr, &inherited);
  if (inherited.sa_handler != SIG_IGN) {
    sigaction(SIGHUP, &action, nullptr);
  }
  signal(SIGPIPE, SIG_IGN);
}

void ThrowIfInterrupted() {
  if (interrupted) {
    throw Interrupted();
  }
}

}  // namespace verb_s3
