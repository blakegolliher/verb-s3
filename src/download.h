// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// Downloads an object into a file.
#ifndef VERB_S3_DOWNLOAD_H_
#define VERB_S3_DOWNLOAD_H_

#include <string>

#include "options.h"
#include "run_stats.h"
#include "s3_url.h"
#include "session.h"

namespace verb_s3 {

// Downloads one object. Only when all of it has arrived, the file at `path`
// gets replaced, or appears if there is none. Throws Error or Interrupted, and
// then leaves everything as it was.
RunStats DownloadObject(const Options& options, const Session& session,
                        const S3Url& from, const std::string& path);

}  // namespace verb_s3

#endif  // VERB_S3_DOWNLOAD_H_
