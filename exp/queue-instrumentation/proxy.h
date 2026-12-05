#pragma once

#include "types.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

// ---------------------------------------------------------------------------
// Logging proxy table with a page-wide thunk table.
//
// The runner returns a proxy object from queue creation instead of the real
// queue object. The proxy owns a page-wide thunk table: one thunk per plausible
// console table entry, every thunk the same logging stub. A recognised entry
// chains to the real method; an unrecognised entry returns a controlled
// failure instead of faulting.
//
// Every thunk records: the table position reached, the raw argument registers,
// the caller's return address, the return value, and the frame counter when
// the process has one. Nothing is decoded at thunk time; decoding happens at
// classification time. The table is never written back to the title.
// ---------------------------------------------------------------------------

namespace v4 {

// Page size for the thunk table: one memory page.
inline constexpr std::size_t kThunkTablePageSize = 4096;

// One thunk entry: same logging stub for every slot. The slot index is the
// only thing that differs per entry.
struct ThunkEntry {
    uint32_t slot_index = 0;   // table position (role is not a position)
    void* real_entry = nullptr; // chained real method, or nullptr if unknown
};

// The proxy object handed out in place of a real command queue.
class QueueProxy {
public:
    explicit QueueProxy(QueueId id, void* real_queue, void* real_table);
    ~QueueProxy();

    QueueId id() const { return queue_id_; }

    // Returns a pointer to the thunk table the title sees as its method table.
    void* thunk_table() const { return thunk_table_.get(); }

    // Log a call at a given slot with raw arguments. Called by every thunk.
    void log_call(uint32_t slot, const std::vector<uint64_t>& args,
                  uintptr_t return_address, uint64_t frame_counter);

    // Access the full call log (thread-safe snapshot).
    struct CallRecord {
        uint32_t slot = 0;
        std::vector<uint64_t> args;
        uintptr_t return_address = 0;
        uint64_t frame_counter = 0;
    };
    std::vector<CallRecord> snapshot() const;

private:
    QueueId queue_id_;
    void* real_queue_;
    void* real_table_;
    // One page of identical thunks, one per plausible slot.
    std::unique_ptr<ThunkEntry[]> thunk_table_;
    mutable std::mutex log_mutex_;
    std::vector<CallRecord> call_log_;
};

} // namespace v4
