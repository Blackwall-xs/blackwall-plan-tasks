#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <array>
#include <optional>

// ---------------------------------------------------------------------------
// Shared data types for the V4 command-queue / PresentX instrumentation PoC.
// All data is synthetic. No game data, no title binary values, no offsets,
// no slot numbers, no enum values taken from a title appear here.
// ---------------------------------------------------------------------------

namespace v4 {

// Identity of a command queue the title holds. Presented per present so the
// runner can attribute a present to the queue it arrived on.
struct QueueId {
    uint64_t value = 0;
    bool operator==(const QueueId& other) const { return value == other.value; }
    // Ordered so this type can key a std::map.
    bool operator<(const QueueId& other) const { return value < other.value; }
    std::string to_string() const;
};

// Token the title takes from its frame event wait and carries in the plane
// parameters of PresentX. Correlates present / signal / wait to one frame.
struct FrameToken {
    uint64_t value = 0;
    bool operator==(const FrameToken& other) const { return value == other.value; }
    // Ordered so this type can key a std::map.
    bool operator<(const FrameToken& other) const { return value < other.value; }
    std::string to_string() const;
};

// A fence object identity used by Signal / Wait.
struct FenceId {
    uint64_t value = 0;
    bool operator==(const FenceId& other) const { return value == other.value; }
    std::string to_string() const;
};

// One plane parameter block as seen by PresentX. Fields are the ones confirmed
// in public sources: frame pipeline token, resource count, resource array.
// Optional fields (source rect, dest placement base) are not decoded here.
struct PlaneParams {
    FrameToken token;
    uint32_t resource_count = 0;
    // Synthetic resource handles only. Never a title resource pointer.
    std::vector<uint64_t> resources;
};

// The optional present parameter block. Only immediate_threshold_percent is
// named in public sources; the rest is opaque and logged as raw bytes.
struct PresentParams {
    uint32_t immediate_threshold_percent = 0;
    std::vector<uint8_t> opaque_bytes;
};

// A single logged PresentX call.
struct PresentCall {
    QueueId queue;
    FrameToken token;
    uint32_t plane_count = 0;
    std::vector<PlaneParams> planes;
    std::optional<PresentParams> present_params;
};

// A single logged Signal call.
struct SignalCall {
    QueueId queue;
    FenceId fence;
    uint64_t value = 0;
    bool console_variant = false;   // extra flush word present
    uint32_t flush_word = 0;
};

// A single logged Wait call.
struct WaitCall {
    QueueId queue;
    FenceId fence;
    uint64_t value = 0;
};

// A single logged ExecuteCommandLists call.
struct ExecuteCommandListsCall {
    QueueId queue;
    uint32_t command_list_count = 0;
    bool console_variant = false;
    uint32_t extra_word1 = 0;
    uint32_t extra_word2 = 0;
};

// Role assigned by argument-shape classification.
enum class CallRole {
    Unknown,
    PresentX,
    Signal,
    Wait,
    ExecuteCommandLists,
    TimestampQuery,
    QueueDescQuery,
    ClockCalibration,
    DebugMarker,
};

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

inline std::string QueueId::to_string() const {
    return "queue-" + std::to_string(value);
}

inline std::string FrameToken::to_string() const {
    return "token-" + std::to_string(value);
}

inline std::string FenceId::to_string() const {
    return "fence-" + std::to_string(value);
}

} // namespace v4
