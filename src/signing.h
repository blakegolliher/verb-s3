// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// Signature Version 4 of S3 requests:
// https://docs.aws.amazon.com/AmazonS3/latest/developerguide/sig-v4-header-based-auth.html
#ifndef VERB_S3_SIGNING_H_
#define VERB_S3_SIGNING_H_

#include <cstddef>
#include <string>
#include <string_view>

#include "s3_config.h"
#include "util.h"

namespace verb_s3 {

// Returns the text as a part of a URL.
std::string UriEncode(std::string_view text);
// Does the same, but leaves every '/' as it is.
std::string UriEncodePath(std::string_view path);
// Returns the query of a URL in the form that is signed: encoded and in order.
std::string CanonicalQuery(const NamedTexts& query);

// Returns the SHA-256 hash of the data, in hexadecimal digits. Throws Error.
std::string Sha256Hex(const void* data, size_t size);

// Signs requests as one user. Only one thread at a time may use it.
class Signer {
 public:
  // `config` must outlive this.
  explicit Signer(const S3Config* config);
  Signer(const Signer&) = delete;
  Signer& operator=(const Signer&) = delete;

  // Returns the value of the Authorization header. Path and query must be
  // encoded as in the URL, and the query is in its canonical form already.
  // All of the headers are signed. Their names are in lower case, and
  // x-amz-date and x-amz-content-sha256 must be among them. Throws Error.
  std::string Authorization(const std::string& method, const std::string& path,
                            const std::string& query, const StringMap& headers);

 private:
  // Makes `key_` and `scope_` those of the day, which is the YYYYMMDD of an
  // x-amz-date. Derives the key only if the day is another one than the
  // last time. Throws Error.
  void UseDay(std::string_view day);

  // Region and credentials must stay as they are while this exists.
  const S3Config* const config_;
  // The day of `scope_` and `key_`, as YYYYMMDD. Empty before the first
  // request.
  std::string day_;
  // What a signature is good for: day, region, service and "aws4_request",
  // with "/" between them.
  std::string scope_;
  // The signing key of `day_`, as raw bytes.
  std::string key_;
};

}  // namespace verb_s3

#endif  // VERB_S3_SIGNING_H_
