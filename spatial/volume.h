#pragma once
#include <algorithm>
#include <cmath>

namespace xm5 {
// Applied after the route's FIFO: mute must not wait for queued input audio.
// Endpoint dB values describe amplitude; scalar values are a UI taper, not gain.
class MasterVolume {
public:
    void Update(float db, float scalar, bool muted, bool valid) {
        target_ = valid && !muted && std::isfinite(db) && std::isfinite(scalar) && scalar>0
            ? std::pow(10.0f,std::clamp(db,-160.0f,0.0f)/20.0f) : 0.0f;
        if(target_==0) current_=0; // Fail closed; do not fade a mute request.
    }
    float Next(unsigned rate) {
        current_+=std::clamp(target_-current_,-1.0f/(rate*0.01f),1.0f/(rate*0.01f));
        return current_;
    }
    float Target() const { return target_; }
private:
    float current_=0, target_=0;
};
}
