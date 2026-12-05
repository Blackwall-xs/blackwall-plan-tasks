#pragma once

#include "types.h"

#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Metrics recorded per present: plane count, presenting queue identity, frame
// token correlation. Also tracks signal/wait counts per frame token so the
// correlation can be checked.
// ---------------------------------------------------------------------------

namespace v4 {

// One frame's metrics, keyed by frame token.
struct FrameMetrics {
    FrameToken token;
    QueueId presenting_queue;
    uint32_t plane_count = 0;
    uint32_t signal_count = 0;
    uint32_t wait_count = 0;
    uint32_t execute_count = 0;
    bool present_seen = false;
    bool signal_seen = false;
    bool wait_seen = false;
};

// Aggregated metrics across all frames.
struct AggregatedMetrics {
    uint64_t total_presents = 0;
    uint64_t total_signals = 0;
    uint64_t total_waits = 0;
    uint64_t total_execute_command_lists = 0;
    uint64_t total_planes_across_presents = 0;
    uint64_t frames_with_full_correlation = 0; // present + signal + wait seen
    uint64_t frames_with_partial_correlation = 0;
    std::map<QueueId, uint64_t> presents_per_queue;
};

class Metrics {
public:
    Metrics() = default;

    // Record a present. Thread-safe.
    void record_present(QueueId queue, FrameToken token, uint32_t plane_count);

    // Record a signal for a frame token.
    void record_signal(FrameToken token);

    // Record a wait for a frame token.
    void record_wait(FrameToken token);

    // Record an ExecuteCommandLists call for a frame token.
    void record_execute(FrameToken token);

    // Snapshot of per-frame metrics.
    std::vector<FrameMetrics> frame_snapshot() const;

    // Aggregated metrics.
    AggregatedMetrics aggregate() const;

    // Correlation report: for each frame token with a present, whether a
    // matching signal and wait were also seen.
    struct CorrelationEntry {
        FrameToken token;
        bool has_present = false;
        bool has_signal = false;
        bool has_wait = false;
        bool fully_correlated() const {
            return has_present && has_signal && has_wait;
        }
    };
    std::vector<CorrelationEntry> correlation_report() const;

private:
    mutable std::mutex mutex_;
    std::map<FrameToken, FrameMetrics> frames_;
    AggregatedMetrics aggregated_;
};

} // namespace v4
