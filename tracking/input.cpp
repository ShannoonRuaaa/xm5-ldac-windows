#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "input.h"
namespace xm5 {
bool LivePoseReader::Start(std::string &error) {
    Stop();
    instance_=CreateMutexW(nullptr,FALSE,L"Local\\Xm5LdacHeadTracking");
    if(!instance_ || GetLastError()==ERROR_ALREADY_EXISTS) {
        Stop();error="Another tracking helper is running; stop its monitor first";return false;
    }
    auto devices=hid_.enumerate();
    const sony::DeviceInfo *candidate=nullptr;
    for(const auto &device:devices)if(device.androidHeadTracker && device.vendorId==0x054c && device.productId==0x0df0) {
        if(candidate){Stop();error="Several XM5 HID trackers are present; select a single paired headset";return false;}
        candidate=&device;
    }
    if(!candidate){Stop();error="No usable XM5 HID tracker; check Windows sensor status. No repair attempted";return false;}
    if(!hid_.connect(*candidate,{},[this](sony::MotionSample sample){pose_.Push(std::move(sample));})) {
        Stop();error="XM5 tracker connection failed";return false;
    }
    return true;
}
void LivePoseReader::Stop(){hid_.disconnect();if(instance_){CloseHandle(instance_);instance_=nullptr;}}
}
