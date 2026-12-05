// Explicit render-endpoint loopback -> HRTF -> explicit headphone endpoint.
// No default-device mutation, driver installation, microphone capture or recording.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <ksmedia.h>
#include <avrt.h>
#include <mmsystem.h>
#include <wrl/client.h>
#include "renderer.h"
#include "volume.h"
#include "input.h"
#include "sony_head_tracker/protocol.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <conio.h>
#include <cstdio>
#include <cstring>
#include <deque>
#include <iostream>
#include <stdexcept>
#include <string>

using Microsoft::WRL::ComPtr;
static std::atomic<bool> stopped{false};
static BOOL WINAPI Stop(DWORD){stopped=true;return TRUE;}
static void Check(HRESULT result,const char *what) {
    if(FAILED(result)){char text[180];sprintf_s(text,"%s: 0x%08lX",what,static_cast<unsigned long>(result));throw std::runtime_error(text);}
}
struct ComScope{HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);~ComScope(){if(SUCCEEDED(hr))CoUninitialize();}};
struct Format{WAVEFORMATEX *value=nullptr;~Format(){CoTaskMemFree(value);}};
struct Audio{ComPtr<IAudioClient> client;~Audio(){if(client)client->Stop();}};
struct Mmcss{HANDLE value=nullptr;~Mmcss(){if(value)AvRevertMmThreadCharacteristics(value);}};
struct TimerResolution{bool active=timeBeginPeriod(1)==TIMERR_NOERROR;~TimerResolution(){if(active)timeEndPeriod(1);}};
static bool Floating(const WAVEFORMATEX &format) {
    if(format.wFormatTag==WAVE_FORMAT_IEEE_FLOAT)return true;
    return format.wFormatTag==WAVE_FORMAT_EXTENSIBLE && format.cbSize>=22 &&
        IsEqualGUID(reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(&format)->SubFormat,KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
}
static float Sample(const BYTE *p,unsigned bits,bool floating) {
    if(floating){float value;memcpy(&value,p,4);return std::isfinite(value)?value:0;}
    if(bits==16){int16_t value;memcpy(&value,p,2);return value/32768.0f;}
    if(bits==24){int32_t value=int32_t(uint32_t(p[0])<<8|uint32_t(p[1])<<16|uint32_t(p[2])<<24);return float(value/2147483648.0);}
    int32_t value;memcpy(&value,p,4);return float(value/2147483648.0);
}
static std::string Utf8(const wchar_t *value) {
    int length=WideCharToMultiByte(CP_UTF8,0,value,-1,nullptr,0,nullptr,nullptr);
    if(length<1)return {};
    std::string result(static_cast<size_t>(length),'\0');
    WideCharToMultiByte(CP_UTF8,0,value,-1,result.data(),length,nullptr,nullptr);
    result.pop_back();return result;
}
static void List(IMMDeviceEnumerator *enumerator,bool json) {
    ComPtr<IMMDeviceCollection> devices;Check(enumerator->EnumAudioEndpoints(eRender,DEVICE_STATE_ACTIVE,&devices),"list playback endpoints");
    UINT count=0;Check(devices->GetCount(&count),"endpoint count");
    if(json)std::cout<<"[";
    for(UINT i=0;i<count;++i) {
        ComPtr<IMMDevice> device;Check(devices->Item(i,&device),"endpoint");
        LPWSTR id=nullptr;Check(device->GetId(&id),"endpoint ID");
        ComPtr<IPropertyStore> properties;Check(device->OpenPropertyStore(STGM_READ,&properties),"properties");
        PROPVARIANT value;PropVariantInit(&value);properties->GetValue(PKEY_Device_FriendlyName,&value);
        const wchar_t *name=value.vt==VT_LPWSTR?value.pwszVal:L"(unnamed)";
        if(json){if(i)std::cout<<",";std::cout<<"{\"name\":"<<sony::jsonEscapeString(Utf8(name))<<",\"id\":"<<sony::jsonEscapeString(Utf8(id))<<"}";}
        else std::wcout<<name<<L"\n  "<<id<<L"\n";
        PropVariantClear(&value);CoTaskMemFree(id);
    }
    if(json)std::cout<<"]\n";
}
int wmain(int argc,wchar_t **argv) {
    std::wstring captureId,renderId;
    double seconds=30;
    bool list=false,jsonList=false;
    bool preserveBass=false;
    xm5::SpatialMode mode=xm5::SpatialMode::Fixed;
    try {
        for(int i=1;i<argc;++i) {
            std::wstring argument=argv[i];
            auto next=[&](){if(++i>=argc)throw std::runtime_error("Missing option value");return std::wstring(argv[i]);};
            if(argument==L"--capture-endpoint")captureId=next();
            else if(argument==L"--render-endpoint")renderId=next();
            else if(argument==L"--seconds"){auto value=next();size_t used=0;seconds=std::stod(value,&used);if(used!=value.size()||!std::isfinite(seconds)||seconds<0||seconds>86400)throw std::runtime_error("Invalid duration");}
            else if(argument==L"--preserve-bass")preserveBass=true;
            else if(argument==L"--mode") {
                auto value=next();
                if(value==L"fixed")mode=xm5::SpatialMode::Fixed;
                else if(value==L"head")mode=xm5::SpatialMode::HeadTracked;
                else if(value==L"bypass")mode=xm5::SpatialMode::Bypass;
                else throw std::runtime_error("Mode must be fixed, head or bypass");
            }else if(argument==L"--list")list=true;
            else if(argument==L"--list-json"){list=true;jsonList=true;}
            else if(argument==L"--help") {
                std::cout<<"xm5-spatial --list\nxm5-spatial --capture-endpoint ID --render-endpoint ID [--mode fixed|head|bypass] [--seconds N]\n"
                             "Optional --preserve-bass keeps bass head-relative below 200 Hz.\n"
                             "Captures playback-endpoint loopback, never microphone. Explicit distinct endpoints required.\n"
                             "Controls: B bypass, F fixed, H head tracked, R recenter, Q quit. Default 30s, 0 until stopped.\n";return 0;
            }else throw std::runtime_error("Unknown option; use --help");
        }
        ComScope com;Check(com.hr,"COM");
        ComPtr<IMMDeviceEnumerator> enumerator;Check(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&enumerator)),"enumerator");
        if(list){List(enumerator.Get(),jsonList);return 0;}
        if(captureId.empty()||renderId.empty()||_wcsicmp(captureId.c_str(),renderId.c_str())==0)
            throw std::runtime_error("Distinct explicit capture/render endpoint IDs are required (feedback prevention)");
        ComPtr<IMMDevice> inputDevice,outputDevice;
        Check(enumerator->GetDevice(captureId.c_str(),&inputDevice),"input endpoint");
        Check(enumerator->GetDevice(renderId.c_str(),&outputDevice),"output endpoint");
        ComPtr<IMMEndpoint> inputEndpoint,outputEndpoint;Check(inputDevice.As(&inputEndpoint),"input type");Check(outputDevice.As(&outputEndpoint),"output type");
        EDataFlow flow;Check(inputEndpoint->GetDataFlow(&flow),"input flow");if(flow!=eRender)throw std::runtime_error("Input must be a playback endpoint, not microphone/capture");
        Check(outputEndpoint->GetDataFlow(&flow),"output flow");if(flow!=eRender)throw std::runtime_error("Output must be a playback endpoint");
        ComPtr<IAudioEndpointVolume> master;
        Check(inputDevice->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,nullptr,&master),"input master volume");
        xm5::MasterVolume masterGain;
        float masterDb=0,masterScalar=0;BOOL masterMuted=TRUE;bool masterReadOk=false;
        auto readMaster=[&] {
            masterReadOk=SUCCEEDED(master->GetMasterVolumeLevel(&masterDb)) &&
                SUCCEEDED(master->GetMasterVolumeLevelScalar(&masterScalar)) && SUCCEEDED(master->GetMute(&masterMuted));
            masterGain.Update(masterDb,masterScalar,masterMuted!=FALSE,masterReadOk);
        };
        readMaster();if(!masterReadOk)throw std::runtime_error("Cannot read input volume/mute; route refused");
        Audio input,output;Check(inputDevice->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,&input.client),"input client");
        Check(outputDevice->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,&output.client),"output client");
        Format format;Check(input.client->GetMixFormat(&format.value),"input mix format");
        const auto &f=*format.value;bool floating=Floating(f);
        bool pcm=f.wFormatTag==WAVE_FORMAT_PCM || (f.wFormatTag==WAVE_FORMAT_EXTENSIBLE && f.cbSize>=22 &&
            IsEqualGUID(reinterpret_cast<WAVEFORMATEXTENSIBLE*>(format.value)->SubFormat,KSDATAFORMAT_SUBTYPE_PCM));
        if((!floating&&!pcm)||f.nChannels<1||f.nChannels>8||f.nSamplesPerSec<32000||f.nSamplesPerSec>96000||
           (floating&&f.wBitsPerSample!=32)||(!floating&&f.wBitsPerSample!=16&&f.wBitsPerSample!=24&&f.wBitsPerSample!=32)||
           f.nBlockAlign!=f.nChannels*(f.wBitsPerSample/8))throw std::runtime_error("Unsupported input PCM format");
        uint32_t mask=f.nChannels==1?4:f.nChannels==2?3:0;
        if(f.wFormatTag==WAVE_FORMAT_EXTENSIBLE && f.cbSize>=22)mask=reinterpret_cast<WAVEFORMATEXTENSIBLE*>(format.value)->dwChannelMask;
        xm5::SpatialRenderer renderer;std::string error;
        xm5::SpatialConfig config;config.rate=f.nSamplesPerSec;config.channels=f.nChannels;config.channelMask=mask;
        config.preserveBass=preserveBass;
        if(!renderer.Open(config,error))throw std::runtime_error(error);
        struct RouteInstance {HANDLE handle=nullptr;~RouteInstance(){if(handle)CloseHandle(handle);}} instance;
        instance.handle=CreateMutexW(nullptr,FALSE,L"Local\\Xm5LdacSpatialRoute");
        if(!instance.handle || GetLastError()==ERROR_ALREADY_EXISTS)throw std::runtime_error("Another spatial route is already running");
        Check(input.client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_LOOPBACK,1000000,0,format.value,nullptr),"initialize loopback");
        WAVEFORMATEX stereo{};stereo.wFormatTag=WAVE_FORMAT_IEEE_FLOAT;stereo.nChannels=2;stereo.nSamplesPerSec=f.nSamplesPerSec;
        stereo.wBitsPerSample=32;stereo.nBlockAlign=8;stereo.nAvgBytesPerSec=stereo.nSamplesPerSec*8;
        Check(output.client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM|AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,500000,0,&stereo,nullptr),"initialize output");
        ComPtr<IAudioCaptureClient> capture;ComPtr<IAudioRenderClient> render;
        Check(input.client->GetService(IID_PPV_ARGS(&capture)),"capture service");Check(output.client->GetService(IID_PPV_ARGS(&render)),"render service");
        UINT32 capacity=0;Check(output.client->GetBufferSize(&capacity),"render capacity");
        SetConsoleCtrlHandler(Stop,TRUE);
        xm5::LivePoseReader tracker;bool tracking=false;
        auto setMode=[&](xm5::SpatialMode next) {
            if(next==xm5::SpatialMode::HeadTracked&&!tracking) {
                tracking=tracker.Start(error);
                if(!tracking)std::cerr<<error<<"; using fixed orientation until tracking is available.\n";
            } else if(next!=xm5::SpatialMode::HeadTracked&&tracking){tracker.Stop();tracking=false;}
            mode=next;
        };
        setMode(mode);
        std::cout<<"HRTF: "<<renderer.Stats().hrtf<<"; "<<f.nChannels<<" channels at "<<f.nSamplesPerSec
                 <<" Hz; gain -18.06 dB. Source apps must play to the explicit capture endpoint.\n";
        DWORD task=0;Mmcss mmcss;mmcss.value=AvSetMmThreadCharacteristicsW(L"Audio",&task);
        TimerResolution timerResolution;
        Check(input.client->Start(),"start capture");
        bool playing=false;
        std::deque<float> fifo;
        std::vector<float> block,processed;
        double phase=0;
        uint64_t captured=0,submitted=0,discarded=0,underruns=0,gaps=0;
        using Clock=std::chrono::steady_clock;auto start=Clock::now(),report=start,volumePoll=start;
        while(!stopped) {
            auto now=Clock::now();if(seconds>0&&std::chrono::duration<double>(now-start).count()>=seconds)break;
            if(now-volumePoll>=std::chrono::milliseconds(20)){readMaster();volumePoll=now;}
            auto command=[&](char c){
                switch(c|0x20){case 'q':stopped=true;break;case 'b':setMode(xm5::SpatialMode::Bypass);break;
                case 'f':setMode(xm5::SpatialMode::Fixed);break;case 'h':setMode(xm5::SpatialMode::HeadTracked);break;case 'r':tracker.Recenter();break;}
            };
            HANDLE stdinHandle=GetStdHandle(STD_INPUT_HANDLE);
            if(GetFileType(stdinHandle)==FILE_TYPE_PIPE) {
                DWORD available=0;
                if(PeekNamedPipe(stdinHandle,nullptr,0,nullptr,&available,nullptr)) {
                    if(available){char commands[32];DWORD got=0;if(ReadFile(stdinHandle,commands,std::min<DWORD>(available,32),&got,nullptr))for(DWORD i=0;i<got;++i)command(commands[i]);}
                }else if(GetLastError()==ERROR_BROKEN_PIPE)stopped=true;
            }else if(_kbhit())command(static_cast<char>(_getch()));
            UINT32 pending=0;Check(capture->GetNextPacketSize(&pending),"capture pending");
            while(pending&&!stopped) {
                BYTE *data=nullptr;UINT32 frames=0;DWORD flags=0;
                Check(capture->GetBuffer(&data,&frames,&flags,nullptr,nullptr),"capture buffer");
                if(flags&AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY)++gaps;
                // Release the WASAPI buffer before any sensor or HRTF work.
                std::vector<float> inputSamples(size_t(frames)*f.nChannels);
                if(!(flags&AUDCLNT_BUFFERFLAGS_SILENT)) {
                    for(size_t i=0;i<inputSamples.size();++i)inputSamples[i]=Sample(data+i*(f.wBitsPerSample/8),f.wBitsPerSample,floating);
                }
                Check(capture->ReleaseBuffer(frames),"release capture");
                for(size_t offset=0;offset<frames;offset+=4096) {
                    size_t count=std::min(size_t(4096),size_t(frames)-offset);
                    auto pose=tracking?tracker.Snapshot(Clock::now()):xm5::Pose{};
                    if(!renderer.Process(inputSamples.data()+offset*f.nChannels,count,mode,pose,processed,error))throw std::runtime_error(error);
                    fifo.insert(fifo.end(),processed.begin(),processed.end());
                }
                captured+=frames;
                // Bound latency and recover explicitly from a stalled consumer.
                while(fifo.size()>size_t(f.nSamplesPerSec)/5*2){fifo.pop_front();fifo.pop_front();++discarded;phase=0;}
                Check(capture->GetNextPacketSize(&pending),"capture pending");
            }
            if(!playing&&fifo.size()>=size_t(f.nSamplesPerSec)/50*2) {
                Check(output.client->Start(),"start output");playing=true;
            }
            if(playing) {
                UINT32 padding=0;Check(output.client->GetCurrentPadding(&padding),"output padding");
                UINT32 available=capacity>padding?capacity-padding:0;
                // Maintain 10 ms at the output, rather than filling 50 ms or
                // imposing a per-pass cap that fails at a 15.6 ms timer tick.
                UINT32 targetPadding=static_cast<UINT32>(f.nSamplesPerSec/100);
                available=padding<targetPadding?std::min(available,targetPadding-padding):0;
                if(available) {
                    BYTE *data=nullptr;Check(render->GetBuffer(available,&data),"output buffer");
                    auto *values=reinterpret_cast<float*>(data);
                    double queued=double(fifo.size()/2);
                    double target=double(f.nSamplesPerSec)/100;
                    double step=1+std::clamp((queued-target)/double(f.nSamplesPerSec)*0.01,-0.0005,0.0005);
                    bool starved=false;
                    for(UINT32 i=0;i<available;++i) {
                        if(fifo.size()<4){values[2*i]=values[2*i+1]=0;starved=true;continue;}
                        float gain=masterGain.Next(f.nSamplesPerSec);
                        for(size_t ear=0;ear<2;++ear)values[2*i+ear]=gain*float(fifo[ear]*(1-phase)+fifo[2+ear]*phase);
                        phase+=step;
                        while(phase>=1&&fifo.size()>=2){fifo.pop_front();fifo.pop_front();phase-=1;}
                    }
                    if(starved)++underruns;
                    Check(render->ReleaseBuffer(available,0),"release output");submitted+=available;
                }
            }
            if(now-report>=std::chrono::seconds(2)) {
                auto currentPose=tracking?tracker.Snapshot(Clock::now()):xm5::Pose{};
                std::cout<<"{\"mode\":\""<<(mode==xm5::SpatialMode::Fixed?"fixed":mode==xm5::SpatialMode::HeadTracked?"head":"bypass")
                         <<"\",\"trackingFresh\":"<<(renderer.Stats().trackingFresh?"true":"false")
                         <<",\"trackingReports\":"<<currentPose.accepted<<",\"trackingRejected\":"<<currentPose.rejected
                         <<",\"trackingAgeMs\":"<<currentPose.ageMs<<",\"yaw\":"<<currentPose.sample.euler.yaw
                         <<",\"pitch\":"<<currentPose.sample.euler.pitch<<",\"roll\":"<<currentPose.sample.euler.roll
                         <<",\"captured\":"<<captured<<",\"submitted\":"<<submitted<<",\"queued\":"<<fifo.size()/2
                         <<",\"discarded\":"<<discarded<<",\"underruns\":"<<underruns<<",\"captureGaps\":"<<gaps
                         <<",\"masterDb\":"<<(std::isfinite(masterDb)?masterDb:0)
                         <<",\"masterScalar\":"<<(std::isfinite(masterScalar)?masterScalar:0)
                         <<",\"masterMuted\":"<<(masterMuted?"true":"false")
                         <<",\"masterReadOk\":"<<(masterReadOk?"true":"false")
                         <<",\"masterGain\":"<<masterGain.Target()
                         <<",\"preserveBass\":"<<(preserveBass?"true":"false")<<"}\n";
                std::cout.flush();report=now;
            }
            Sleep(2);
        }
        tracker.Stop();std::cout<<"Spatial route stopped; default Windows output was not changed.\n";
        return 0;
    }catch(const std::exception &error){std::cerr<<error.what()<<"\n";return 1;}
}
