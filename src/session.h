// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
#ifndef VERB_S3_SESSION_H_
#define VERB_S3_SESSION_H_

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "nic.h"
#include "plan.h"
#include "rdma.h"
#include "s3_config.h"

namespace verb_s3 {

// What a session needs to know. None of it has to come from a command line.
struct SessionSettings {
  // The servers, the keys and TLS, for example from LoadS3Config(). The session
  // fills in Path::rdma_nic and Path::local_address.
  S3Config s3;
  // False if every payload moves over TCP. Then the RDMA libraries aren't
  // needed, and NICs only if `nics` names some.
  bool uses_rdma = true;
  // Comma-separated names or addresses. Empty means those that the routes to
  // the server use.
  std::string nics;
  RdmaSettings rdma;
  // The most threads, and the most requests in flight for each of them, in what
  // Session::Plan() returns. 0 leaves the choice to PlanBuffers().
  int threads = 0;
  int concurrency = 0;
  // Keeps the calling thread on the NUMA node of the NICs, see StayCloseTo().
  // That changes which CPUs it may use, and all threads that it starts later.
  // So this is for a program that has the process to itself.
  bool stays_close_to_nics = false;
  // Where the system describes its NICs. Only tests have another one.
  std::string sysfs = "/sys";
};

// What has to be set up before any data can move: the NICs and, unless
// everything goes over TCP, RDMA.
class Session {
 public:
  // Takes these steps, in this order. Throws Error.
  // 1. For RDMA, makes sure that its libraries are there. Without them, there
  //    may be no NIC to find either, and then this is the better message.
  // 2. Chooses the NICs, and gives every path its NIC and its local address.
  // 3. If the settings ask for it, moves the calling thread close to them.
  //    This is before any other thread starts or anything touches a buffer.
  // 4. For RDMA, opens the NICs.
  explicit Session(SessionSettings settings);
  Session(const Session&) = delete;
  Session& operator=(const Session&) = delete;

  const S3Config& s3() const { return settings_.s3; }
  // Empty if TCP was asked for and the route uses no RDMA NIC. Otherwise
  // Path::rdma_nic is an index of this.
  const std::vector<Nic>& nics() const { return nics_; }
  // Returns null for TCP.
  Rdma* rdma() const { return rdma_.get(); }

  // Returns the NICs and the RDMA settings, for the user.
  std::string About() const;
  // Returns the buffers for this many requests of up to this size, within the
  // limits of the settings. Throws Error.
  BufferPlan Plan(uint64_t request_size, uint64_t requests = UINT64_MAX) const;

 private:
  // Fills in nics_, Path::rdma_nic and Path::local_address. Throws Error.
  void ChooseNics();
  // Does the same, but goes on without NICs if TCP doesn't need them.
  void ChooseNicsIfPossible();

  // Only its `s3` changes, in ChooseNics().
  SessionSettings settings_;
  std::vector<Nic> nics_;
  std::unique_ptr<Rdma> rdma_;
};

}  // namespace verb_s3

#endif  // VERB_S3_SESSION_H_
