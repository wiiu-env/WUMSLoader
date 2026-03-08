#pragma once

#include <chrono>
#include <coreinit/debug.h>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace WUMSLoader::Utils {
class SegmentedTimer {
public:
    inline static SegmentedTimer *globalTimer = nullptr;

    void start_segment(const std::string &segment_name) {
        // Only start if it isn't already running
        if (!mActiveSegments.contains(segment_name)) {
            mActiveSegments.insert(segment_name);
            mSegmentStartTimes[segment_name] = std::chrono::high_resolution_clock::now();
        }
    }

    void stop_segment(const std::string &segment_name) {
        // Only stop if it's currently tracked as running
        if (mActiveSegments.contains(segment_name)) {
            auto now = std::chrono::high_resolution_clock::now();
            mSegmentTotals[segment_name] += std::chrono::duration_cast<std::chrono::microseconds>(now - mSegmentStartTimes[segment_name]);
            mActiveSegments.erase(segment_name);
        }
    }

    SegmentedTimer(std::string name = "Timer")
        : name_(std::move(name)),
          mStartTime(std::chrono::high_resolution_clock::now()),
          mAccumulatedActiveTime(0) {
    }

    ~SegmentedTimer() {
        auto now = std::chrono::high_resolution_clock::now();

        // Finalize main timers and any marks still running
        mAccumulatedActiveTime += std::chrono::duration_cast<std::chrono::microseconds>(now - mStartTime);

        for (const auto &mark_name : mActiveSegments) {
            mSegmentTotals[mark_name] += std::chrono::duration_cast<std::chrono::microseconds>(now - mSegmentStartTimes[mark_name]);
        }

        // Print Main Timer
        long long active_us = mAccumulatedActiveTime.count();
        OSReport("\n=== [%s] Profiler Results ===\n", name_.c_str());
        OSReport("Total Active: %.3f ms\n", active_us / 1000.0);

        // Print all Repurposed Segments (Sorted Longest to Shortest)
        if (!mSegmentTotals.empty()) {
            OSReport("--- Segments (Sorted by Time) ---\n");

            // Copy unordered map contents to a vector for sorting
            std::vector<std::pair<std::string, std::chrono::microseconds>> sorted_segments(
                    mSegmentTotals.begin(), mSegmentTotals.end());

            // Sort descending based on duration (second element in the pair)
            std::sort(sorted_segments.begin(), sorted_segments.end(),
                      [](const auto &a, const auto &b) {
                          return a.second > b.second;
                      });

            for (const auto &pair : sorted_segments) {
                long long seg_us = pair.second.count();
                OSReport("  -> %8.3f ms : [%s]\n", seg_us / 1000.0, pair.first.c_str());
            }
        }
        OSReport("=================================\n\n");
        globalTimer = nullptr;
    }

    // --- Segment API ---


private:
    std::string name_;

    // Core Time points & Accumulators
    std::chrono::time_point<std::chrono::high_resolution_clock> mStartTime;
    std::chrono::microseconds mAccumulatedActiveTime;

    // Segment Tracking Maps
    std::unordered_set<std::string> mActiveSegments;
    std::unordered_map<std::string, std::chrono::time_point<std::chrono::high_resolution_clock>> mSegmentStartTimes;
    std::unordered_map<std::string, std::chrono::microseconds> mSegmentTotals;
};

class ScopedTimer {
public:
    ScopedTimer(const char *name) : mName(name) {
        if (SegmentedTimer::globalTimer) {
            SegmentedTimer::globalTimer->start_segment(mName);
        }
    }

    ~ScopedTimer() {
        if (SegmentedTimer::globalTimer) {
            SegmentedTimer::globalTimer->stop_segment(mName);
        }
    }

private:
    const char *mName;
};


} // namespace WUMSLoader::Utils

#ifdef WUMS_ENABLE_PROFILING

// Token pasting macros to generate unique local variable names based on the line number
#define PROFILE_CONCAT_INNER(a, b) a##b
#define PROFILE_CONCAT(a, b)       PROFILE_CONCAT_INNER(a, b)

// Drops a timer for the entire function scope using the short function name
#define PROFILE_FUNCTION() \
    WUMSLoader::Utils::ScopedTimer PROFILE_CONCAT(_scoped_timer_, __LINE__) { __func__ }

// Drops a timer for a specific block or loop with a custom string
#define PROFILE_BLOCK(name) \
    WUMSLoader::Utils::ScopedTimer PROFILE_CONCAT(_scoped_timer_, __LINE__) { name }

#else

// When profiling is disabled, these macros expand to absolutely nothing.
// The compiler will ignore them completely (zero overhead).
#define PROFILE_FUNCTION()  (void) 0
#define PROFILE_BLOCK(name) (void) 0

#endif