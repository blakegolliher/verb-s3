// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// What the connections and the engine have to say while they work. They print
// nothing themselves: a command has standard output and standard error for it,
// and a program with other work has its own place.
#ifndef VERB_S3_NOTES_H_
#define VERB_S3_NOTES_H_

#include <string>

namespace verb_s3 {

enum class NoteKind {
  // What the user has to know, such as an upload that may be left in the
  // bucket.
  kWarning,
  // A request failed and is sent again.
  kRetry,
  // The answer to one request for data.
  kRequest,
};

// Whoever takes the notes. Any thread can call the functions, also several at
// the same time.
class Notes {
 public:
  Notes(const Notes&) = delete;
  Notes& operator=(const Notes&) = delete;
  virtual ~Notes() = default;

  // Returns true if notes of this kind are wanted. Making a note takes time,
  // so nobody makes one for every request unless it is. The answer must
  // always be the same.
  virtual bool Wants(NoteKind kind) const = 0;
  // Takes a note of a kind that is wanted: one or more lines, without a line
  // end after the last one.
  virtual void Add(NoteKind kind, const std::string& text) = 0;

 protected:
  Notes() = default;
};

// Returns true if there is somebody who wants notes of this kind.
inline bool WantsNote(const Notes* notes, NoteKind kind) {
  return notes != nullptr && notes->Wants(kind);
}

// Gives the note to whoever wants it. `notes` can be null.
inline void AddNote(Notes* notes, NoteKind kind, const std::string& text) {
  if (WantsNote(notes, kind)) {
    notes->Add(kind, text);
  }
}

}  // namespace verb_s3

#endif  // VERB_S3_NOTES_H_
