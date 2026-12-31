// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// The servers of the store, and the ways that connections take to them.
#ifndef VERB_S3_ENDPOINT_H_
#define VERB_S3_ENDPOINT_H_

#include <cstddef>
#include <string>
#include <vector>

namespace verb_s3 {

// A server of the store as the user named it in a URL. One host name can
// stand for several servers.
struct Endpoint {
  // As the user wrote it.
  std::string host;
  // The given one, or the usual one of the scheme.
  int port = 0;
  // The scheme is https if this is true, and http if not.
  bool is_https = false;
};

// One way for one connection to reach the store. Whoever holds a path has
// all that it takes, and doesn't have to look up anything elsewhere.
struct Path {
  // What the user gave.
  Endpoint endpoint;
  // What every URL on this path starts with: scheme, host, and the port
  // unless it is the usual one of the scheme. For example
  // "https://store.example.com:9000".
  std::string url_prefix;
  // The value of the Host header: `url_prefix` without the scheme. libcurl
  // sends the header in this form, and this is what gets signed.
  std::string host_header;
  // The IPv4 address of the server that the connection goes to, as text.
  std::string server_address;
  // The IPv4 address of this machine that the connection starts from, as
  // text. Empty means any.
  std::string local_address;
  // Which RDMA NIC of this machine has `local_address`: its index in
  // Session::nics(). 0 until other code fills it in.
  size_t rdma_nic = 0;
};

// Returns the endpoint that the URL names. The URL is "http://host" or
// "https://host", with ":port" or without, and any number of "/" at its end
// is ignored. Throws Error.
Endpoint ParseEndpoint(const std::string& url);

// Returns the IPv4 addresses of the host as text, each of them once and in
// ascending order, so that every run sees the same order. Throws Error.
std::vector<std::string> ResolveIpv4(const std::string& host);

// Returns the path to the server of the endpoint that has the address,
// still without local address and NIC.
Path MakePath(const Endpoint& endpoint, const std::string& server_address);

// Returns all the paths in the order in which connections take them: the
// first of every endpoint, then the second of every endpoint that has one,
// and so on. That spreads connections over the endpoints first.
std::vector<Path> SpreadOverEndpoints(
    const std::vector<std::vector<Path>>& paths_of_endpoints);

// Returns the paths to all servers of the endpoints, in the order of
// SpreadOverEndpoints() and still without local address and NIC.
// `endpoint_urls` is the list of their URLs, with commas between them.
// Throws Error.
std::vector<Path> FindPaths(const std::string& endpoint_urls);

}  // namespace verb_s3

#endif  // VERB_S3_ENDPOINT_H_
