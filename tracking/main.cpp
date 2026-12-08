// Explicit user-mode tracker. No audio capture/render, driver repair or service.
#include "sony_head_tracker/windows_prelude.hpp"
#include "sony_head_tracker/hid_backend.hpp"
#include "sony_head_tracker/sensor_api_backend.hpp"
#include "sony_head_tracker/logger.hpp"
#include "sony_head_tracker/protocol.hpp"
#include "pose.h"
#include <atomic>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <conio.h>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <thread>

static std::atomic<bool> stopped{false};
static BOOL WINAPI Stop(DWORD) { stopped = true; return TRUE; }
struct Socket {
    SOCKET value = INVALID_SOCKET;
    bool started = false;
    ~Socket() { if (value != INVALID_SOCKET) closesocket(value); if (started) WSACleanup(); }
};
static std::string Frame(const xm5::Pose &pose, const std::string &source) {
    auto front = xm5::WorldToListener({0,1,0}, pose);
    // Only numeric values and constant labels; no PnP paths, addresses or audio.
    char prefix[512];
    sprintf_s(prefix, "{\"schema\":\"xm5.pose.v2\",\"orientationConvention\":\"head-to-recentered-world;X-right,Y-forward,Z-up\",\"source\":\"%s\",\"fresh\":%s,\"ageMs\":%.3f,\"accepted\":%llu,\"rejected\":%llu,\"front\":[%.9g,%.9g,%.9g],\"pose\":",
              source.c_str(), pose.fresh ? "true" : "false", pose.ageMs,
              pose.accepted, pose.rejected, front.x, front.y, front.z);
    return std::string(prefix) + sony::toJson(pose.sample, "null") + "}";
}
int main(int argc, char **argv) {
    bool list = false, describe = false, simulate = false;
    double seconds = 30, predictionMs = 0;
    int index = -1, port = 0;
    std::string backend = "auto";
    try {
        for (int i=1; i<argc; ++i) {
            std::string arg = argv[i];
            auto next = [&]() -> std::string { if (++i >= argc) throw std::runtime_error("missing argument"); return argv[i]; };
            auto number = [&]() { auto value=next(); size_t used=0; double n=std::stod(value,&used); if(used!=value.size() || !std::isfinite(n)) throw std::runtime_error("invalid number"); return n; };
            if (arg=="--list") list=true;
            else if (arg=="--describe") {list=true;describe=true;}
            else if (arg=="--simulate") simulate=true;
            else if (arg=="--seconds") seconds=number();
            else if (arg=="--predict-ms") predictionMs=number();
            else if (arg=="--backend") backend=next();
            else if (arg=="--index") { double n=number(); if(n<0 || n>1000 || n!=std::floor(n)) throw std::runtime_error("invalid index"); index=static_cast<int>(n); }
            else if (arg=="--udp-port") { double n=number(); if(n<1 || n>65535 || n!=std::floor(n)) throw std::runtime_error("invalid port"); port=static_cast<int>(n); }
            else if (arg=="--help") {
                std::cout << "xm5-headtrack [--list|--describe] [--backend auto|hid|sensor] [--index N] [--seconds N]\n"
                             "              [--simulate] [--udp-port N] [--predict-ms 0..30]\n"
                             "Explicit tracking only; default 30 seconds, 0 until Ctrl+C. R recenters.\n"
                             "UDP is opt-in and loopback-only. No audio effect is enabled.\n"; return 0;
            } else throw std::runtime_error("unknown argument");
        }
        if(seconds<0 || seconds>86400 || predictionMs<0 || predictionMs>30 ||
           (backend!="auto" && backend!="hid" && backend!="sensor")) throw std::runtime_error("out-of-range option");
        if(simulate && (list || index>=0 || backend!="auto")) throw std::runtime_error("simulation cannot select hardware");
    } catch(const std::exception &error) { std::cerr << error.what() << "; use --help\n"; return 2; }
    SetConsoleCtrlHandler(Stop, TRUE);
    struct Instance { HANDLE handle=nullptr; ~Instance(){if(handle) CloseHandle(handle);} } instance;
    if(!list && !simulate) {
        instance.handle=CreateMutexW(nullptr,FALSE,L"Local\\Xm5LdacHeadTracking");
        if(!instance.handle || GetLastError()==ERROR_ALREADY_EXISTS) {
            std::cerr<<"Another XM5 tracking helper is already running.\n"; return 3;
        }
    }
    xm5::PoseTracker tracker;
    sony::HidBackend hid;
    sony::SensorBackend sensors;
    std::string source = simulate ? "simulated" : "none";
    if (!simulate) {
        // Upstream logger also emits OutputDebugString. Don't persist its device
        // identifiers or forward them in telemetry; only show generic failures.
        sony::Logger::instance().setSink([](sony::LogLevel level, const std::wstring &) {
            if(level==sony::LogLevel::error) std::cerr << "Tracking backend reported an error; check Windows device status.\n";
        });
        auto devices = backend=="sensor" ? std::vector<sony::DeviceInfo>{} : hid.enumerate();
        auto candidates = backend=="hid" ? std::vector<sony::SensorInfo>{} : sensors.enumerate();
        std::vector<size_t> validHid, validSensor;
        for(size_t i=0;i<devices.size();++i) if(devices[i].androidHeadTracker) validHid.push_back(i);
        for(size_t i=0;i<candidates.size();++i) if(candidates[i].androidHeadTracker) validSensor.push_back(i);
        int count=static_cast<int>(validHid.size()+validSensor.size());
        if(list) {
            std::cout << "{\"trackingCandidates\":[";
            bool first=true;
            for(size_t i=0;i<validHid.size();++i) {
                const auto &d=devices[validHid[i]];
                if(!first) std::cout<<","; first=false;
                std::cout << "{\"index\":"<<i<<",\"backend\":\"hid\",\"sonyXm5Id\":"
                          <<((d.vendorId==0x054c && d.productId==0x0df0)?"true":"false")
                          <<",\"accessDenied\":"<<(d.accessDenied?"true":"false");
                if(describe) {
                    std::cout<<",\"fields\":[";
                    bool firstField=true;
                    for(const auto &f:d.fields)if(!f.feature && f.usagePage==0x20) {
                        if(!firstField)std::cout<<",";firstField=false;
                        std::cout<<"{\"usage\":"<<f.usage<<",\"reportId\":"<<unsigned(f.reportId)
                                 <<",\"count\":"<<f.reportCount<<",\"bits\":"<<f.bitSize
                                 <<",\"logicalMin\":"<<f.logicalMin<<",\"logicalMax\":"<<f.logicalMax
                                 <<",\"physicalMin\":"<<f.physicalMin<<",\"physicalMax\":"<<f.physicalMax
                                 <<",\"unitExponent\":"<<int(f.unitExponent)<<"}";
                    }
                    std::cout<<"]";
                }
                std::cout<<"}";
            }
            for(size_t i=0;i<validSensor.size();++i) {
                if(!first) std::cout<<","; first=false;
                std::cout << "{\"index\":"<<(i+validHid.size())<<",\"backend\":\"sensor\"}";
            }
            std::cout << "],\"count\":"<<count<<"}\n"; return 0;
        }
        if(index<0) {
            // Only automatically select an unambiguous XM5 HID. Sensor API names
            // need not identify a model, so selecting those is explicit.
            int matches=0;
            for(size_t i=0;i<validHid.size();++i) {
                const auto &d=devices[validHid[i]];
                if(d.vendorId==0x054c && d.productId==0x0df0) {index=static_cast<int>(i);++matches;}
            }
            if(matches!=1) { std::cerr<<"No unambiguous XM5 tracker. Use --list, then --index N; check HID sensor Code 10 if present. No driver repair was attempted.\n"; return 3; }
        }
        if(index>=count) { std::cerr<<"Tracker index no longer exists; use --list again.\n"; return 3; }
        auto callback=[&](sony::MotionSample sample) { tracker.Push(std::move(sample)); };
        if(index<static_cast<int>(validHid.size())) {
            source="hid";
            if(!hid.connect(devices[validHid[index]],{},callback)) return 4;
        } else {
            source="sensor";
            if(!sensors.connect(candidates[validSensor[index-validHid.size()]],callback)) return 4;
        }
    }
    Socket socket;
    sockaddr_in destination{};
    if(port) {
        WSADATA data{};
        if(WSAStartup(MAKEWORD(2,2),&data)!=0) return 5;
        socket.started=true;
        socket.value=::socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
        if(socket.value==INVALID_SOCKET) return 5;
        destination.sin_family=AF_INET; destination.sin_port=htons(static_cast<u_short>(port));
        destination.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    }
    std::cerr << "Tracking only: audio output unchanged. Face forward initially. R recenters; Ctrl+C stops.\n";
    using Clock=std::chrono::steady_clock;
    auto start=Clock::now(), next=start;
    double simulatedTime=0;
    constexpr auto reportInterval=std::chrono::milliseconds(50);
    int result=0;
    while(!stopped) {
        auto now=Clock::now();
        double elapsed=std::chrono::duration<double>(now-start).count();
        if(seconds>0 && elapsed>=seconds) break;
        auto command=[&](char c) {
            if(c=='r' || c=='R') tracker.Recenter();
            if(c=='q' || c=='Q') stopped=true;
        };
        HANDLE input=GetStdHandle(STD_INPUT_HANDLE);
        if(GetFileType(input)==FILE_TYPE_PIPE) {
            DWORD available=0;
            if(PeekNamedPipe(input,nullptr,0,nullptr,&available,nullptr)) {
                if(available) {
                    char buffer[32]; DWORD got=0;
                    if(ReadFile(input,buffer,std::min<DWORD>(available,32),&got,nullptr))
                        for(DWORD i=0;i<got;++i) command(buffer[i]);
                }
            } else if(GetLastError()==ERROR_BROKEN_PIPE) stopped=true;
        } else if(_kbhit()) command(static_cast<char>(_getch()));
        if(stopped) break;
        if(simulate) {
            sony::MotionSample sample;
            // Simulate protocol reference->head input for a physical +Z turn.
            // Advance the simulated input by one report period even when the
            // scheduler wakes late. Real time still governs delivery and age.
            sample.rotationVector={0,0,-0.5*std::sin(simulatedTime)};
            sample.angularVelocity=sony::Vec3{0,0,0.5*std::cos(simulatedTime)};
            simulatedTime+=std::chrono::duration<double>(reportInterval).count();
            sample.receivedAt=now; sample.packetsPerSecond=20;
            tracker.Push(sample);
        }
        auto pose=tracker.Snapshot(now,250,predictionMs);
        auto frame=Frame(pose,source);
        std::cout<<frame<<"\n"; std::cout.flush();
        if(port && sendto(socket.value,frame.data(),static_cast<int>(frame.size()),0,
                          reinterpret_cast<sockaddr*>(&destination),sizeof(destination))==SOCKET_ERROR) {result=5;break;}
        // The consumer falls back immediately when stale; allow a brief radio
        // gap to recover rather than terminating at the 250 ms freshness limit.
        if(!simulate && elapsed>5 && (pose.accepted==0 || pose.ageMs>5000 || (source=="hid"?!hid.connected():!sensors.connected()))) {
            std::cerr << "No fresh tracking data; stopped without changing audio.\n"; result=4; break;
        }
        next+=reportInterval;
        if(next<now) next=now+reportInterval;
        std::this_thread::sleep_until(next);
    }
    hid.disconnect(); sensors.disconnect();
    return result;
}
