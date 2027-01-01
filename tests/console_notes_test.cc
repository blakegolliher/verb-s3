// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// What a command does with what the library has to say.
#include "console_notes.h"

#include "notes.h"
#include "support/testing.h"

namespace verb_s3 {
namespace {

// What a command does with the notes: without -v, only warnings are made.
TEST(CommandPrintsItsNotes) {
  const ConsoleNotes quiet(/*verbosity=*/0);
  EXPECT(quiet.Wants(NoteKind::kWarning));
  EXPECT(!quiet.Wants(NoteKind::kRetry));
  EXPECT(!quiet.Wants(NoteKind::kRequest));
  ConsoleNotes verbose(/*verbosity=*/1);
  for (const NoteKind kind :
       {NoteKind::kWarning, NoteKind::kRetry, NoteKind::kRequest}) {
    EXPECT(verbose.Wants(kind));
  }
  // Standard output has the requests, and standard error the rest.
  EXPECT_EQ(testing::OutputOf([&verbose] {
              verbose.Add(NoteKind::kRequest, "a request");
              verbose.Add(NoteKind::kRetry, "a retry");
              verbose.Add(NoteKind::kWarning, "a warning");
            }),
            "a request\n");
}

}  // namespace
}  // namespace verb_s3
