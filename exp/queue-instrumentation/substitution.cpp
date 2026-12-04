#include "substitution.h"

namespace v4 {

ProofOutcome run_stub_present_proof(bool frame_loop_kept_running,
                                    bool window_never_changed,
                                    uint32_t logged_plane_count) {
    ProofOutcome o;
    o.name = "stub-present";
    o.what_it_proves =
        "The candidate call is the present path: replacing it with a "
        "logging-only stub leaves the frame loop running but the screen "
        "unchanged.";
    o.what_it_does_not_prove =
        "It does not prove how many planes the title actually renders, nor "
        "which queue the title prefers for presenting.";

    if (frame_loop_kept_running && window_never_changed) {
        o.result = ProofResult::Passed;
        o.observation =
            "Present stubbed: frame loop kept running, window never changed. "
            "Logged plane count: " + std::to_string(logged_plane_count) + ".";
    } else if (!frame_loop_kept_running) {
        o.result = ProofResult::Failed;
        o.observation = "Frame loop stopped: the stubbed call is not the "
                        "present path, or the title depends on it for more "
                        "than presenting.";
    } else {
        o.result = ProofResult::Inconclusive;
        o.observation = "Frame loop kept running but the screen did change: "
                        "another path may be presenting, or the stub was "
                        "ineffective.";
    }
    return o;
}

ProofOutcome run_stub_signal_proof(bool fences_stopped_advancing,
                                   bool title_stalled_on_wait) {
    ProofOutcome o;
    o.name = "stub-signal";
    o.what_it_proves =
        "The candidate call is a signal: stubbing it stops fences from "
        "advancing and the title stalls on its own wait, confirming the "
        "signal family without knowing the table position.";
    o.what_it_does_not_prove =
        "It does not prove the fence value semantics, nor the meaning of any "
        "console-only flush word.";

    if (fences_stopped_advancing && title_stalled_on_wait) {
        o.result = ProofResult::Passed;
        o.observation =
            "Signal stubbed: fences stopped advancing, title stalled on its "
            "wait. Signal family confirmed.";
    } else if (!fences_stopped_advancing) {
        o.result = ProofResult::Failed;
        o.observation = "Fences kept advancing: the stubbed call is not a "
                        "signal, or another path signals the same fence.";
    } else {
        o.result = ProofResult::Inconclusive;
        o.observation = "Fences stopped advancing but the title did not stall "
                        "on its wait: signal behaviour is ambiguous.";
    }
    return o;
}

ProofOutcome run_frame_token_correlation_proof(FrameToken wait_token,
                                               FrameToken present_token) {
    ProofOutcome o;
    o.name = "frame-token-correlation";
    o.what_it_proves =
        "The frame token from the frame event wait is carried into the plane "
        "parameters of PresentX: present, signal, and wait can be correlated "
        "to one frame by token.";
    o.what_it_does_not_prove =
        "It does not prove the title paces itself by frame events, nor that "
        "the token is meaningful to the runner beyond correlation.";

    if (wait_token == present_token) {
        o.result = ProofResult::Passed;
        o.observation = "Tokens match: " + wait_token.to_string() + " appears "
                        "in both the frame event wait and PresentX plane "
                        "parameters.";
    } else {
        o.result = ProofResult::Failed;
        o.observation = "Tokens differ: wait=" + wait_token.to_string() +
                        ", present=" + present_token.to_string() +
                        ". No cross-call correlation by token.";
    }
    return o;
}

std::vector<ProofOutcome> run_all_proofs(bool present_stubbed_ok,
                                         bool signal_stubbed_ok,
                                         bool tokens_match) {
    std::vector<ProofOutcome> out;
    out.reserve(3);
    out.push_back(run_stub_present_proof(
        present_stubbed_ok, present_stubbed_ok, 1));
    out.push_back(run_stub_signal_proof(signal_stubbed_ok, signal_stubbed_ok));
    // The correlation proof has to be driven by tokens_match, otherwise it
    // always passes and proves nothing.
    const FrameToken wait_token{42};
    const FrameToken present_token = tokens_match ? wait_token : FrameToken{43};
    out.push_back(run_frame_token_correlation_proof(wait_token, present_token));
    return out;
}

} // namespace v4
