// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// Where the store is, and as whom to use it.
#ifndef VERB_S3_S3_CONFIG_H_
#define VERB_S3_S3_CONFIG_H_

#include <string>
#include <vector>

#include "endpoint.h"
#include "notes.h"

namespace verb_s3 {

// The keys of one user of the store.
struct Credentials {
  std::string access_key;
  std::string secret_key;
  // Empty unless the keys are temporary.
  std::string session_token;
};

// What a client has to know about the store and about its user.
struct S3Config {
  // In the order in which connections take them. After the last one they
  // start again at the first.
  std::vector<Path> paths;
  std::string region;
  Credentials credentials;
  // The file with the CA certificates to trust. Empty means the default of
  // libcurl.
  std::string ca_file;
  bool accepts_any_certificate = false;
  // Keeps the head of every request and of its response in the S3Response,
  // for whoever shows them. That takes time.
  bool keeps_heads = false;
  // Who gets what the connections and the engine have to say, see notes.h.
  // Null means nobody, also for warnings. It must outlive everything that
  // uses this configuration.
  Notes* notes = nullptr;
};

// Returns the configuration that these command-line options lead to. Each is
// empty if the user didn't give it. What they leave open comes from the
// environment and the files of the AWS CLI, "credentials" and "config". Of
// these, the first one that isn't empty counts:
//
//   profile       --profile, AWS_PROFILE, "default"
//   endpoints     --endpoint, AWS_ENDPOINT_URL_S3, AWS_ENDPOINT_URL,
//                 endpoint_url of the profile in "config"
//   region        --region, AWS_REGION, AWS_DEFAULT_REGION, region of the
//                 profile in "config", "us-east-1"
//   keys          AWS_ACCESS_KEY_ID and AWS_SECRET_ACCESS_KEY, but only without
//                 --profile, because whoever names a profile wants its keys;
//                 the profile in "credentials"
//   certificates  AWS_CA_BUNDLE, SSL_CERT_FILE, those of the system
//   "credentials" AWS_SHARED_CREDENTIALS_FILE, ~/.aws/credentials
//   "config"      AWS_CONFIG_FILE, ~/.aws/config
//
// A session token comes with its keys, from the same place.
// `accepts_any_certificate`, `keeps_heads` and `notes` are left for the caller,
// and Path::local_address and Path::rdma_nic for the Session. Looks up the
// addresses of the servers. Throws Error if there are no endpoints or keys.
S3Config LoadS3Config(const std::string& endpoints,
                      const std::string& profile_option,
                      const std::string& region);

}  // namespace verb_s3

#endif  // VERB_S3_S3_CONFIG_H_
