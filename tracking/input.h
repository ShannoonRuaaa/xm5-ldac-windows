#pragma once
#include "pose.h"
#include "sony_head_tracker/hid_backend.hpp"
#include <string>
namespace xm5 {
// Explicitly starts only one unambiguous XM5 HID tracker. No repair/rebinding.
class LivePoseReader {
public:
    ~LivePoseReader(){Stop();}
    bool Start(std::string &error);
    void Stop();
    Pose Snapshot(std::chrono::steady_clock::time_point now) const {return pose_.Snapshot(now);}
    void Recenter(){pose_.Recenter();}
private:
    PoseTracker pose_;
    sony::HidBackend hid_; // destroyed before pose_, after callbacks have joined
    void *instance_=nullptr;
};
}
