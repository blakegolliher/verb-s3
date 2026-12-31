// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
#include "signing.h"

#include <openssl/evp.h>
#include <openssl/hmac.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "s3_config.h"
#include "util.h"

namespace verb_s3 {
namespace {

constexpr size_t kHashSize = 32;

// Returns the hash as raw bytes. Throws Error.
std::string Sha256(const void* data, size_t size) {
  unsigned char hash[kHashSize];
  if (EVP_Digest(data, size, hash, nullptr, EVP_sha256(), nullptr) != 1) {
    throw Error("OpenSSL can't calculate SHA-256");
  }
  return {hash, hash + kHashSize};
}

// Returns the authentication code as raw bytes. Throws Error.
std::string HmacSha256(const std::string& key, const std::string& text) {
  unsigned char code[kHashSize];
  const auto* const data = reinterpret_cast<const unsigned char*>(text.data());
  if (HMAC(EVP_sha256(), key.data(), static_cast<int>(key.size()), data,
           text.size(), code, nullptr) == nullptr) {
    throw Error("OpenSSL can't calculate HMAC-SHA-256");
  }
  return {code, code + kHashSize};
}

// Returns the bytes in hexadecimal digits.
std::string Hex(std::string_view bytes) {
  constexpr char kDigits[] = "0123456789abcdef";
  std::string text;
  for (const char byte : bytes) {
    const auto value = static_cast<unsigned char>(byte);
    text += {kDigits[value / 16], kDigits[value % 16]};
  }
  return text;
}

// Returns true for what a URL may contain as it is, wherever it stands.
bool IsUnreserved(char character) {
  constexpr std::string_view kUnreserved =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._~";
  return kUnreserved.find(character) != std::string_view::npos;
}

// Appends the character in the form that it has in a URL.
void AppendEncoded(std::string& text, char character) {
  constexpr char kDigits[] = "0123456789ABCDEF";
  if (IsUnreserved(character)) {
    text += character;
    return;
  }
  const auto value = static_cast<unsigned char>(character);
  text += {'%', kDigits[value / 16], kDigits[value % 16]};
}

constexpr char kAlgorithm[] = "AWS4-HMAC-SHA256";
constexpr char kKeyPrefix[] = "AWS4";
constexpr char kService[] = "s3";
constexpr char kScopeEnd[] = "aws4_request";
constexpr char kDateHeader[] = "x-amz-date";
constexpr char kPayloadHashHeader[] = "x-amz-content-sha256";
// What is signed as the path of a request that has none.
constexpr char kRootPath[] = "/";

// The parts of YYYYMMDDTHHMMSSZ: the day, a letter, the time of the day and
// another letter.
constexpr size_t kDaySize = 8;
constexpr size_t kClockSize = 6;
constexpr size_t kTimestampSize = kDaySize + 1 + kClockSize + 1;

// Returns whether the text has only digits.
bool IsDigits(std::string_view text) {
  return std::ranges::all_of(text, [](char character) {
    return character >= '0' && character <= '9';
  });
}

// Returns whether the text looks like YYYYMMDDTHHMMSSZ.
bool IsTimestamp(std::string_view text) {
  return text.size() == kTimestampSize && text[kDaySize] == 'T' &&
         text.back() == 'Z' && IsDigits(text.substr(0, kDaySize)) &&
         IsDigits(text.substr(kDaySize + 1, kClockSize));
}

// Returns the value of the header `name`. Throws Error if there is none.
const std::string& RequiredHeader(const StringMap& headers, const char* name) {
  const auto header = headers.find(name);
  if (header == headers.end()) {
    throw Error(std::string("can't sign a request without the header ") + name);
  }
  return header->second;
}

// Returns the value of a header as it is signed: without spaces at its ends,
// and with one space where it has several in a row.
std::string CanonicalValue(std::string_view value) {
  std::string canonical;
  canonical.reserve(value.size());
  for (const char character : value) {
    if (character == ' ' && (canonical.empty() || canonical.back() == ' ')) {
      continue;
    }
    canonical += character;
  }
  if (!canonical.empty() && canonical.back() == ' ') {
    canonical.pop_back();
  }
  return canonical;
}

// Returns the headers as they are signed: "name:value\n" for each, in
// ascending order of the names.
std::string CanonicalHeaders(const StringMap& headers) {
  std::string lines;
  for (const auto& [name, value] : headers) {
    lines += name + ":" + CanonicalValue(value) + "\n";
  }
  return lines;
}

// Returns the names of the headers in ascending order, with ";" between
// them.
std::string SignedHeaders(const StringMap& headers) {
  std::string names;
  for (const auto& header : headers) {
    if (!names.empty()) {
      names += ';';
    }
    names += header.first;
  }
  return names;
}

}  // namespace

std::string UriEncode(std::string_view text) {
  std::string encoded;
  for (const char character : text) {
    AppendEncoded(encoded, character);
  }
  return encoded;
}

std::string UriEncodePath(std::string_view path) {
  std::string encoded;
  for (const char character : path) {
    if (character == '/') {
      encoded += character;
    } else {
      AppendEncoded(encoded, character);
    }
  }
  return encoded;
}

std::string CanonicalQuery(const NamedTexts& query) {
  NamedTexts encoded;
  for (const auto& [name, value] : query) {
    encoded.push_back({UriEncode(name), UriEncode(value)});
  }
  // By name. That isn't the order of "name=value": the name "a" comes before
  // "a-b", but "a=" after "a-b=".
  std::sort(encoded.begin(), encoded.end());
  std::string text;
  for (const auto& [name, value] : encoded) {
    text += (text.empty() ? "" : "&") + name + "=" + value;
  }
  return text;
}

std::string Sha256Hex(const void* data, size_t size) {
  return Hex(Sha256(data, size));
}

Signer::Signer(const S3Config* config) : config_(config) {}

std::string Signer::Authorization(const std::string& method,
                                  const std::string& path,
                                  const std::string& query,
                                  const StringMap& headers) {
  const std::string& timestamp = RequiredHeader(headers, kDateHeader);
  const std::string& payload_hash = RequiredHeader(headers, kPayloadHashHeader);
  if (!IsTimestamp(timestamp)) {
    throw Error("can't sign a request with the x-amz-date '" + timestamp +
                "', it must look like YYYYMMDDTHHMMSSZ");
  }
  UseDay(std::string_view(timestamp).substr(0, kDaySize));

  const std::string signed_headers = SignedHeaders(headers);
  const std::string request =
      method + "\n" + (path.empty() ? kRootPath : path) + "\n" + query + "\n" +
      CanonicalHeaders(headers) + "\n" + signed_headers + "\n" + payload_hash;
  const std::string to_sign = std::string(kAlgorithm) + "\n" + timestamp +
                              "\n" + scope_ + "\n" +
                              Sha256Hex(request.data(), request.size());
  return std::string(kAlgorithm) +
         " Credential=" + config_->credentials.access_key + "/" + scope_ +
         ", SignedHeaders=" + signed_headers +
         ", Signature=" + Hex(HmacSha256(key_, to_sign));
}

void Signer::UseDay(std::string_view day) {
  if (day == day_) {
    return;
  }
  std::string new_day(day);
  const std::string& region = config_->region;
  std::string key =
      HmacSha256(kKeyPrefix + config_->credentials.secret_key, new_day);
  key = HmacSha256(key, region);
  key = HmacSha256(key, kService);
  key = HmacSha256(key, kScopeEnd);
  std::string scope = new_day + "/" + region + "/" + kService + "/" + kScopeEnd;
  // Moving can't fail, so the three always belong to the same day.
  day_ = std::move(new_day);
  scope_ = std::move(scope);
  key_ = std::move(key);
}

}  // namespace verb_s3
