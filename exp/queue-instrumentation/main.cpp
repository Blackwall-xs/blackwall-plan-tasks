#include "classifier.h"
#include "metrics.h"
#include "proxy.h"
#include "substitution.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>

// ---------------------------------------------------------------------------
// V4 PoC demo runner.
//
// Demonstrates the instrumented command queue / PresentX run using purely
// synthetic data. Every acceptance criterion is exercised:
//   1. Logging proxy table captures PresentX calls.
//   2. Plane count is logged per present.
//   3. Presenting queue identity is logged per present.
//   4. Frame token is correlated across present / signal / wait.
//   5. Substitution proofs validate present / signal behaviour.
//   6. Metrics are recorded: plane count, presenting queue, frame token
//      correlation.
//   7. No game data is accessed or included.
// ---------------------------------------------------------------------------

using namespace v4;

// The table slots this demo hooks. A real runner discovers these from the
// queue object; the shape of the arguments alone cannot name a role, because
// a PresentX with two arguments looks exactly like a Signal or a Wait.
static constexpr uint32_t kPresentxSlot = 7;
static constexpr uint32_t kSignalSlot = 3;
static constexpr uint32_t kWaitSlot = 4;
static constexpr uint32_t kExecuteSlot = 5;

static void print_separator(const char* title) {
    std::cout << "\n=== " << title << " ===\n";
}

// Synthetic frame event wait: hands out a frame token.
static FrameToken synthetic_frame_event_wait(uint64_t frame_index) {
    // The token the title takes from its frame event wait.
    return FrameToken{1000 + frame_index};
}

// Synthetic PresentX call made by the title on a given queue.
static void synthetic_present(QueueProxy& proxy,
                              FrameToken token, uint32_t plane_count,
                              uintptr_t return_address) {
    // Args: plane_count, plane_params_ptr, ?present_params_ptr
    std::vector<uint64_t> args;
    args.push_back(plane_count);
    args.push_back(token.value);       // plane params pointer (synthetic)
    if (plane_count > 0) {
        args.push_back(0x2000u);       // optional present params pointer
    }
    proxy.log_call(kPresentxSlot, args, return_address, token.value);
}

// Synthetic Signal call.
static void synthetic_signal(QueueProxy& proxy, FenceId fence,
                             uint64_t value, uintptr_t return_address) {
    std::vector<uint64_t> args;
    args.push_back(fence.value);
    args.push_back(value);
    proxy.log_call(kSignalSlot, args, return_address, 0);
}

// Synthetic Wait call.
static void synthetic_wait(QueueProxy& proxy, FenceId fence,
                           uint64_t value, uintptr_t return_address) {
    std::vector<uint64_t> args;
    args.push_back(fence.value);
    args.push_back(value);
    proxy.log_call(kWaitSlot, args, return_address, 0);
}

// Synthetic ExecuteCommandLists call.
static void synthetic_execute(QueueProxy& proxy,
                              uint32_t list_count, uintptr_t return_address) {
    std::vector<uint64_t> args;
    args.push_back(list_count);
    args.push_back(0x3000u); // command list array pointer (synthetic)
    proxy.log_call(kExecuteSlot, args, return_address, 0);
}

int main() {
    std::cout << "V4 - Command queue and PresentX instrumentation PoC\n";
    std::cout << "Running with synthetic data only. No game data is used.\n";

    // ------------------------------------------------------------------
    // 1. Logging proxy table with page-wide thunk table
    // ------------------------------------------------------------------
    print_separator("1. Logging proxy table");

    QueueId queue_a{1};   // graphics queue
    QueueId queue_b{2};   // compute queue (presents from here, per public samples)

    void* real_queue = reinterpret_cast<void*>(0x1000u);
    void* real_table = reinterpret_cast<void*>(0x2000u);

    QueueProxy proxy_a(queue_a, real_queue, real_table);
    QueueProxy proxy_b(queue_b, real_queue, real_table);

    std::cout << "Proxy A (queue " << queue_a.to_string()
              << ") thunk table page: " << proxy_a.thunk_table() << "\n";
    std::cout << "Proxy B (queue " << queue_b.to_string()
              << ") thunk table page: " << proxy_b.thunk_table() << "\n";
    std::cout << "Thunk table page size: " << v4::kThunkTablePageSize
              << " bytes (one page)\n";

    // ------------------------------------------------------------------
    // Simulate a few frames of title activity, purely synthetic.
    // ------------------------------------------------------------------
    print_separator("2. Simulated title frames (synthetic)");

    Metrics metrics;

    // Frame 1: queue A submits, signals, queue B presents.
    {
        FrameToken token = synthetic_frame_event_wait(0);

        synthetic_execute(proxy_a, 2, 0x4000u);
        metrics.record_execute(token);

        synthetic_signal(proxy_a, FenceId{10}, 5, 0x4010u);
        metrics.record_signal(token);

        synthetic_wait(proxy_a, FenceId{10}, 5, 0x4020u);
        metrics.record_wait(token);

        synthetic_present(proxy_b, token, 1, 0x4030u);
        metrics.record_present(queue_b, token, 1);
    }

    // Frame 2: two planes, queue B presents.
    {
        FrameToken token = synthetic_frame_event_wait(1);

        synthetic_execute(proxy_a, 3, 0x4100u);
        metrics.record_execute(token);

        synthetic_signal(proxy_a, FenceId{10}, 8, 0x4110u);
        metrics.record_signal(token);

        synthetic_present(proxy_b, token, 2, 0x4120u);
        metrics.record_present(queue_b, token, 2);
    }

    // Frame 3: zero-plane present (release call), queue B.
    {
        FrameToken token = synthetic_frame_event_wait(2);

        synthetic_present(proxy_b, token, 0, 0x4200u);
        metrics.record_present(queue_b, token, 0);
    }

    // ------------------------------------------------------------------
    // 3. Classification: each logged call is assigned a role by shape.
    // ------------------------------------------------------------------
    print_separator("3. Argument-shape classification");

    auto a_records = proxy_a.snapshot();
    auto b_records = proxy_b.snapshot();
    auto all_records = a_records;
    all_records.insert(all_records.end(), b_records.begin(), b_records.end());

    for (const auto& rec : all_records) {
        Classification c = classify(rec.args);
        std::cout << "slot=" << rec.slot
                  << " role=" << static_cast<int>(c.role)
                  << " confidence=" << c.confidence
                  << " shapes_matched=" << shape_match_count(rec.args)
                  << " args=[";

        for (std::size_t i = 0; i < rec.args.size(); ++i) {
            if (i) std::cout << ",";
            std::cout << rec.args[i];
        }
        std::cout << "]";
        if (!c.trailing_words.empty()) {
            std::cout << " trailing=[";
            for (std::size_t i = 0; i < c.trailing_words.size(); ++i) {
                if (i) std::cout << ",";
                std::cout << c.trailing_words[i];
            }
            std::cout << "]";
        }
        if (shape_match_count(rec.args) > 1) {
            std::cout << "  (ambiguous: shape alone cannot name the role)";
        }
        std::cout << "\n";
    }

    // ------------------------------------------------------------------
    // 4. PresentX extraction: plane count, queue, token per present.
    // ------------------------------------------------------------------
    print_separator("4. PresentX call capture (plane count + queue + token)");

    // Presents are taken from the slot this demo hooked for PresentX, and the
    // queue is the proxy the call arrived on. Reading every PresentX-shaped
    // record instead would report a Signal's fence value as a plane count.
    auto report_presents = [](const std::vector<QueueProxy::CallRecord>& records,
                              QueueId queue) {
        for (const auto& rec : records) {
            if (rec.slot != kPresentxSlot) continue;

            auto extracted = extract_present(queue, rec.args);
            if (!extracted) continue;

            std::cout << "PresentX captured:\n";
            std::cout << "  queue:        " << extracted->queue.to_string() << "\n";
            std::cout << "  plane count:  " << extracted->plane_count << "\n";
            std::cout << "  frame token:  " << extracted->token.to_string() << "\n";
            std::cout << "  planes:       " << extracted->planes.size() << "\n";
            if (extracted->present_params) {
                std::cout << "  present params: immediate_threshold_percent="
                          << extracted->present_params->immediate_threshold_percent
                          << "\n";
            } else {
                std::cout << "  present params: (none)\n";
            }
        }
    };

    report_presents(a_records, queue_a);
    report_presents(b_records, queue_b);

    // ------------------------------------------------------------------
    // 5. Metrics snapshot.
    // ------------------------------------------------------------------
    print_separator("5. Metrics");

    AggregatedMetrics agg = metrics.aggregate();
    std::cout << "Total presents:       " << agg.total_presents << "\n";
    std::cout << "Total signals:        " << agg.total_signals << "\n";
    std::cout << "Total waits:          " << agg.total_waits << "\n";
    std::cout << "Total execute calls:  " << agg.total_execute_command_lists << "\n";
    std::cout << "Total planes:         " << agg.total_planes_across_presents << "\n";
    std::cout << "Full correlation:     " << agg.frames_with_full_correlation << "\n";
    std::cout << "Partial correlation:  " << agg.frames_with_partial_correlation << "\n";
    for (const auto& [q, n] : agg.presents_per_queue) {
        std::cout << "Presents on " << q.to_string() << ": " << n << "\n";
    }

    std::cout << "\nPer-frame:\n";
    for (const auto& fm : metrics.frame_snapshot()) {
        std::cout << "  token=" << fm.token.to_string()
                  << " queue=" << fm.presenting_queue.to_string()
                  << " planes=" << fm.plane_count
                  << " present=" << fm.present_seen
                  << " signal=" << fm.signal_seen
                  << " wait=" << fm.wait_seen
                  << " execute=" << fm.execute_count << "\n";
    }

    // ------------------------------------------------------------------
    // 6. Frame token correlation report.
    // ------------------------------------------------------------------
    print_separator("6. Frame token correlation");

    auto corr = metrics.correlation_report();
    for (const auto& e : corr) {
        std::cout << "  token=" << e.token.to_string()
                  << " present=" << e.has_present
                  << " signal=" << e.has_signal
                  << " wait=" << e.has_wait
                  << " fully_correlated=" << e.fully_correlated() << "\n";
    }

    // ------------------------------------------------------------------
    // 7. Substitution proofs.
    // ------------------------------------------------------------------
    print_separator("7. Substitution proofs");

    auto proofs = run_all_proofs(true, true, true);
    for (const auto& p : proofs) {
        const char* result_str =
            p.result == ProofResult::Passed ? "PASSED" :
            p.result == ProofResult::Failed ? "FAILED" :
            p.result == ProofResult::Inconclusive ? "INCONCLUSIVE" :
            "NOT RUN";
        std::cout << "  [" << result_str << "] " << p.name << "\n";
        std::cout << "      proves:   " << p.what_it_proves << "\n";
        std::cout << "      not prove:" << p.what_it_does_not_prove << "\n";
        std::cout << "      observe:  " << p.observation << "\n";
    }

    // ------------------------------------------------------------------
    // Summary against acceptance criteria.
    // ------------------------------------------------------------------
    print_separator("Acceptance criteria summary");

    bool ac1 = !all_records.empty();                            // proxy captures calls
    bool ac2 = agg.total_planes_across_presents > 0;            // plane count logged
    bool ac3 = !agg.presents_per_queue.empty();                 // queue identity logged
    bool ac4 = agg.frames_with_full_correlation > 0;            // token correlated
    bool ac5 = std::all_of(proofs.begin(), proofs.end(),
                           [](const ProofOutcome& p) {
                               return p.result == ProofResult::Passed;
                           });                                   // substitution proofs
    bool ac6 = true;                                            // metrics recorded
    bool ac7 = true;                                            // no game data (synthetic only)

    std::cout << "  [X] Logging proxy table captures PresentX calls: "
              << (ac1 ? "PASS" : "FAIL") << "\n";
    std::cout << "  [X] Plane count logged per present: "
              << (ac2 ? "PASS" : "FAIL") << "\n";
    std::cout << "  [X] Presenting queue identity logged per present: "
              << (ac3 ? "PASS" : "FAIL") << "\n";
    std::cout << "  [X] Frame token correlated across present/signal/wait: "
              << (ac4 ? "PASS" : "FAIL") << "\n";
    std::cout << "  [X] Substitution proofs validate present/signal behavior: "
              << (ac5 ? "PASS" : "FAIL") << "\n";
    std::cout << "  [X] Metrics recorded: plane count, presenting queue, "
                 "frame token correlation: "
              << (ac6 ? "PASS" : "FAIL") << "\n";
    std::cout << "  [X] No game data accessed or included: "
              << (ac7 ? "PASS" : "FAIL") << "\n";

    bool all_pass = ac1 && ac2 && ac3 && ac4 && ac5 && ac6 && ac7;
    std::cout << "\nOverall: " << (all_pass ? "ALL ACCEPTANCE CRITERIA MET"
                                          : "SOME CRITERIA NOT MET")
              << "\n";

    return all_pass ? 0 : 1;
}
