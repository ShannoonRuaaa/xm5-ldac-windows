#pragma once
#include "pose.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace xm5 {
enum class SpatialMode { Bypass, Fixed, HeadTracked };
struct SpatialConfig {
    unsigned rate=48000;
    unsigned channels=2;
    uint32_t channelMask=3; // WAVEFORMATEXTENSIBLE speaker mask, ascending bits
    float gain=0.125f;     // -18.06 dB headroom by default
    bool preserveBass=false; // Music option: direct bass, HRTF above 200 Hz.
};
struct SpatialStats {
    uint64_t inputFrames=0, invalidSamples=0, limitedSamples=0;
    bool trackingFresh=false;
    size_t maximumReadAhead=0;
    uint64_t callbackStarvation=0;
    std::string hrtf;
};

// Owns an OpenAL loopback context, never an OS playback device. Thread confined:
// call from the same processing thread, not an arbitrary real-time callback.
class SpatialRenderer {
public:
    SpatialRenderer();
    ~SpatialRenderer();
    SpatialRenderer(const SpatialRenderer&)=delete;
    SpatialRenderer& operator=(const SpatialRenderer&)=delete;
    bool Open(const SpatialConfig &config, std::string &error);
    // Interleaved FL/FR/... per channelMask -> stereo; accepts <=4096 frames.
    // Mode/pose updates are smoothed; no pose processing in bypass/fixed modes.
    bool Process(const float *input,size_t frames,SpatialMode mode,const Pose &pose,
                 std::vector<float> &stereo,std::string &error);
    const SpatialStats &Stats() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace xm5
