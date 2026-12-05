// Manual quiet surround-channel probe, never an unattended CTest.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <ksmedia.h>
#include <wrl/client.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <stdexcept>
using Microsoft::WRL::ComPtr;
static void Check(HRESULT hr,const char *what){if(FAILED(hr)){char message[140];sprintf_s(message,"%s: 0x%08lX",what,static_cast<unsigned long>(hr));throw std::runtime_error(message);}}
int wmain(int argc,wchar_t **argv) {
    bool front=argc==3&&wcscmp(argv[2],L"--front")==0;
    if(argc!=2&&!front)return 2;
    HRESULT init=CoInitializeEx(nullptr,COINIT_MULTITHREADED);if(FAILED(init))return 1;
    int result=0;
    try {
        ComPtr<IMMDeviceEnumerator> devices;ComPtr<IMMDevice> device;ComPtr<IAudioClient> client;ComPtr<IAudioRenderClient> render;
        Check(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&devices)),"enumerator");
        Check(devices->GetDevice(argv[1],&device),"endpoint");
        Check(device->Activate(__uuidof(IAudioClient),CLSCTX_ALL,nullptr,&client),"client");
        WAVEFORMATEX *mix=nullptr;Check(client->GetMixFormat(&mix),"mix format");
        WAVEFORMATEXTENSIBLE format{};
        format.Format.wFormatTag=WAVE_FORMAT_EXTENSIBLE;format.Format.cbSize=22;
        format.Format.nChannels=mix->nChannels;format.Format.nSamplesPerSec=mix->nSamplesPerSec;
        format.Format.wBitsPerSample=32;format.Format.nBlockAlign=WORD(mix->nChannels*4);
        format.Format.nAvgBytesPerSec=mix->nSamplesPerSec*format.Format.nBlockAlign;
        format.Samples.wValidBitsPerSample=32;format.SubFormat=KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;
        format.dwChannelMask=mix->wFormatTag==WAVE_FORMAT_EXTENSIBLE&&mix->cbSize>=22?
            reinterpret_cast<WAVEFORMATEXTENSIBLE*>(mix)->dwChannelMask:3;
        CoTaskMemFree(mix);
        if(format.Format.nChannels!=8 || format.dwChannelMask!=0x63f)throw std::runtime_error("Manual surround probe requires 7.1 mask 0x63f; it does not reconfigure Windows");
        Check(client->Initialize(AUDCLNT_SHAREMODE_SHARED,AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM|AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
              1000000,0,&format.Format,nullptr),"initialize");
        Check(client->GetService(IID_PPV_ARGS(&render)),"render");UINT32 capacity=0;Check(client->GetBufferSize(&capacity),"capacity");
        struct Stop{IAudioClient *client;~Stop(){client->Stop();}} stop{client.Get()};
        uint64_t submitted=0,total=uint64_t(format.Format.nSamplesPerSec)*(front?20:14);
        const unsigned channelOrder[5]{0,2,1,4,5};
        bool started=false;auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(27);
        while(submitted<total) {
            if(std::chrono::steady_clock::now()>deadline)throw std::runtime_error("probe timeout");
            UINT32 padding=0;Check(client->GetCurrentPadding(&padding),"padding");
            UINT32 frames=static_cast<UINT32>(std::min(uint64_t(capacity-padding),total-submitted));
            if(frames) {
                BYTE *buffer=nullptr;Check(render->GetBuffer(frames,&buffer),"buffer");auto *samples=reinterpret_cast<float*>(buffer);
                std::fill(samples,samples+size_t(frames)*8,0.0f);
                for(UINT32 i=0;i<frames;++i) {
                    double t=double(submitted+i)/format.Format.nSamplesPerSec-1;
                    if(t<0||t>=(front?18:12))continue;
                    if(front) {
                        float fade=float(std::min({1.0,t/0.02,(18-t)/0.02}));
                        samples[size_t(i)*8+2]=fade*0.0075f*float(std::sin(6.283185307179586*700*t)+std::sin(6.283185307179586*2400*t));
                        continue;
                    }
                    unsigned segment=unsigned(t/2.4);double local=t-segment*2.4;
                    if(segment>=5||local>=2)continue;
                    float fade=float(std::min({1.0,local/0.02,(2-local)/0.02}));
                    samples[size_t(i)*8+channelOrder[segment]]=fade*0.0075f*float(std::sin(6.283185307179586*700*t)+std::sin(6.283185307179586*2400*t));
                }
                Check(render->ReleaseBuffer(frames,0),"release");submitted+=frames;
                if(!started){Check(client->Start(),"start");started=true;}
            }
            Sleep(3);
        }
        Sleep(150);
        std::printf("Surround probe complete: FL, center, FR, rear-left, rear-right; %llu frames\n",submitted);
    }catch(const std::exception &e){std::fprintf(stderr,"%s\n",e.what());result=1;}
    CoUninitialize();return result;
}
