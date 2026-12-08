#pragma once
#include "sony_head_tracker/orientation.hpp"
#include "sony_head_tracker/math.hpp"
#include <chrono>
#include <mutex>

namespace xm5 {
// Android 0x0544 maps reference -> head. Rendered pose maps head -> the
// recentered world; it must be inverted before filtering/recentering.
enum class PoseInput { AndroidReferenceToHead, HeadToReference };
sony::FilterConfig AudioPoseConfig();
struct Pose {
    sony::MotionSample sample{};
    bool fresh = false;
    double ageMs = 0;
    unsigned long long accepted = 0, rejected = 0;
};

// Shared boundary between sensor callbacks and a future audio renderer. It
// never touches PCM or calls an OS/device API from a render/audio thread.
class PoseTracker {
public:
    explicit PoseTracker(sony::FilterConfig config = AudioPoseConfig(),
                         PoseInput input = PoseInput::AndroidReferenceToHead);
    bool Push(sony::MotionSample sample);
    Pose Snapshot(std::chrono::steady_clock::time_point now,
                  double staleMs = 250, double predictionMs = 0) const;
    void Recenter();
private:
    mutable std::mutex mutex_;
    sony::FilterConfig config_;
    PoseInput input_;
    sony::OrientationFilter filter_;
    sony::MotionSample latest_{};
    bool have_ = false;
    bool recenter_ = false;
    unsigned long long accepted_ = 0, rejected_ = 0;
};

// Coordinates: X right, Y forward, Z up. Inverse head rotation keeps a world
// source anchored as the listener turns. Stale tracking falls back to identity.
sony::Vec3 WorldToListener(sony::Vec3 world, const Pose &pose);
} // namespace xm5
