// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// Where the notes of a command go.
#ifndef VERBS3_CONSOLE_NOTES_H_
#define VERBS3_CONSOLE_NOTES_H_

#include <string>

#include "notes.h"

namespace verbs3 {

// Prints warnings and retries to standard error, and requests to standard
// output. Without -v, only the warnings are wanted.
class ConsoleNotes : public Notes {
 public:
  // See Options::verbosity.
  explicit ConsoleNotes(int verbosity) : verbosity_(verbosity) {}

  bool Wants(NoteKind kind) const override;
  void Add(NoteKind kind, const std::string& text) override;

 private:
  const int verbosity_;
};

}  // namespace verbs3

#endif  // VERBS3_CONSOLE_NOTES_H_
