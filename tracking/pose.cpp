#include "pose.h"
#include <algorithm>
#include <cmath>

namespace xm5 {
static bool Finite(sony::Vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}
sony::FilterConfig AudioPoseConfig() {
    sony::FilterConfig config;
    // The upstream defaults remap axes for OpenTrack's display convention.
    // Audio keeps Android's right-handed X-right/Y-forward/Z-up basis.
    config.axes={{0,1,2},{1,1,1}};
    // Do not stack a report-rate-dependent low-pass on the audio renderer's
    // time-based pose slew. At 25 Hz the upstream alpha 0.18 visibly trails.
    config.smoothing=1;
    // Do not integrate uncalibrated body-frame gyro bias into world orientation.
    // Stationary calibration must be measured, not inferred from a moving user.
    config.driftCorrectionPerSecond=0;
    return config;
}
static sony::EulerDegrees HeadAngles(sony::Quaternion orientation) {
    auto angles=sony::quaternionToEulerDegrees(orientation);
    // Generic XYZ Euler calls rotation about X "roll". For a head with +Y
    // forward, nodding/pitch is about X; tilting/roll is about Y.
    return {angles.yaw,angles.roll,angles.pitch};
}
PoseTracker::PoseTracker(sony::FilterConfig config,PoseInput input)
    : config_(config),input_(input),filter_(config) {}
bool PoseTracker::Push(sony::MotionSample sample) {
    std::lock_guard<std::mutex> lock(mutex_);
    const double rotation = std::hypot(sample.rotationVector.x, sample.rotationVector.y, sample.rotationVector.z);
    if (!Finite(sample.rotationVector) || rotation > 3.1426 ||
        (sample.angularVelocity && !Finite(*sample.angularVelocity)) ||
        (sample.acceleration && !Finite(*sample.acceleration)) ||
        !std::isfinite(sample.receiveLatencyMs) || !std::isfinite(sample.packetsPerSecond) ||
        (have_ && sample.receivedAt <= latest_.receivedAt)) {
        ++rejected_; return false;
    }
    // A device reset changes the reference frame. Reinitialize, don't smooth
    // across the discontinuity and rotate the virtual room unexpectedly.
    if (recenter_ || (have_ && (sample.resetCounter != latest_.resetCounter ||
                              sample.receivedAt - latest_.receivedAt > std::chrono::seconds(1)))) {
        filter_ = sony::OrientationFilter(config_);
        recenter_ = false;
    }
    if(input_==PoseInput::AndroidReferenceToHead) {
        sample.rotationVector={-sample.rotationVector.x,-sample.rotationVector.y,-sample.rotationVector.z};
    }
    latest_ = filter_.process(sample);
    latest_.euler=HeadAngles(latest_.orientation);
    have_ = true; ++accepted_; return true;
}
void PoseTracker::Recenter() {
    std::lock_guard<std::mutex> lock(mutex_);
    recenter_ = true;
}
Pose PoseTracker::Snapshot(std::chrono::steady_clock::time_point now, double staleMs, double predictionMs) const {
    std::lock_guard<std::mutex> lock(mutex_);
    Pose pose;
    pose.accepted = accepted_; pose.rejected = rejected_;
    if (!have_) return pose;
    pose.sample = latest_;
    pose.ageMs = std::chrono::duration<double, std::milli>(now - latest_.receivedAt).count();
    pose.fresh = std::isfinite(staleMs) && staleMs > 0 && pose.ageMs >= 0 && pose.ageMs <= staleMs;
    // Short, optional prediction only. Do not extrapolate across the LDAC sink's
    // full delay; long-horizon gyro prediction is not reliable compensation.
    if (pose.fresh && latest_.angularVelocity && std::isfinite(predictionMs)) {
        double dt = std::clamp(predictionMs, 0.0, 30.0) / 1000;
        sony::Vec3 angular = *latest_.angularVelocity;
        double speed = std::hypot(angular.x, angular.y, angular.z);
        double scale = speed > 20 ? 20 / speed : 1;
        auto delta = sony::rotationVectorToQuaternion({angular.x * dt * scale, angular.y * dt * scale, angular.z * dt * scale});
        pose.sample.orientation = sony::normalize(sony::multiply(latest_.orientation, delta));
        pose.sample.euler = HeadAngles(pose.sample.orientation);
        pose.sample.rotationVector = sony::quaternionToRotationVector(pose.sample.orientation);
    }
    if (!pose.fresh) {
        pose.sample.orientation = {};
        pose.sample.euler = {};
        pose.sample.rotationVector = {};
        pose.sample.angularVelocity.reset();
    }
    return pose;
}
sony::Vec3 WorldToListener(sony::Vec3 world, const Pose &pose) {
    if (!pose.fresh) return world;
    auto inverse = sony::conjugate(sony::normalize(pose.sample.orientation));
    // sony::multiply normalizes its result for orientation composition; using
    // it for q*(0,v)*q^-1 would incorrectly normalize every position vector.
    const sony::Vec3 u{inverse.x,inverse.y,inverse.z};
    auto cross=[](sony::Vec3 a,sony::Vec3 b) {
        return sony::Vec3{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
    };
    const auto uv=cross(u,world), uuv=cross(u,uv);
    return {world.x+2*(inverse.w*uv.x+uuv.x),
            world.y+2*(inverse.w*uv.y+uuv.y),
            world.z+2*(inverse.w*uv.z+uuv.z)};
}
} // namespace xm5
