// Manual hardware test: keep a WASAPI stream open across silence and quiet tones.
// Pass an explicit render endpoint ID. Never change the default audio device.
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <wrl/client.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <stdexcept>

using Microsoft::WRL::ComPtr;
static void Check(HRESULT hr, const char *what)
{
    if (FAILED(hr)) {
        char error[128];
        sprintf_s(error, "%s: 0x%08lX", what, static_cast<unsigned long>(hr));
        throw std::runtime_error(error);
    }
}

int wmain(int argc, wchar_t **argv)
{
    if (argc != 2) return 2;
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr)) return 1;
    int result = 0;
    try {
        ComPtr<IMMDeviceEnumerator> devices;
        ComPtr<IMMDevice> device;
        ComPtr<IAudioClient> client;
        ComPtr<IAudioRenderClient> render;
        Check(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                               IID_PPV_ARGS(&devices)), "enumerator");
        Check(devices->GetDevice(argv[1], &device), "explicit endpoint");
        Check(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                               reinterpret_cast<void **>(client.GetAddressOf())), "audio client");
        WAVEFORMATEX format{};
        format.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
        format.nChannels = 2;
        format.nSamplesPerSec = 48000;
        format.wBitsPerSample = 32;
        format.nBlockAlign = 8;
        format.nAvgBytesPerSec = 384000;
        Check(client->Initialize(AUDCLNT_SHAREMODE_SHARED,
              AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY,
              1000000, 0, &format, nullptr), "initialize");
        Check(client->GetService(IID_PPV_ARGS(&render)), "render client");
        UINT32 capacity = 0;
        Check(client->GetBufferSize(&capacity), "capacity");
        const UINT64 total = 22 * 48000;
        UINT64 submitted = 0;
        bool started = false;
        struct Stop { IAudioClient *client; ~Stop() { client->Stop(); } } stop{client.Get()};
        auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (submitted < total) {
            if (std::chrono::steady_clock::now() >= deadline)
                throw std::runtime_error("render timeout");
            UINT32 padding = 0;
            Check(client->GetCurrentPadding(&padding), "padding");
            UINT32 count = capacity - padding;
            if (count > total - submitted) count = static_cast<UINT32>(total - submitted);
            if (count) {
                BYTE *data = nullptr;
                Check(render->GetBuffer(count, &data), "buffer");
                float *samples = reinterpret_cast<float *>(data);
                for (UINT32 i = 0; i < count; ++i) {
                    const double t = static_cast<double>(submitted + i) / 48000;
                    bool tone = (t >= 4 && t < 7) || (t >= 13 && t < 16);
                    float v = tone ? static_cast<float>(0.003 * std::sin(6.283185307179586 * 440 * t)) : 0.0f;
                    samples[2 * i] = samples[2 * i + 1] = v;
                }
                Check(render->ReleaseBuffer(count, 0), "release");
                submitted += count;
                if (!started) { Check(client->Start(), "start"); started = true; }
            }
            Sleep(5);
        }
        Sleep(150);
        printf("submitted %llu frames; open stream: silence 0-4s, quiet tone 4-7s, silence 7-13s, quiet tone 13-16s, silence 16-22s\n", submitted);
    } catch (const std::exception &error) {
        fprintf(stderr, "%s\n", error.what()); result = 1;
    }
    CoUninitialize();
    return result;
}
