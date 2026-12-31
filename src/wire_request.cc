// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
#include "wire_request.h"

#include <cstddef>
#include <ctime>
#include <string>
#include <utility>
#include <variant>

#include "endpoint.h"
#include "protocol.h"
#include "s3_config.h"
#include "s3_message.h"
#include "signing.h"
#include "util.h"

namespace verb_s3 {
namespace {

// The most of a body that is hashed for the signature.
constexpr size_t kMaxHashedBytes = kMib;

// Returns the time in the form that x-amz-date needs.
std::string CurrentTime() {
  const std::time_t now = std::time(nullptr);
  std::tm utc = {};
  gmtime_r(&now, &utc);
  char text[sizeof("20261231T235959Z")];
  std::strftime(text, sizeof(text), "%Y%m%dT%H%M%SZ", &utc);
  return text;
}

// Returns the hash of the body, or the text that says that there is none.
// Hashing a large body would make TCP look slower than it is, and RDMA moves
// data that isn't in the body.
std::string ContentHash(const Payload& payload) {
  const auto* const upload = std::get_if<HttpUpload>(&payload);
  const size_t size = upload != nullptr ? upload->size : 0;
  if (std::holds_alternative<RdmaTransfer>(payload) || size > kMaxHashedBytes) {
    return "UNSIGNED-PAYLOAD";
  }
  return Sha256Hex(size == 0 ? "" : upload->data, size);
}

// Returns the headers that the caller asked for. If a name is there more than
// once, its values become a list.
StringMap OwnHeaders(const S3Request& request) {
  StringMap headers;
  for (const auto& [name, value] : request.headers) {
    const auto [header, added] = headers.emplace(ToLower(name), Trim(value));
    if (!added) {
      header->second += "," + Trim(value);
    }
  }
  return headers;
}

}  // namespace

WireRequest SignRequest(const S3Request& request, const S3Config& config,
                        const Path& path, Signer& signer) {
  std::string url_path = "/" + UriEncode(request.bucket);
  if (!request.key.empty()) {
    url_path += "/" + UriEncodePath(request.key);
  }
  const std::string query = CanonicalQuery(request.query);

  StringMap headers = OwnHeaders(request);
  if (HasBody(request)) {
    headers.emplace("content-type", "application/octet-stream");
  }
  headers["host"] = path.host_header;
  headers["x-amz-content-sha256"] = ContentHash(request.payload);
  headers["x-amz-date"] = CurrentTime();
  const std::string& session_token = config.credentials.session_token;
  if (!session_token.empty()) {
    headers["x-amz-security-token"] = session_token;
  }
  if (const auto* const rdma = std::get_if<RdmaTransfer>(&request.payload)) {
    headers[kRdmaTokenHeader] = rdma->token;
  }
  // Last, because it covers all of the others.
  headers["authorization"] =
      signer.Authorization(request.method, url_path, query, headers);

  const std::string url = path.url_prefix + url_path;
  return {.url = query.empty() ? url : url + "?" + query,
          .headers = std::move(headers)};
}

}  // namespace verb_s3
