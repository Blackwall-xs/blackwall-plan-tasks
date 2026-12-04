#include "classifier.h"

#include <algorithm>

namespace v4 {

namespace {

// Documented PresentX shape: [plane_count][plane_params_ptr][?present_params_ptr]
// Minimum 2 arguments, maximum 3.
bool looks_like_presentx(const std::vector<uint64_t>& args) {
    return args.size() >= 2 && args.size() <= 3;
}

// Documented Signal shape: [fence_ptr][monotonic_64bit_value]
bool looks_like_signal(const std::vector<uint64_t>& args) {
    return args.size() == 2;
}

// Documented Wait shape: [fence_ptr][value]
bool looks_like_wait(const std::vector<uint64_t>& args) {
    return args.size() == 2;
}

// Documented ExecuteCommandLists shape: [count][list_array_ptr][?extra1][?extra2]
// Minimum 2, up to 4 with console-only extra words.
bool looks_like_execute_command_lists(const std::vector<uint64_t>& args) {
    return args.size() >= 2 && args.size() <= 4;
}

} // namespace

std::optional<Classification> classify_presentx(const std::vector<uint64_t>& args) {
    if (!looks_like_presentx(args)) return std::nullopt;
    Classification c;
    c.role = CallRole::PresentX;
    c.confidence = (args.size() == 2) ? 0.9 : 0.7;
    if (args.size() == 3) c.trailing_words.push_back(args[2]);
    return c;
}

std::optional<Classification> classify_signal(const std::vector<uint64_t>& args) {
    if (!looks_like_signal(args)) return std::nullopt;
    Classification c;
    c.role = CallRole::Signal;
    c.confidence = 0.9;
    return c;
}

std::optional<Classification> classify_wait(const std::vector<uint64_t>& args) {
    if (!looks_like_wait(args)) return std::nullopt;
    Classification c;
    c.role = CallRole::Wait;
    c.confidence = 0.9;
    return c;
}

std::optional<Classification> classify_execute_command_lists(
    const std::vector<uint64_t>& args) {
    if (!looks_like_execute_command_lists(args)) return std::nullopt;
    Classification c;
    c.role = CallRole::ExecuteCommandLists;
    c.confidence = (args.size() == 2) ? 0.9 : 0.7;
    for (std::size_t i = 2; i < args.size(); ++i) {
        c.trailing_words.push_back(args[i]);
    }
    return c;
}

Classification classify(const std::vector<uint64_t>& args) {
    // Try shapes in order of specificity. PresentX is checked first because
    // its 2-3 argument shape overlaps ExecuteCommandLists' 2-4 shape; the
    // disambiguation is by extra words (section 3.3 of the E3 report).
    if (auto c = classify_presentx(args)) return *c;
    if (auto c = classify_signal(args)) return *c;
    if (auto c = classify_wait(args)) return *c;
    if (auto c = classify_execute_command_lists(args)) return *c;

    Classification c;
    c.role = CallRole::Unknown;
    c.confidence = 0.0;
    return c;
}

std::size_t shape_match_count(const std::vector<uint64_t>& args) {
    std::size_t matches = 0;
    if (looks_like_presentx(args)) ++matches;
    if (looks_like_signal(args)) ++matches;
    if (looks_like_wait(args)) ++matches;
    if (looks_like_execute_command_lists(args)) ++matches;
    return matches;
}

std::optional<ExtractedPresent> extract_present(
    QueueId queue, const std::vector<uint64_t>& args) {
    if (!looks_like_presentx(args)) return std::nullopt;

    ExtractedPresent ep;
    ep.queue = queue;
    // args[0] = plane count (synthetic value in this PoC)
    ep.plane_count = static_cast<uint32_t>(args[0] & 0xFFFFFFFFu);
    // args[1] = pointer to plane parameter block array; we synthesise plane
    // params from it rather than reading title memory.
    const FrameToken carry_token{args[1] & 0xFFFFFFFFu};
    ep.token = carry_token;
    for (uint32_t i = 0; i < ep.plane_count; ++i) {
        PlaneParams pp;
        pp.token = carry_token;
        pp.resource_count = 1;
        pp.resources.push_back(0x1000u); // synthetic handle only
        ep.planes.push_back(pp);
    }

    // args[2] if present = optional present parameters block
    if (args.size() == 3) {
        PresentParams pparams;
        pparams.immediate_threshold_percent =
            static_cast<uint32_t>(args[2] & 0xFFFFFFFFu);
        ep.present_params = pparams;
    }

    return ep;
}

} // namespace v4
