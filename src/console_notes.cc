// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
#include "console_notes.h"

#include <cstdio>
#include <string>

#include "notes.h"

namespace verbs3 {

bool ConsoleNotes::Wants(NoteKind kind) const {
  return kind == NoteKind::kWarning || verbosity_ > 0;
}

void ConsoleNotes::Add(NoteKind kind, const std::string& text) {
  switch (kind) {
    case NoteKind::kWarning:
      std::fprintf(stderr, "verbs3: %s\n", text.c_str());
      break;
    case NoteKind::kRetry:
      std::fprintf(stderr, "%s\n", text.c_str());
      break;
    case NoteKind::kRequest:
      std::puts(text.c_str());
      break;
  }
}

}  // namespace verbs3
