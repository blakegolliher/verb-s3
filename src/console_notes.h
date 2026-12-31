// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// Where the notes of a command go.
#ifndef VERB_S3_CONSOLE_NOTES_H_
#define VERB_S3_CONSOLE_NOTES_H_

#include <string>

#include "notes.h"

namespace verb_s3 {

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

}  // namespace verb_s3

#endif  // VERB_S3_CONSOLE_NOTES_H_
