// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// Signature Version 4 against AWS's own example. tests/cli/test_signing.py
// compares real requests with botocore.
#include "signing.h"

#include <cstddef>
#include <string>

#include "s3_config.h"
#include "support/testing.h"

namespace verb_s3 {
namespace {

// Returns the signature of "GET Object" in the documentation, on this date.
std::string SignExample(Signer& signer, const std::string& date) {
  const std::string hash_of_nothing =
      "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
  const std::string value =
      signer.Authorization("GET", "/test.txt", /*query=*/"",
                           {{"host", "examplebucket.s3.amazonaws.com"},
                            {"range", "bytes=0-9"},
                            {"x-amz-content-sha256", hash_of_nothing},
                            {"x-amz-date", date}});
  return value.substr(value.rfind('=') + 1);
}

TEST(SignatureIsThatOfTheDocumentation) {
  S3Config config;
  config.region = "us-east-1";
  config.credentials.access_key = "AKIAIOSFODNN7EXAMPLE";
  config.credentials.secret_key = "wJalrXUtnFEMI/K7MDENG/bPxRfiCYEXAMPLEKEY";
  const std::string published =
      "f0e8bdb87c964420e857bd35b5d6ed310bd44f0170aba48dd91039c6036bdb41";
  const std::string date = "20130524T000000Z";
  Signer signer(&config);
  EXPECT_EQ(SignExample(signer, date), published);
  // It keeps a key for the day, and has to make another one for the next.
  EXPECT_EQ(SignExample(signer, date), published);
  const std::string next_date = "20130525T000000Z";
  Signer fresh_signer(&config);
  EXPECT_EQ(SignExample(signer, next_date),
            SignExample(fresh_signer, next_date));
  EXPECT_EQ(SignExample(signer, date), published);
}

// Servers take the parts of the header apart in their own ways, so its form
// stays the one that the AWS SDKs send.
TEST(HeaderHasTheFormOfTheSdks) {
  S3Config config;
  config.region = "eu-west-1";
  config.credentials.access_key = "access";
  config.credentials.secret_key = "secret";
  Signer signer(&config);
  const std::string value =
      signer.Authorization("PUT", "/bucket/key", "partNumber=1&uploadId=u",
                           {{"x-amz-date", "20260102T030405Z"},
                            {"x-amz-content-sha256", "UNSIGNED-PAYLOAD"},
                            {"host", "localhost:9000"}});
  const std::string start =
      "AWS4-HMAC-SHA256 Credential=access/20260102/eu-west-1/s3/aws4_request, "
      "SignedHeaders=host;x-amz-content-sha256;x-amz-date, Signature=";
  constexpr size_t kHexDigits = 64;
  EXPECT_EQ(value.substr(0, start.size()), start);
  EXPECT_EQ(value.size(), start.size() + kHexDigits);
}

// Without them there is nothing that could be signed, or no key of the day.
TEST(RequestWithoutDateOrHashIsRefused) {
  const S3Config config;
  Signer signer(&config);
  const StringMap complete = {{"x-amz-content-sha256", "UNSIGNED-PAYLOAD"},
                              {"x-amz-date", "20260102T030405Z"}};
  for (const char* const needed : {"x-amz-content-sha256", "x-amz-date"}) {
    StringMap headers = complete;
    headers.erase(needed);
    EXPECT_ERROR(signer.Authorization("GET", "/", /*query=*/"", headers),
                 std::string("without the header ") + needed);
  }
  for (const char* const date : {"", "20260102", "2026-01-02T03:04:05Z",
                                 "20260102T030405", "x0260102T030405Z"}) {
    StringMap headers = complete;
    headers["x-amz-date"] = date;
    EXPECT_ERROR(signer.Authorization("GET", "/", /*query=*/"", headers),
                 "it must look like YYYYMMDDTHHMMSSZ");
  }
  // A URL without a path means "/".
  EXPECT_EQ(signer.Authorization("GET", "", /*query=*/"", complete),
            signer.Authorization("GET", "/", /*query=*/"", complete));
}

// Returns the signature of a request with this value in one of its headers.
std::string SignValue(const std::string& value) {
  S3Config config;
  config.region = "us-east-1";
  config.credentials.access_key = "access";
  config.credentials.secret_key = "secret";
  Signer signer(&config);
  const std::string authorization =
      signer.Authorization("GET", "/test.txt", /*query=*/"",
                           {{"host", "localhost"},
                            {"x-amz-content-sha256", "UNSIGNED-PAYLOAD"},
                            {"x-amz-date", "20130524T000000Z"},
                            {"x-amz-meta-note", value}});
  return authorization.substr(authorization.rfind('=') + 1);
}

// The server signs what it received in the same way. For AWS, a value has no
// spaces at its ends, and several spaces in a row are one.
TEST(SpacesInValuesCountAsAwsCountsThem) {
  const std::string plain = SignValue("two words");
  EXPECT_EQ(SignValue("two   words"), plain);
  EXPECT_EQ(SignValue("  two words "), plain);
  EXPECT(SignValue("twowords") != plain);
  EXPECT(SignValue("two\twords") != plain);
}

TEST(NamesAreEncodedForUrls) {
  EXPECT_EQ(UriEncodePath("a b/\xc3\xbc+%~"), "a%20b/%C3%BC%2B%25~");
  EXPECT_EQ(UriEncode("a/b"), "a%2Fb");
}

}  // namespace
}  // namespace verb_s3
