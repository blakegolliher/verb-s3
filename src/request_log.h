// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// How the user gets to see single requests: in errors, and in notes.
#ifndef VERB_S3_REQUEST_LOG_H_
#define VERB_S3_REQUEST_LOG_H_

#include <string>

#include "s3_message.h"
#include "source.h"

namespace verb_s3 {

// Returns text like "PUT s3://bucket/key (offset 0, 1024 bytes)".
std::string Describe(const Task& task);

// Returns what the answer to a data request says, and with `with_heads` also
// everything that went over the connection except the payload. The response
// has that only with S3Config::keeps_heads.
std::string RequestNote(const Task& task, const S3Response& response,
                        bool with_heads);

}  // namespace verb_s3

#endif  // VERB_S3_REQUEST_LOG_H_
