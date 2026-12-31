// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// Notes that a test can read afterwards.
#ifndef VERB_S3_TESTS_SUPPORT_KEPT_NOTES_H_
#define VERB_S3_TESTS_SUPPORT_KEPT_NOTES_H_

#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "notes.h"

namespace verb_s3 {

// Keeps the notes, and wants those about requests only if it is told to.
class KeptNotes : public Notes {
 public:
  explicit KeptNotes(bool wants_requests) : wants_requests_(wants_requests) {}

  bool Wants(NoteKind kind) const override {
    return kind != NoteKind::kRequest || wants_requests_;
  }
  void Add(NoteKind kind, const std::string& text) override {
    const std::lock_guard lock(mutex_);
    notes_[kind].push_back(text);
  }
  // Returns the notes of this kind, the oldest one first.
  std::vector<std::string> Of(NoteKind kind) const {
    const std::lock_guard lock(mutex_);
    const auto found = notes_.find(kind);
    return found == notes_.end() ? std::vector<std::string>() : found->second;
  }

 private:
  const bool wants_requests_;
  mutable std::mutex mutex_;
  std::map<NoteKind, std::vector<std::string>> notes_;
};

}  // namespace verb_s3

#endif  // VERB_S3_TESTS_SUPPORT_KEPT_NOTES_H_
