// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// What sync cleans up when libcurl fails in the middle of it.
#include <atomic>
#include <cstddef>
#include <string>
#include <thread>

#include "options.h"
#include "protocol.h"
#include "support/failures.h"
#include "support/fake_home.h"
#include "support/fake_store.h"
#include "support/testing.h"
#include "sync.h"

namespace verb_s3 {
namespace {

// If one unfinished upload can't be aborted, the others still have to go.
TEST(OneFailureDoesNotKeepOtherUploadsFromBeingAborted) {
  constexpr size_t kPart = 4096;
  const FakeHome home;
  home.SetKeys();
  std::atomic<bool> has_a = false;
  std::atomic<bool> has_b = false;
  std::atomic<bool> is_aborting = false;
  FakeStore store(/*nic=*/nullptr, ExemptThread);
  store.set_faults([&](const StoreRequest& request) {
    Fault fault;
    if (request.method == "PUT") {
      (request.key == "a" ? has_a : has_b) = true;
      if (request.query.at("partNumber") == "2") {
        // By then, both files have a multipart upload.
        while (!has_a || !has_b) {
          std::this_thread::yield();
        }
        fault.apply = false;
        fault.reply = EmptyReply(403);
      }
    } else if (request.method == "DELETE" && !is_aborting.exchange(true)) {
      // The next request of the client is to look what is left of this upload.
      FailNth(FailingFunction::kAppendHeader, 1);
    }
    return fault;
  });
  home.directory().Write("files/a", std::string(2 * kPart, 'a'));
  home.directory().Write("files/b", std::string(2 * kPart, 'b'));

  Options options;
  options.arguments = {home.directory().PathOf("files"), "s3://bucket"};
  options.endpoints = "http://127.0.0.1:" + std::to_string(store.port());
  options.transport = Transport::kTcp;
  options.threads = 1;
  options.concurrency = 4;
  options.part_size = kPart;
  EXPECT_ERROR(RunSync(options), "HTTP 403");
  EXPECT(CallCount() > 0);
  StopFailing();
  EXPECT_EQ(store.open_uploads(), 0U);
}

}  // namespace
}  // namespace verb_s3
