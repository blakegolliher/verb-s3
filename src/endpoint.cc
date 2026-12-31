// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
#include "endpoint.h"

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "util.h"

namespace verb_s3 {
namespace {

constexpr std::string_view kHttpScheme = "http://";
constexpr std::string_view kHttpsScheme = "https://";
constexpr int kHttpPort = 80;
constexpr int kHttpsPort = 443;
constexpr int kMinPort = 1;
constexpr int kMaxPort = 65535;

// Returns what a URL of the scheme starts with.
std::string_view Scheme(bool is_https) {
  return is_https ? kHttpsScheme : kHttpScheme;
}

// Returns the port that a URL of the scheme means if it names none.
int UsualPort(bool is_https) { return is_https ? kHttpsPort : kHttpPort; }

// Returns whether the name of a host may contain the character.
bool IsHostChar(char character) {
  return (character >= 'a' && character <= 'z') ||
         (character >= 'A' && character <= 'Z') ||
         (character >= '0' && character <= '9') || character == '.' ||
         character == '_' || character == '-';
}

// Returns the endpoint that the URL names, or nothing if the URL breaks a
// rule.
std::optional<Endpoint> TryParseEndpoint(std::string_view url) {
  Endpoint endpoint;
  if (url.starts_with(kHttpsScheme)) {
    endpoint.is_https = true;
  } else if (!url.starts_with(kHttpScheme)) {
    return std::nullopt;
  }
  url.remove_prefix(Scheme(endpoint.is_https).size());
  while (url.ends_with('/')) {
    url.remove_suffix(1);
  }

  const size_t colon = url.find(':');
  const std::string_view host = url.substr(0, colon);
  if (host.empty() || !std::ranges::all_of(host, IsHostChar)) {
    return std::nullopt;
  }
  endpoint.host = host;
  endpoint.port = UsualPort(endpoint.is_https);
  if (colon != std::string_view::npos) {
    const std::optional<int> port =
        ParseInt(url.substr(colon + 1), kMinPort, kMaxPort);
    if (!port) {
      return std::nullopt;
    }
    endpoint.port = *port;
  }
  return endpoint;
}

// Frees a list of addresses that getaddrinfo() returned.
struct AddressListDeleter {
  void operator()(addrinfo* list) const { freeaddrinfo(list); }
};

}  // namespace

Endpoint ParseEndpoint(const std::string& url) {
  const std::optional<Endpoint> endpoint = TryParseEndpoint(url);
  if (!endpoint) {
    throw Error("bad endpoint '" + url +
                "', it must look like http://host:port or https://host:port");
  }
  return *endpoint;
}

std::vector<std::string> ResolveIpv4(const std::string& host) {
  addrinfo hints = {};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  addrinfo* list = nullptr;
  const int code = getaddrinfo(host.c_str(), nullptr, &hints, &list);
  if (code != 0) {
    throw Error("can't find an IPv4 address of " + host + ": " +
                gai_strerror(code));
  }
  const std::unique_ptr<addrinfo, AddressListDeleter> owner(list);

  // A set, because DNS servers rotate their answers and can repeat them.
  std::set<std::string> addresses;
  for (const addrinfo* info = list; info != nullptr; info = info->ai_next) {
    const auto* address = reinterpret_cast<const sockaddr_in*>(info->ai_addr);
    char buffer[INET_ADDRSTRLEN];
    const char* const text =
        inet_ntop(AF_INET, &address->sin_addr, buffer, sizeof(buffer));
    if (text != nullptr) {
      addresses.insert(text);
    }
  }
  return {addresses.begin(), addresses.end()};
}

Path MakePath(const Endpoint& endpoint, const std::string& server_address) {
  Path path;
  path.endpoint = endpoint;
  path.host_header = endpoint.host;
  if (endpoint.port != UsualPort(endpoint.is_https)) {
    path.host_header += ":" + std::to_string(endpoint.port);
  }
  path.url_prefix = std::string(Scheme(endpoint.is_https)) + path.host_header;
  path.server_address = server_address;
  return path;
}

std::vector<Path> SpreadOverEndpoints(
    const std::vector<std::vector<Path>>& paths_of_endpoints) {
  size_t most = 0;
  for (const std::vector<Path>& paths : paths_of_endpoints) {
    most = std::max(most, paths.size());
  }
  std::vector<Path> spread;
  for (size_t turn = 0; turn < most; ++turn) {
    for (const std::vector<Path>& paths : paths_of_endpoints) {
      if (turn < paths.size()) {
        spread.push_back(paths[turn]);
      }
    }
  }
  return spread;
}

std::vector<Path> FindPaths(const std::string& endpoint_urls) {
  // All URLs are checked before the first lookup, so that a mistake in one
  // of them shows at once.
  std::vector<Endpoint> endpoints;
  for (const std::string& url : Split(endpoint_urls, ',')) {
    endpoints.push_back(ParseEndpoint(url));
  }
  std::vector<std::vector<Path>> paths_of_endpoints;
  for (const Endpoint& endpoint : endpoints) {
    std::vector<Path>& paths = paths_of_endpoints.emplace_back();
    for (const std::string& address : ResolveIpv4(endpoint.host)) {
      paths.push_back(MakePath(endpoint, address));
    }
  }
  return SpreadOverEndpoints(paths_of_endpoints);
}

}  // namespace verb_s3
