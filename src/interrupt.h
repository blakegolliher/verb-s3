// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// Ctrl-C, for a program that has the process to itself. Signals set one flag,
// and the commands look at it. The engine and what it is made of know nothing
// of this: they look at the flag that their caller gave them, see cancel.h.
//
// After Ctrl-C a command deletes what it left unfinished, and exits with code
// 130. What is already published stays: an uploaded object, also if it isn't
// verified yet, or a downloaded file with its final name.
#ifndef VERB_S3_INTERRUPT_H_
#define VERB_S3_INTERRUPT_H_

#include "cancel.h"

namespace verb_s3 {

static_assert(CancelFlag::is_always_lock_free, "The signal handler sets one.");

// Set by Ctrl-C, SIGTERM and SIGHUP, and never cleared. What has to happen even
// then, like deleting temporary objects, doesn't look at it, but has a
// deadline. A second Ctrl-C or SIGTERM ends the program at once, also with exit
// code 130.
//
// It is global, because a signal handler has no other way to reach it.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
extern CancelFlag interrupted;

// Makes Ctrl-C and SIGTERM set `interrupted`, and SIGHUP unless the program was
// started so that it ignores that. Also makes it ignore SIGPIPE, so that
// writing to a closed connection is an ordinary error.
void InstallSignalHandlers();

// Throws Interrupted if `interrupted` is set.
void ThrowIfInterrupted();

}  // namespace verb_s3

#endif  // VERB_S3_INTERRUPT_H_
