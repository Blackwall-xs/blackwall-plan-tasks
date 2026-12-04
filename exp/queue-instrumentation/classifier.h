#pragma once

#include "types.h"

#include <cstdint>
#include <optional>
#include <vector>

// ---------------------------------------------------------------------------
// Argument-shape classification.
//
// Queue methods do not overlap in argument shape, so the raw arguments logged
// by the thunks are enough to assign a role. Two families share the
// count-and-array shape (ExecuteCommandLists and a console submission variant);
// they are told apart by the extra words after the array, not by the count.
//
// Classification never asserts a title-specific position: it only matches
// documented shapes against public signatures. Anything that does not match a
// known shape is Unknown and its arguments are logged, not guessed.
// ---------------------------------------------------------------------------

namespace v4 {

// Result of classifying a single call by argument shape.
struct Classification {
    CallRole role = CallRole::Unknown;
    // Confidence is high when the shape matches a documented signature exactly,
    // medium when it matches a documented shape plus console-only trailing
    // words, low otherwise.
    double confidence = 0.0; // 0.0 .. 1.0
    // Extra words after the documented shape, if any. Logged, never asserted.
    std::vector<uint64_t> trailing_words;
};

// Classify PresentX shape: plane count, pointer to plane params, optional
// present params pointer.
std::optional<Classification> classify_presentx(const std::vector<uint64_t>& args);

// Classify Signal shape: fence pointer + monotonic 64-bit value.
std::optional<Classification> classify_signal(const std::vector<uint64_t>& args);

// Classify Wait shape: fence pointer + value matching an earlier signal.
std::optional<Classification> classify_wait(const std::vector<uint64_t>& args);

// Classify ExecuteCommandLists shape: count + pointer to command list array.
std::optional<Classification> classify_execute_command_lists(
    const std::vector<uint64_t>& args);

// Top-level classifier: tries each documented shape and returns the best match.
Classification classify(const std::vector<uint64_t>& args);

// How many documented shapes this argument vector matches. A two-argument
// vector matches PresentX, Signal and Wait at once, so at two arguments the
// shape alone cannot pick a role; the runner has to fall back on the table
// slot it hooked. Reported so a log never looks more certain than it is.
std::size_t shape_match_count(const std::vector<uint64_t>& args);

// ---------------------------------------------------------------------------
// Extracted present data from a PresentX-shaped classification, used by the
// metrics and substitution layers.
// ---------------------------------------------------------------------------

struct ExtractedPresent {
    QueueId queue;
    FrameToken token;
    uint32_t plane_count = 0;
    std::vector<PlaneParams> planes;
    std::optional<PresentParams> present_params;
};

// Extract present parameters from raw args assuming PresentX shape. The
// plane parameter blocks are read from the argument block (synthetic values
// only in this PoC).
std::optional<ExtractedPresent> extract_present(
    QueueId queue, const std::vector<uint64_t>& args);

} // namespace v4
