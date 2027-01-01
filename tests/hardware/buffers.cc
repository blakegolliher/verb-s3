// SPDX-License-Identifier: BSD-3-Clause
// Copyright (C) 2027 Blake Golliher (github.com/blakegolliher)
#include "hardware/buffers.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include "answer.h"
#include "endpoint.h"
#include "engine.h"
#include "hardware/hardware_tests.h"
#include "hardware/owned_objects.h"
#include "interrupt.h"
#include "nic.h"
#include "program_buffer.h"
#include "protocol.h"
#include "rdma.h"
#include "run_stats.h"
#include "s3_connection.h"
#include "s3_message.h"
#include "source.h"
#include "util.h"

namespace verb_s3 {
namespace {

constexpr size_t kPage = 4096;
constexpr char kUntouched = 0x5a;

// A buffer of the program and one of the engine for every request, and for a
// moment one more registration of a page, see BreakableBuffer.
constexpr size_t kRegistrationsPerBuffer = 2;

// Returns the HTTP method that moves data in this direction.
const char* MethodOf(Direction direction) {
  return direction == Direction::kUpload ? "PUT" : "GET";
}

// Returns the token that a request carries, or an empty string.
std::string TokenOf(const S3Request& request) {
  const auto* const rdma = std::get_if<RdmaTransfer>(&request.payload);
  return rdma == nullptr ? "" : rdma->token;
}

// Returns true if the token describes memory that starts where the buffer does.
bool Names(const std::string& token, const ProgramBuffer& buffer) {
  const std::optional<TokenInfo> info = ParseToken(token);
  return info && info->address == reinterpret_cast<uintptr_t>(buffer.data());
}

// Returns the index of the NIC through which a server uses the token, or the
// number of NICs if it is none of them.
size_t NicOf(const std::string& token, const std::vector<Nic>& nics) {
  const std::optional<TokenInfo> info = ParseToken(token);
  for (size_t i = 0; info && i < nics.size(); ++i) {
    if (info->gid == GidOf(nics[i].ipv4)) {
      return i;
    }
  }
  return nics.size();
}

// Decides which tokens are bad, and knows those that were. Any thread can call
// the functions.
class Faults {
 public:
  Faults() = default;
  Faults(const Faults&) = delete;
  Faults& operator=(const Faults&) = delete;

  // Makes the next token for the buffer that starts here a bad one.
  void Arm(const char* memory) {
    const std::lock_guard lock(mutex_);
    armed_.insert(memory);
  }

  // Returns true if the next token for this buffer has to be bad. The one after
  // it is good again.
  bool Take(const char* memory) {
    const std::lock_guard lock(mutex_);
    return armed_.erase(memory) > 0;
  }

  // Notes a bad token, which a server uses through the NIC with this index.
  void Note(const std::string& token, size_t nic_index) {
    const std::lock_guard lock(mutex_);
    bad_.insert(token);
    nics_.insert(nic_index);
  }

  bool IsBad(const std::string& token) const {
    const std::lock_guard lock(mutex_);
    return bad_.contains(token);
  }

  // Returns how many bad tokens there were.
  size_t count() const {
    const std::lock_guard lock(mutex_);
    return bad_.size();
  }

  // Returns through how many NICs they went.
  size_t nic_count() const {
    const std::lock_guard lock(mutex_);
    return nics_.size();
  }

 private:
  // Guards everything below.
  mutable std::mutex mutex_;
  std::set<const char*> armed_;
  std::set<std::string> bad_;
  std::set<size_t> nics_;
};

// A registered buffer that gives out a bad token when it is told to: one that
// claims the payload, but names a registration that has ended.
class BreakableBuffer : public RdmaBuffer {
 public:
  // The first two must outlive this.
  BreakableBuffer(Rdma* real, Faults* faults, char* memory, uint64_t size,
                  size_t nic_count)
      : faults_(*faults),
        memory_(memory),
        good_(real->RegisterBuffer(memory, size)) {
    const std::unique_ptr<RdmaBuffer> ended =
        real->RegisterBuffer(memory, kPage);
    for (size_t nic = 0; nic < nic_count; ++nic) {
      ended_.push_back(ended->Token(/*offset=*/0, kPage, nic));
    }
  }
  BreakableBuffer(const BreakableBuffer&) = delete;
  BreakableBuffer& operator=(const BreakableBuffer&) = delete;

  void Revoke() override { good_->Revoke(); }

  std::string Token(uint64_t offset, uint64_t size,
                    size_t nic_index) const override {
    if (!faults_.Take(memory_)) {
      return good_->Token(offset, size, nic_index);
    }
    TokenInfo claim = ParseToken(ended_.at(nic_index)).value();
    claim.size = static_cast<uint32_t>(size);
    const std::string token = FormatToken(claim);
    faults_.Note(token, nic_index);
    return token;
  }

 private:
  Faults& faults_;
  const char* const memory_;
  std::unique_ptr<RdmaBuffer> good_;
  // Tokens of the registration that has ended, by NIC.
  std::vector<std::string> ended_;
};

// The real NICs, with buffers whose tokens are bad when the test says so.
class BreakableRdma : public Rdma {
 public:
  // The first two must outlive this.
  BreakableRdma(Rdma* real, Faults* faults, size_t nic_count)
      : real_(*real), faults_(*faults), nic_count_(nic_count) {}

  std::unique_ptr<RdmaBuffer> RegisterBuffer(void* data,
                                             uint64_t size) override {
    return std::make_unique<BreakableBuffer>(
        &real_, &faults_, static_cast<char*>(data), size, nic_count_);
  }
  int Mtu(size_t nic_index) const override { return real_.Mtu(nic_index); }
  std::string Describe() const override {
    return "breakable " + real_.Describe();
  }

 private:
  Rdma& real_;
  Faults& faults_;
  const size_t nic_count_;
};

// What a run found.
struct RunResult {
  // Requests that the engine accepted.
  size_t accepted = 0;
  // Those with a good token that named the buffer of their task.
  size_t straight = 0;
  // Those with a bad token.
  size_t unnoticed = 0;
  // Those that ended with other data than their object has, or elsewhere than
  // in the buffer of their task.
  size_t wrong = 0;
  // Tasks for which the engine already had a buffer of its own.
  size_t engine_buffers = 0;
};

// Moves every object once in each run. Every task gets one of the buffers of
// the program, which go from task to task.
class PoolSource : public Source {
 public:
  // The first three and the buffers must outlive this.
  PoolSource(OwnedObjects* owned, const Faults* faults,
             const std::vector<Nic>* nics, const BuffersSettings& settings,
             const std::vector<ProgramBuffer*>& buffers)
      : owned_(*owned),
        faults_(*faults),
        nics_(*nics),
        settings_(settings),
        data_(settings.object_size + sizeof(uint64_t) * 2 * settings.objects),
        free_(buffers),
        payloads_(nics->size()) {
    FillRandom(data_.data(), data_.size());
    for (const ProgramBuffer* buffer : buffers) {
      kept_[buffer];
    }
  }

  // Has to be called before each run. The objects have other contents in
  // version 1 than in version 0.
  void Start(Direction direction, size_t version) {
    const std::lock_guard lock(mutex_);
    direction_ = direction;
    version_ = version;
    next_ = 0;
    result_ = RunResult();
  }

  bool UsesBuffers() const override { return false; }

  bool Next(Task& task, char* buffer) override {
    const std::lock_guard lock(mutex_);
    if (next_ == settings_.objects) {
      return false;
    }
    if (free_.empty()) {
      throw Error("there is a buffer for every request, but none is free");
    }
    result_.engine_buffers += buffer != nullptr ? 1U : 0U;
    task.request.method = MethodOf(direction_);
    task.request.bucket = owned_.bucket();
    task.request.key = owned_.Claim(std::to_string(next_));
    task.direction = direction_;
    task.size = settings_.object_size;
    task.item = next_++;
    task.buffer = free_.back();
    free_.pop_back();
    return true;
  }

  bool NeedsFill(const Task& /*task*/) const override { return true; }

  // An upload sends what the program wrote into its buffer. A download must not
  // find its object there already.
  void Fill(Task& task, char* buffer, S3Connection& /*control*/) override {
    if (buffer != task.buffer->data()) {
      throw Error("Fill() got other memory than the buffer of the task");
    }
    if (task.direction == Direction::kUpload) {
      std::memcpy(buffer, ContentsOf(task), task.size);
    } else {
      std::memset(buffer, kUntouched, task.size);
    }
  }

  FinishAction Finish(Task& task, const S3Response& /*response*/,
                      char* buffer) override {
    const std::string token = TokenOf(task.request);
    const bool is_bad = faults_.IsBad(token);
    const bool is_straight = !is_bad && Names(token, *task.buffer);
    const bool is_right =
        buffer == task.buffer->data() &&
        (task.direction == Direction::kUpload ||
         std::memcmp(buffer, ContentsOf(task), task.size) == 0);
    const size_t nic = NicOf(token, nics_);
    const std::lock_guard lock(mutex_);
    ++result_.accepted;
    result_.straight += is_straight ? 1U : 0U;
    result_.unnoticed += is_bad ? 1U : 0U;
    result_.wrong += is_right ? 0U : 1U;
    Kept& kept = kept_.at(task.buffer);
    kept.contents = ContentsOf(task);
    if (is_straight) {
      kept.token = token;
    }
    if (is_straight && nic < payloads_.size()) {
      ++payloads_[nic];
    }
    free_.push_back(task.buffer);
    return FinishAction::kComplete;
  }

  RunResult result() const {
    const std::lock_guard lock(mutex_);
    return result_;
  }

  // Returns the latest good token that named this buffer, or an empty string.
  std::string TokenFor(const ProgramBuffer* buffer) const {
    const std::lock_guard lock(mutex_);
    return kept_.at(buffer).token;
  }

  // Returns true if the buffer has what its last task moved.
  bool HoldsItsObject(const ProgramBuffer* buffer) const {
    const std::lock_guard lock(mutex_);
    const char* const contents = kept_.at(buffer).contents;
    return contents != nullptr &&
           std::memcmp(buffer->data(), contents, settings_.object_size) == 0;
  }

  // Returns true if payloads went straight to or from a buffer through every
  // NIC.
  bool UsedEveryNic() const {
    const std::lock_guard lock(mutex_);
    size_t used = 0;
    for (const size_t payloads : payloads_) {
      used += payloads > 0 ? 1U : 0U;
    }
    return used == payloads_.size();
  }

  // Returns how many did so through each NIC, for the user.
  std::string NicText() const {
    const std::lock_guard lock(mutex_);
    std::string text;
    for (size_t i = 0; i < payloads_.size(); ++i) {
      text += StrFormat("%s%s %zu", i == 0 ? "" : ", ", nics_[i].ibdev.c_str(),
                        payloads_[i]);
    }
    return text;
  }

 private:
  // What the source knows about a buffer.
  struct Kept {
    // The latest good token that named it, or empty.
    std::string token;
    // What its last task moved, or null.
    const char* contents = nullptr;
  };

  // Returns the data of the object of a task. It differs from that of all
  // others, and from its own in the other version.
  const char* ContentsOf(const Task& task) const {
    const size_t number = version_ * settings_.objects + task.item;
    return &data_[sizeof(uint64_t) * number];
  }

  OwnedObjects& owned_;
  const Faults& faults_;
  const std::vector<Nic>& nics_;
  const BuffersSettings settings_;
  std::vector<char> data_;
  // Only Start() changes these two, and no run goes on then.
  Direction direction_ = Direction::kUpload;
  size_t version_ = 0;

  // Guards everything below.
  mutable std::mutex mutex_;
  // The buffers that no task has.
  std::vector<ProgramBuffer*> free_;
  std::map<const ProgramBuffer*, Kept> kept_;
  // How many payloads went straight to or from a buffer, by NIC.
  std::vector<size_t> payloads_;
  size_t next_ = 0;
  RunResult result_;
};

// Returns a configuration for an engine that makes a buffer only when a task
// needs one. Throws Error.
EngineConfig ConfigFor(const TestTarget& target,
                       const BuffersSettings& settings) {
  EngineConfig config =
      MakeEngineConfig(target, settings.threads, settings.requests_per_thread,
                       settings.object_size, kRegistrationsPerBuffer);
  config.allocates_all_buffers = false;
  return config;
}

// Returns `count` registered buffers of this size. Throws Error.
std::vector<std::unique_ptr<ProgramBuffer>> MakeBuffers(size_t count,
                                                        size_t size,
                                                        Rdma* rdma) {
  std::vector<std::unique_ptr<ProgramBuffer>> buffers;
  buffers.reserve(count);
  for (size_t i = 0; i < count; ++i) {
    buffers.push_back(std::make_unique<ProgramBuffer>(size, rdma));
  }
  return buffers;
}

std::vector<ProgramBuffer*> PointersTo(
    const std::vector<std::unique_ptr<ProgramBuffer>>& buffers) {
  std::vector<ProgramBuffer*> pointers;
  pointers.reserve(buffers.size());
  for (const std::unique_ptr<ProgramBuffer>& buffer : buffers) {
    pointers.push_back(buffer.get());
  }
  return pointers;
}

// What became of a token that was good before its buffer had a failed request.
struct LateAccess {
  // The server used the token for a download.
  bool tried_download = false;
  // The buffer isn't as it was before that.
  bool has_changed = false;
  // The server used the token for an upload, which failed.
  bool failed_upload = false;
  // The answers, for the user.
  std::string answers;
};

// The test, with one engine for all of its runs.
class BuffersTest {
 public:
  // The first and the last must outlive this. Throws Error.
  BuffersTest(const TestTarget* target, const BuffersSettings& settings,
              OwnedObjects* owned)
      : target_(*target),
        settings_(settings),
        owned_(*owned),
        rdma_(target->rdma, &faults_, target->nics->size()),
        engine_(target->s3, ConfigFor(*target, settings), &rdma_),
        buffers_(MakeBuffers(engine_.slots(), settings.object_size, &rdma_)),
        source_(owned, &faults_, target->nics, settings, PointersTo(buffers_)) {
  }
  BuffersTest(const BuffersTest&) = delete;
  BuffersTest& operator=(const BuffersTest&) = delete;

  // Returns true if everything passed. Throws Error, or Interrupted.
  bool Run();

 private:
  // Moves every object once. Throws Error unless the engine accepted all.
  RunResult MoveAll(Direction direction, size_t version);
  // Sends a request on a connection of its own, through the NIC that the token
  // names. Throws Error if the request can't be started.
  S3Response Send(Direction direction, const std::string& key,
                  const std::string& token) const;
  // Lets servers use the token that was good for this buffer.
  LateAccess UseOldToken(const ProgramBuffer& buffer,
                         const std::string& object) const;

  // Prints the result of a step, and counts it if it failed.
  void Check(bool passed, const char* step, const std::string& detail);
  // Does that for something that has to be true for all of `total`.
  void CheckAll(size_t count, size_t total, const char* step) {
    Check(count == total, step, StrFormat("%zu of %zu", count, total));
  }
  // And for something that must not be true for any.
  void CheckNone(size_t count, const char* step) {
    Check(count == 0, step, std::to_string(count));
  }
  // Returns how many buffers are still registered.
  size_t CountRegistered() const;
  // Returns how many have what their last task moved.
  size_t CountHolding() const;

  // ---- The steps of Run(). All throw Error if they can't be done. ----

  // Uploads and downloads with buffers that nothing happened to.
  void CheckStraightPayloads();
  // Gives every buffer one request whose RDMA operation fails.
  void BreakEveryBuffer();
  // Lets servers use the tokens that were good before that.
  void UseOldTokens();
  // Uploads and downloads again, with other contents.
  void CheckCopiedPayloads();

  const TestTarget& target_;
  const BuffersSettings settings_;
  OwnedObjects& owned_;
  Faults faults_;
  BreakableRdma rdma_;
  Engine engine_;
  std::vector<std::unique_ptr<ProgramBuffer>> buffers_;
  PoolSource source_;
  int failures_ = 0;
};

bool BuffersTest::Run() {
  if (settings_.objects < buffers_.size()) {
    throw Error("fewer objects than buffers, so not every buffer gets a task");
  }
  engine_.OpenConnections(target_.parent.bucket);
  CheckStraightPayloads();
  BreakEveryBuffer();
  UseOldTokens();
  CheckCopiedPayloads();
  return failures_ == 0;
}

RunResult BuffersTest::MoveAll(Direction direction, size_t version) {
  ThrowIfInterrupted();
  source_.Start(direction, version);
  std::fputs(RetryText(engine_.Run(source_).retries).c_str(), stdout);
  const RunResult result = source_.result();
  if (result.accepted != settings_.objects) {
    throw Error(StrFormat("only %zu of %zu objects were moved", result.accepted,
                          settings_.objects));
  }
  return result;
}

S3Response BuffersTest::Send(Direction direction, const std::string& key,
                             const std::string& token) const {
  const size_t nic = NicOf(token, *target_.nics);
  const std::vector<Path>& paths = target_.s3->paths;
  size_t path_index = 0;
  while (path_index < paths.size() && paths[path_index].rdma_nic != nic) {
    ++path_index;
  }
  if (path_index == paths.size()) {
    throw Error("no path leads through the NIC of an old token");
  }
  S3Request request;
  request.method = MethodOf(direction);
  request.bucket = owned_.bucket();
  request.key = key;
  request.payload = RdmaTransfer{token, settings_.object_size};
  return S3Connection(target_.s3, path_index).Run(request);
}

LateAccess BuffersTest::UseOldToken(const ProgramBuffer& buffer,
                                    const std::string& object) const {
  const size_t size = settings_.object_size;
  const std::string token = source_.TokenFor(&buffer);
  if (token.empty()) {
    throw Error("a buffer never had a good token");
  }
  std::memset(buffer.data(), kUntouched, size);
  double start = Now();
  const S3Response download = Send(Direction::kDownload, object, token);
  LateAccess access;
  access.answers = DescribeAnswer(download, Now() - start);
  access.tried_download = TriedRdma(download);
  for (size_t i = 0; i < size; ++i) {
    access.has_changed = access.has_changed || buffer.data()[i] != kUntouched;
  }
  start = Now();
  const S3Response upload =
      Send(Direction::kUpload, owned_.Claim("failed-upload"), token);
  access.answers += "; " + DescribeAnswer(upload, Now() - start);
  access.failed_upload = TriedRdma(upload) &&
                         !RdmaProblem(upload, Direction::kUpload, size).empty();
  return access;
}

void BuffersTest::Check(bool passed, const char* step,
                        const std::string& detail) {
  std::printf("  %s  %s %s\n", passed ? "ok  " : "FAIL", step, detail.c_str());
  if (!passed) {
    ++failures_;
  }
}

size_t BuffersTest::CountRegistered() const {
  size_t count = 0;
  for (const std::unique_ptr<ProgramBuffer>& buffer : buffers_) {
    count += buffer->AllowsRdma() ? 1U : 0U;
  }
  return count;
}

size_t BuffersTest::CountHolding() const {
  size_t count = 0;
  for (const std::unique_ptr<ProgramBuffer>& buffer : buffers_) {
    count += source_.HoldsItsObject(buffer.get()) ? 1U : 0U;
  }
  return count;
}

void BuffersTest::CheckStraightPayloads() {
  std::printf("%zu objects of %s, with %zu buffers that the program keeps\n",
              settings_.objects, HumanBytes(settings_.object_size).c_str(),
              buffers_.size());
  const RunResult upload = MoveAll(Direction::kUpload, /*version=*/0);
  const RunResult download = MoveAll(Direction::kDownload, /*version=*/0);
  CheckAll(upload.straight + download.straight, 2 * settings_.objects,
           "requests whose token named the memory of the program:");
  CheckNone(upload.engine_buffers + download.engine_buffers,
            "tasks for which the engine had a buffer of its own:");
  CheckNone(upload.wrong + download.wrong, "wrong objects:");
  CheckAll(CountRegistered(), buffers_.size(),
           "buffers that are still registered:");
  CheckAll(CountHolding(), buffers_.size(),
           "buffers that still hold their last object:");
  Check(source_.UsedEveryNic(),
        "such payloads through each NIC:", source_.NicText());
}

void BuffersTest::BreakEveryBuffer() {
  std::puts("the same downloads, with one bad token for every buffer");
  for (const std::unique_ptr<ProgramBuffer>& buffer : buffers_) {
    faults_.Arm(buffer->data());
  }
  const RunResult download = MoveAll(Direction::kDownload, /*version=*/0);
  CheckAll(faults_.count(), buffers_.size(),
           "buffers that had a request with a bad token:");
  CheckAll(faults_.nic_count(), target_.nics->size(),
           "NICs that such tokens went through:");
  CheckNone(download.unnoticed,
            "requests with a bad token that passed for a success:");
  CheckNone(CountRegistered(), "buffers that are still registered:");
  CheckNone(download.straight,
            "requests whose token named the memory of the program:");
  CheckNone(download.wrong, "wrong objects:");
  CheckAll(CountHolding(), buffers_.size(),
           "buffers that still hold their last object:");
}

void BuffersTest::UseOldTokens() {
  std::puts("the tokens that were good before, used once more");
  const std::string object = owned_.Claim("0");
  size_t downloads = 0;
  size_t changed = 0;
  size_t failed_uploads = 0;
  for (const std::unique_ptr<ProgramBuffer>& buffer : buffers_) {
    ThrowIfInterrupted();
    const LateAccess access = UseOldToken(*buffer, object);
    if (buffer == buffers_.front()) {
      std::printf("  note  the first answers: %s\n", access.answers.c_str());
    }
    downloads += access.tried_download ? 1U : 0U;
    changed += access.has_changed ? 1U : 0U;
    failed_uploads += access.failed_upload ? 1U : 0U;
  }
  CheckAll(downloads, buffers_.size(),
           "tokens that a server tried to download with:");
  CheckNone(changed, "buffers that changed:");
  CheckAll(failed_uploads, buffers_.size(),
           "tokens that a server tried to upload with, and failed:");
}

void BuffersTest::CheckCopiedPayloads() {
  std::puts("new contents, with the buffers that are not registered any more");
  const RunResult upload = MoveAll(Direction::kUpload, /*version=*/1);
  const RunResult download = MoveAll(Direction::kDownload, /*version=*/1);
  CheckNone(upload.straight + download.straight,
            "requests whose token named the memory of the program:");
  CheckNone(upload.wrong + download.wrong, "wrong objects:");
  CheckAll(CountHolding(), buffers_.size(),
           "buffers that still hold their last object:");
}

}  // namespace

bool RunBuffersTest(const TestTarget& target, const BuffersSettings& settings) {
  OwnedObjects owned(target.s3, target.parent, "buffers");
  BuffersTest test(&target, settings, &owned);
  return RunAndDelete(owned, [&] { return test.Run(); });
}

}  // namespace verb_s3
