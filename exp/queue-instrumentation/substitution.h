#pragma once

#include "types.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// ---------------------------------------------------------------------------
// Substitution proofs.
//
// Each proof changes what the runner does and watches one observable:
//   * Stub present so it only logs: frame loop keeps running, window never
//     changes -> candidate is the present path.
//   * Make the candidate copy one plane into a swap chain: frames appear ->
//     role confirmed, plane count from the log says how many planes the title
//     thinks it has.
//   * Stub signal so it does nothing: fences stop advancing, title stalls on
//     its own wait -> signal family confirmed.
//   * Cross-check present against the frame clock: the token from the frame
//     event wait is the token in the plane parameters.
//
// Results are recorded as proof outcomes, not asserted as facts about the
// title. Each proof names what it proves and what it does not prove.
// ---------------------------------------------------------------------------

namespace v4 {

enum class ProofResult {
    NotRun,
    Passed,
    Failed,
    Inconclusive,
};

struct ProofOutcome {
    std::string name;
    ProofResult result = ProofResult::NotRun;
    std::string what_it_proves;
    std::string what_it_does_not_prove;
    std::string observation;
};

// Stub-present proof: the present candidate is replaced by a logging-only
// stub. If the frame loop keeps running and the screen never changes, the
// candidate is the present path.
ProofOutcome run_stub_present_proof(bool frame_loop_kept_running,
                                    bool window_never_changed,
                                    uint32_t logged_plane_count);

// Stub-signal proof: the signal candidate is replaced by a no-op. If fences
// stop advancing and the title stalls on its wait, the signal family is
// confirmed.
ProofOutcome run_stub_signal_proof(bool fences_stopped_advancing,
                                   bool title_stalled_on_wait);

// Frame-token correlation proof: the token from the frame event wait matches
// the token in the plane parameters of the present call.
ProofOutcome run_frame_token_correlation_proof(
    FrameToken wait_token, FrameToken present_token);

// Run all substitution proofs and return their outcomes.
std::vector<ProofOutcome> run_all_proofs(bool present_stubbed_ok,
                                         bool signal_stubbed_ok,
                                         bool tokens_match);

} // namespace v4
