// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// How the user names buckets and objects: s3://bucket/key
#ifndef VERB_S3_S3_URL_H_
#define VERB_S3_S3_URL_H_

#include <string>
#include <string_view>

namespace verb_s3 {

// The parts of an S3 URL.
struct S3Url {
  std::string bucket;
  // Raw bytes, without any encoding. May be empty.
  std::string key;
};

// Returns the URL of an object, or of all objects whose keys start like this.
std::string FormatS3Url(const std::string& bucket, const std::string& key);

// Returns true if the text is meant as such a URL, right or wrong.
bool IsS3Url(std::string_view text);

// Returns the parts of the URL. Throws Error if there is no bucket in it.
S3Url ParseS3Url(const std::string& url);
// Does the same, but the key of the result is empty or ends with '/'.
S3Url ParseS3Prefix(const std::string& url);

}  // namespace verb_s3

#endif  // VERB_S3_S3_URL_H_
