// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// Ctrl-C: which signals set the flag, and who looks at it.
#include "interrupt.h"

#include <csignal>

#include "engine.h"
#include "s3_config.h"
#include "source.h"
#include "support/fake_store.h"
#include "support/testing.h"

namespace verb_s3 {
namespace {

// Creates one object without any data.
class EmptyObject : public Source {
 public:
  bool Next(Task& task, char* /*buffer*/) override {
    if (is_started_) {
      return false;
    }
    is_started_ = true;
    task.request.method = "PUT";
    task.request.bucket = "bucket";
    task.request.key = "object";
    return true;
  }

 private:
  bool is_started_ = false;
};

// Another program may have given Ctrl-C a meaning of its own. So an engine ends
// early only for the flag that it got, and never for `interrupted`.
// engine_test.cc is about that flag.
TEST(EngineDoesNotLookAtTheFlagOfTheCommands) {
  const FakeStore store;
  const S3Config config = store.Config();
  interrupted = true;
  EngineConfig engine_config;
  engine_config.buffer_plan.request_size = 1;
  Engine engine(&config, engine_config, /*rdma=*/nullptr);
  EmptyObject source;
  engine.Run(source);
  EXPECT_EQ(store.Count("PUT"), 1U);
  interrupted = false;
}

TEST(ClosedTerminalInterruptsOnlyWithoutNohup) {
  signal(SIGHUP, SIG_IGN);  // As nohup does it.
  InstallSignalHandlers();
  raise(SIGHUP);
  EXPECT(!interrupted);

  signal(SIGHUP, SIG_DFL);
  InstallSignalHandlers();
  raise(SIGHUP);
  EXPECT(interrupted);
  raise(SIGHUP);  // This one must not end the program.
}

}  // namespace
}  // namespace verb_s3
