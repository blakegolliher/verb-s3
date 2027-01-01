// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
//
// A benchmark with a real engine, against a fake store and a fake NIC.
#include <atomic>
#include <cstddef>
#include <vector>

#include "bench_source.h"
#include "engine.h"
#include "protocol.h"
#include "s3_config.h"
#include "s3_message.h"
#include "support/fake_nic.h"
#include "support/fake_store.h"
#include "support/testing.h"
#include "util.h"

namespace verb_s3 {
namespace {

// Returns a configuration for two requests of up to 1 MiB at the same time.
EngineConfig MakeSmallConfig() {
  EngineConfig config;
  config.buffer_plan.threads = 1;
  config.buffer_plan.concurrency = 2;
  config.buffer_plan.request_size = kMib;
  return config;
}

// A clock that goes on by a millisecond whenever somebody looks at it. So the
// speed of the machine doesn't decide how much fits into a phase.
double CountingNow() {
  static std::atomic<int> calls{0};
  return ++calls * 0.001;
}

// "bench --compare" starts with RDMA. It must not matter which one is first.
TEST(BenchmarksCanMeasureTheTransportsInAnyOrder) {
  for (const Transport first : {Transport::kRdma, Transport::kTcp}) {
    FakeNic nic;
    const FakeStore store(&nic);
    const S3Config config = store.Config();
    Engine engine(&config, MakeSmallConfig(), &nic);
    BenchSource::Setup setup;
    setup.capacity = 4;
    setup.object_size = 4096;
    setup.slot_count = engine.slots();
    setup.clock = CountingNow;
    BenchSource source({.bucket = "bucket", .key = "prefix/"}, setup);
    const Transport second =
        first == Transport::kRdma ? Transport::kTcp : Transport::kRdma;
    size_t logged = 0;
    for (const Transport transport : {first, second}) {
      for (const Direction direction :
           {Direction::kUpload, Direction::kDownload}) {
        engine.SetTransport(transport);
        source.StartPhase(direction, /*warmup_seconds=*/0,
                          /*measured_seconds=*/0.2);
        engine.Run(source);
        const PhaseCounts counts = source.Counts();
        EXPECT(counts.requests > 0);
        EXPECT_EQ(counts.bytes, counts.requests * setup.object_size);

        const std::vector<StoreRequest> log = store.log();
        EXPECT(log.size() >= logged + counts.requests);
        for (; logged < log.size(); ++logged) {
          EXPECT_EQ(log[logged].method,
                    direction == Direction::kUpload ? "PUT" : "GET");
          EXPECT_EQ(log[logged].headers.count("x-amz-rdma-token"),
                    transport == Transport::kRdma ? 1U : 0U);
        }
      }
    }
  }
}

}  // namespace
}  // namespace verb_s3
