#include "metrics.h"

#include <algorithm>

namespace v4 {

void Metrics::record_present(QueueId queue, FrameToken token,
                             uint32_t plane_count) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& fm = frames_[token];
    fm.token = token;
    fm.presenting_queue = queue;
    fm.plane_count = plane_count;
    fm.present_seen = true;

    aggregated_.total_presents++;
    aggregated_.total_planes_across_presents += plane_count;
    aggregated_.presents_per_queue[queue]++;
}

void Metrics::record_signal(FrameToken token) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& fm = frames_[token];
    fm.token = token;
    fm.signal_count++;
    fm.signal_seen = true;

    aggregated_.total_signals++;
}

void Metrics::record_wait(FrameToken token) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& fm = frames_[token];
    fm.token = token;
    fm.wait_count++;
    fm.wait_seen = true;

    aggregated_.total_waits++;
}

void Metrics::record_execute(FrameToken token) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto& fm = frames_[token];
    fm.token = token;
    fm.execute_count++;
    aggregated_.total_execute_command_lists++;
}

std::vector<FrameMetrics> Metrics::frame_snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<FrameMetrics> out;
    out.reserve(frames_.size());
    for (const auto& [_, fm] : frames_) {
        out.push_back(fm);
    }
    return out;
}

AggregatedMetrics Metrics::aggregate() const {
    std::lock_guard<std::mutex> lock(mutex_);

    AggregatedMetrics agg = aggregated_;
    uint64_t full = 0, partial = 0;
    for (const auto& [_, fm] : frames_) {
        bool has_pres = fm.present_seen;
        bool has_sig = fm.signal_seen;
        bool has_wait = fm.wait_seen;
        if (has_pres && has_sig && has_wait) {
            ++full;
        } else if (has_pres || has_sig || has_wait) {
            ++partial;
        }
    }
    agg.frames_with_full_correlation = full;
    agg.frames_with_partial_correlation = partial;
    return agg;
}

std::vector<Metrics::CorrelationEntry> Metrics::correlation_report() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<CorrelationEntry> out;
    out.reserve(frames_.size());
    for (const auto& [_, fm] : frames_) {
        CorrelationEntry e;
        e.token = fm.token;
        e.has_present = fm.present_seen;
        e.has_signal = fm.signal_seen;
        e.has_wait = fm.wait_seen;
        out.push_back(e);
    }
    return out;
}

} // namespace v4
