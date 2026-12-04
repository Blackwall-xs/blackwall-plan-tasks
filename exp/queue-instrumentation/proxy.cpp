#include "proxy.h"

#include <cstring>

namespace v4 {

QueueProxy::QueueProxy(QueueId id, void* real_queue, void* real_table)
    : queue_id_(id)
    , real_queue_(real_queue)
    , real_table_(real_table)
{
    // Allocate one page of thunk entries, every slot holding the same logging
    // thunk. The slot index is the table position; role is assigned later by
    // classification, never assumed from position.
    const std::size_t kSlots = kThunkTablePageSize / sizeof(ThunkEntry);
    thunk_table_ = std::make_unique<ThunkEntry[]>(kSlots);
    for (std::size_t i = 0; i < kSlots; ++i) {
        thunk_table_[i].slot_index = static_cast<uint32_t>(i);
        thunk_table_[i].real_entry = real_table_; // chain to real by default
    }
}

QueueProxy::~QueueProxy() = default;

void QueueProxy::log_call(uint32_t slot, const std::vector<uint64_t>& args,
                          uintptr_t return_address, uint64_t frame_counter)
{
    CallRecord record;
    record.slot = slot;
    record.args = args;
    record.return_address = return_address;
    record.frame_counter = frame_counter;

    std::lock_guard<std::mutex> lock(log_mutex_);
    call_log_.push_back(std::move(record));
}

std::vector<QueueProxy::CallRecord> QueueProxy::snapshot() const
{
    std::lock_guard<std::mutex> lock(log_mutex_);
    return call_log_;
}

} // namespace v4
