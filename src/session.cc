// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
#include "session.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "memory_limits.h"
#include "nic.h"
#include "numa.h"
#include "plan.h"
#include "rdma.h"
#include "route.h"
#include "s3_config.h"
#include "util.h"

namespace verb_s3 {
namespace {

// Returns the number for the user.
std::string TextOf(const std::optional<int>& number) {
  return number ? std::to_string(*number) : "unknown";
}

}  // namespace

Session::Session(SessionSettings settings) : settings_(std::move(settings)) {
  if (settings_.uses_rdma) {
    RequireRdmaLibraries();
  }
  ChooseNicsIfPossible();
  if (settings_.stays_close_to_nics) {
    StayCloseTo(nics_, settings_.sysfs);
  }
  if (settings_.uses_rdma) {
    rdma_ = OpenRdma(nics_, settings_.rdma);
  }
}

void Session::ChooseNicsIfPossible() {
  try {
    ChooseNics();
  } catch (const Error&) {
    if (settings_.uses_rdma || !settings_.nics.empty()) {
      throw;
    }
    // TCP works without them. Only the counters and the NUMA node stay unknown.
  }
}

void Session::ChooseNics() {
  S3Config& s3 = settings_.s3;
  const std::vector<Nic> available = RoceNics(settings_.sysfs);
  if (settings_.nics.empty()) {
    Routes routes = FollowRoutes(s3.paths, available, LocalAddressFor);
    nics_ = std::move(routes.nics);
    s3.paths = std::move(routes.paths);
  } else {
    nics_ = NicsNamed(settings_.nics, available);
    s3.paths = PathsThrough(nics_, s3.paths);
  }
  for (Nic& nic : nics_) {
    nic = WithDetails(nic, settings_.sysfs);
  }
}

std::string Session::About() const {
  std::string text;
  for (size_t i = 0; i < nics_.size(); ++i) {
    const Nic& nic = nics_[i];
    text += StrFormat("NIC: %s port %d (%s, %s), %s, ", nic.ibdev.c_str(),
                      nic.port, nic.netdev.c_str(), nic.ipv4.c_str(),
                      nic.rate.empty() ? "unknown rate" : nic.rate.c_str());
    if (rdma_) {
      text += StrFormat("RDMA MTU %d, ", rdma_->Mtu(i));
    }
    text += "Ethernet MTU " + TextOf(nic.ethernet_mtu) + ", GID index " +
            std::to_string(nic.gid_index) + ", NUMA node " +
            TextOf(nic.numa_node) + "\n";
  }
  if (rdma_) {
    text += "RDMA: " + rdma_->Describe() + "\n";
  }
  return text;
}

BufferPlan Session::Plan(uint64_t request_size, uint64_t requests) const {
  BufferDemand demand;
  demand.request_size = request_size;
  demand.requests = requests;
  demand.threads = settings_.threads;
  demand.concurrency = settings_.concurrency;
  demand.registrations = rdma_ ? nics_.size() : 0;
  return PlanBuffers(demand, CurrentMemoryLimits());
}

}  // namespace verb_s3
