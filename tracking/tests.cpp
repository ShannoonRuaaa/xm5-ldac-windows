#include "pose.h"
#include <cmath>
#include <cstdio>
#include <limits>

static int failures=0, checks=0;
#define CHECK(c) do {++checks; if(!(c)){++failures;std::fprintf(stderr,"line %d: %s\n",__LINE__,#c);}}while(0)
static void Near(sony::Vec3 actual, sony::Vec3 expected) {
    CHECK(std::fabs(actual.x-expected.x)<1e-8);
    CHECK(std::fabs(actual.y-expected.y)<1e-8);
    CHECK(std::fabs(actual.z-expected.z)<1e-8);
}
int main() {
    using namespace std::chrono;
    const auto t=steady_clock::time_point{}+seconds(10);
    sony::FilterConfig config;
    config.axes={{0,1,2},{1,1,1}}; config.smoothing=1; config.driftCorrectionPerSecond=0;
    xm5::PoseTracker tracker(config);
    CHECK(!tracker.Snapshot(t).fresh);
    sony::MotionSample sample;
    sample.receivedAt=t;
    CHECK(tracker.Push(sample));
    Near(xm5::WorldToListener({0,1,0},tracker.Snapshot(t)),{0,1,0});
    sample.receivedAt=t+milliseconds(10);
    sample.rotationVector={0,0,1.5707963267948966};
    CHECK(tracker.Push(sample));
    auto pose=tracker.Snapshot(sample.receivedAt);
    CHECK(pose.fresh);
    Near(xm5::WorldToListener({0,1,0},pose),{1,0,0});
    Near(xm5::WorldToListener({0,0,1},pose),{0,0,1});
    Near(xm5::WorldToListener({0,2,0},pose),{2,0,0});
    Near(xm5::WorldToListener({0,0,0},pose),{0,0,0});
    CHECK(tracker.Snapshot(sample.receivedAt+milliseconds(250)).fresh);
    CHECK(!tracker.Snapshot(sample.receivedAt+milliseconds(251)).fresh);
    Near(xm5::WorldToListener({0,1,0},tracker.Snapshot(sample.receivedAt+seconds(1))),{0,1,0});
    CHECK(!tracker.Snapshot(t).fresh); // negative age, not a future sample
    CHECK(!tracker.Push(sample)); // duplicate/out-of-order report
    sample.receivedAt+=milliseconds(10);
    sample.rotationVector.x=std::numeric_limits<double>::quiet_NaN();
    CHECK(!tracker.Push(sample));
    sample.rotationVector={0,0,1.5707963267948966};
    sample.angularVelocity=sony::Vec3{0,0,std::numeric_limits<double>::infinity()};
    CHECK(!tracker.Push(sample));
    sample.angularVelocity.reset();
    CHECK(tracker.Snapshot(sample.receivedAt).rejected==3);
    tracker.Recenter(); CHECK(tracker.Push(sample));
    Near(xm5::WorldToListener({0,1,0},tracker.Snapshot(sample.receivedAt)),{0,1,0});
    sample.receivedAt+=milliseconds(10); sample.rotationVector={0.8,0.2,-1}; ++sample.resetCounter;
    CHECK(tracker.Push(sample));
    Near(xm5::WorldToListener({0,1,0},tracker.Snapshot(sample.receivedAt)),{0,1,0});
    sample.receivedAt+=seconds(2); sample.rotationVector={0,0,0};
    CHECK(tracker.Push(sample)); // long gap establishes a new reference
    Near(xm5::WorldToListener({0,1,0},tracker.Snapshot(sample.receivedAt)),{0,1,0});
    sample.receivedAt+=milliseconds(10); sample.angularVelocity=sony::Vec3{0,0,1};
    CHECK(tracker.Push(sample));
    auto predicted=tracker.Snapshot(sample.receivedAt,250,30);
    auto capped=tracker.Snapshot(sample.receivedAt,250,200);
    Near(xm5::WorldToListener({0,1,0},predicted),{std::sin(0.03),std::cos(0.03),0});
    Near(xm5::WorldToListener({0,1,0},capped),xm5::WorldToListener({0,1,0},predicted));
    auto stale=tracker.Snapshot(sample.receivedAt+seconds(1),250,30);
    CHECK(!stale.fresh); CHECK(!stale.sample.angularVelocity);
    Near(xm5::WorldToListener({0,1,0},stale),{0,1,0});
    CHECK(!tracker.Snapshot(sample.receivedAt,std::numeric_limits<double>::quiet_NaN()).fresh);
    std::printf("Head pose integration: %d checks, %d failures\n",checks,failures);
    return failures?1:0;
}
