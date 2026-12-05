#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <AL/al.h>
#include <AL/alc.h>
#include <AL/alext.h>
#include "renderer.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <deque>
#include <stdexcept>
#include <type_traits>

namespace xm5 {
namespace {
struct Biquad {
    double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
    void Configure(unsigned rate,bool high) {
        double k=std::tan(3.14159265358979323846*200/rate),n=1/(1+std::sqrt(2.0)*k+k*k);
        b0=(high?1:k*k)*n;b1=(high?-2:2)*b0;b2=b0;
        a1=2*(k*k-1)*n;a2=(1-std::sqrt(2.0)*k+k*k)*n;
    }
    float Process(float x) {
        double y=b0*x+z1;z1=b1*x-a1*y+z2;z2=b2*x-a2*y;return static_cast<float>(y);
    }
};
static void Downmix(uint32_t bit,float value,float &left,float &right) {
    switch(bit) {
    case 1:left+=value;break;case 2:right+=value;break;
    case 4:left+=value*0.7071f;right+=value*0.7071f;break;
    case 8:left+=value*0.25f;right+=value*0.25f;break;
    case 16:case 512:left+=value*0.5f;break;
    case 32:case 1024:right+=value*0.5f;break;
    }
}
struct Api {
    HMODULE module=nullptr;
#define FN(f) decltype(&f) f=nullptr
    FN(alcGetProcAddress); FN(alcIsExtensionPresent); FN(alcCreateContext);
    FN(alcMakeContextCurrent); FN(alcDestroyContext); FN(alcCloseDevice);
    FN(alcGetIntegerv); FN(alcGetString); FN(alcGetError);
    FN(alGenSources); FN(alDeleteSources); FN(alGenBuffers); FN(alDeleteBuffers);
    FN(alSourcei); FN(alSourcef); FN(alSource3f); FN(alSourcePlayv); FN(alSourceStopv);
    FN(alGetError); FN(alIsExtensionPresent); FN(alGetProcAddress); FN(alGetSourcei);
    FN(alDistanceModel);
#undef FN
    LPALCLOOPBACKOPENDEVICESOFT loopback=nullptr;
    LPALCRENDERSAMPLESSOFT render=nullptr;
    LPALBUFFERCALLBACKSOFT callback=nullptr;
    ~Api(){if(module)FreeLibrary(module);}
    template<class T> void Load(T &fn,const char *name) {
        fn=reinterpret_cast<T>(GetProcAddress(module,name));
        if(!fn)throw std::runtime_error(std::string("Missing OpenAL function: ")+name);
    }
    void Open() {
        wchar_t path[32768]{};
        DWORD n=GetModuleFileNameW(nullptr,path,32768);
        if(!n || n>=32768)throw std::runtime_error("Cannot resolve executable directory");
        std::wstring file(path,n); auto separator=file.find_last_of(L"\\/");
        if(separator==std::wstring::npos)throw std::runtime_error("Invalid executable directory");
        file.resize(separator+1); file+=L"soft_oal.dll";
        module=LoadLibraryExW(file.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!module)throw std::runtime_error("Missing or unloadable local soft_oal.dll; run spatial/restore-openal.ps1");
#define LOAD(f) Load(f,#f)
        LOAD(alcGetProcAddress);LOAD(alcIsExtensionPresent);LOAD(alcCreateContext);
        LOAD(alcMakeContextCurrent);LOAD(alcDestroyContext);LOAD(alcCloseDevice);
        LOAD(alcGetIntegerv);LOAD(alcGetString);LOAD(alcGetError);
        LOAD(alGenSources);LOAD(alDeleteSources);LOAD(alGenBuffers);LOAD(alDeleteBuffers);
        LOAD(alSourcei);LOAD(alSourcef);LOAD(alSource3f);LOAD(alSourcePlayv);LOAD(alSourceStopv);
        LOAD(alGetError);LOAD(alIsExtensionPresent);LOAD(alGetProcAddress);LOAD(alGetSourcei);LOAD(alDistanceModel);
#undef LOAD
        loopback=reinterpret_cast<LPALCLOOPBACKOPENDEVICESOFT>(alcGetProcAddress(nullptr,"alcLoopbackOpenDeviceSOFT"));
        render=reinterpret_cast<LPALCRENDERSAMPLESSOFT>(alcGetProcAddress(nullptr,"alcRenderSamplesSOFT"));
        if(!loopback||!render)throw std::runtime_error("OpenAL loopback extension unavailable");
    }
};
struct Channel {
    sony::Vec3 world{};
    uint32_t speakerBit=0;
    std::array<Biquad,2> low,high;
    bool lfe=false;
    std::deque<float> samples;
    size_t requested=0,starved=0;
    static ALsizei AL_APIENTRY Read(void *user,void *data,ALsizei bytes) noexcept {
        auto &channel=*static_cast<Channel*>(user);
        auto *output=static_cast<float*>(data);
        const size_t count=static_cast<size_t>(bytes)/sizeof(float);
        channel.requested=std::max(channel.requested,count);
        for(size_t i=0;i<count;++i) {
            if(channel.samples.empty())++channel.starved;
            output[i]=channel.samples.empty()?0:channel.samples.front();
            if(!channel.samples.empty())channel.samples.pop_front();
        }
        return bytes;
    }
};
sony::Vec3 Direction(double degrees) {
    const double angle=degrees*3.14159265358979323846/180;
    return {std::sin(angle),std::cos(angle),0};
}
sony::Vec3 Speaker(uint32_t bit) {
    switch(bit) {
    case 1:return Direction(-30); case 2:return Direction(30);
    case 4:case 8:return Direction(0);
    case 16:return Direction(-150); case 32:return Direction(150);
    case 512:return Direction(-90); case 1024:return Direction(90);
    default:throw std::runtime_error("Unsupported speaker mask; use stereo, 5.1 or 7.1");
    }
}
}
struct SpatialRenderer::Impl {
    Api api;
    ALCdevice *device=nullptr;
    ALCcontext *context=nullptr;
    SpatialConfig config;
    SpatialStats stats;
    std::vector<Channel> channels;
    std::vector<ALuint> sources,buffers;
    sony::Quaternion rotation{};
    float wet=1;
    float lfeState=0;
    std::deque<std::array<float,2>> bassSamples;
    bool opened=false;
    ~Impl() {
        if(context) {
            api.alcMakeContextCurrent(context);
            if(!sources.empty()){api.alSourceStopv(static_cast<ALsizei>(sources.size()),sources.data());api.alDeleteSources(static_cast<ALsizei>(sources.size()),sources.data());}
            if(!buffers.empty())api.alDeleteBuffers(static_cast<ALsizei>(buffers.size()),buffers.data());
            api.alcMakeContextCurrent(nullptr);api.alcDestroyContext(context);
        }
        if(device)api.alcCloseDevice(device);
    }
    void Check(const char *stage) {
        if(api.alGetError()!=AL_NO_ERROR)throw std::runtime_error(std::string("OpenAL error: ")+stage);
    }
};
SpatialRenderer::SpatialRenderer():impl_(std::make_unique<Impl>()){}
SpatialRenderer::~SpatialRenderer()=default;
const SpatialStats &SpatialRenderer::Stats() const{return impl_->stats;}
bool SpatialRenderer::Open(const SpatialConfig &config,std::string &error) {
    auto fresh=std::make_unique<Impl>();
    auto &s=*fresh;
    try {
        if(config.rate<32000 || config.rate>96000 || config.channels<1 || config.channels>8 ||
           !std::isfinite(config.gain) || config.gain<0 || config.gain>0.25f)
            throw std::runtime_error("Invalid spatial format/gain (32-96 kHz, 1-8 channels, gain <=0.25)");
        for(unsigned bit=0;bit<32;++bit)if(config.channelMask&(uint32_t(1)<<bit)) {
            Channel c;c.speakerBit=uint32_t(1)<<bit;c.world=Speaker(c.speakerBit);c.lfe=(bit==3);
            for(auto &filter:c.low)filter.Configure(config.rate,false);
            for(auto &filter:c.high)filter.Configure(config.rate,true);
            s.channels.push_back(std::move(c));
        }
        if(s.channels.size()!=config.channels)throw std::runtime_error("Channel count does not match speaker mask");
        s.config=config;s.api.Open();s.device=s.api.loopback(nullptr);
        // Fixed callback pre-roll plus nominal 1.5 ms HRTF alignment. Bass is
        // intentionally head-relative; only the high band rotates with pose.
        if(config.preserveBass)s.bassSamples.resize(128+(config.rate*3+1000)/2000);
        if(!s.device)throw std::runtime_error("Cannot open OpenAL loopback device");
        if(!s.api.alcIsExtensionPresent(s.device,"ALC_SOFT_HRTF"))throw std::runtime_error("HRTF extension unavailable");
        std::vector<ALCint> attributes{ALC_FORMAT_CHANNELS_SOFT,ALC_STEREO_SOFT,
            ALC_FORMAT_TYPE_SOFT,ALC_FLOAT_SOFT,ALC_FREQUENCY,static_cast<ALCint>(config.rate),
            ALC_HRTF_SOFT,ALC_TRUE};
        if(s.api.alcIsExtensionPresent(s.device,"ALC_SOFT_output_limiter")) {
            attributes.push_back(ALC_OUTPUT_LIMITER_SOFT);attributes.push_back(ALC_TRUE);
        }
        attributes.push_back(0);
        s.context=s.api.alcCreateContext(s.device,attributes.data());
        if(!s.context || !s.api.alcMakeContextCurrent(s.context))throw std::runtime_error("Cannot create HRTF context");
        ALCint enabled=0;s.api.alcGetIntegerv(s.device,ALC_HRTF_SOFT,1,&enabled);
        if(!enabled)throw std::runtime_error("OpenAL did not enable HRTF; refusing panning-only fallback");
        const char *name=s.api.alcGetString(s.device,ALC_HRTF_SPECIFIER_SOFT);
        s.stats.hrtf=name?name:"HRTF enabled";
        if(!s.api.alIsExtensionPresent("AL_SOFT_callback_buffer") || !s.api.alIsExtensionPresent("AL_EXT_FLOAT32"))
            throw std::runtime_error("OpenAL callback/float extension unavailable");
        s.api.callback=reinterpret_cast<LPALBUFFERCALLBACKSOFT>(s.api.alGetProcAddress("alBufferCallbackSOFT"));
        if(!s.api.callback)throw std::runtime_error("Missing OpenAL callback entry point");
        s.sources.resize(config.channels);s.buffers.resize(config.channels);
        s.api.alGenSources(static_cast<ALsizei>(config.channels),s.sources.data());
        s.api.alGenBuffers(static_cast<ALsizei>(config.channels),s.buffers.data());
        s.api.alDistanceModel(AL_NONE);
        for(unsigned i=0;i<config.channels;++i) {
            // OpenAL callback streams read ahead for resampling/mixer alignment.
            // A fixed pre-roll decouples that lookahead from caller packet size.
            s.channels[i].samples.assign(128,0.0f);
            s.api.callback(s.buffers[i],AL_FORMAT_MONO_FLOAT32,static_cast<ALsizei>(config.rate),Channel::Read,&s.channels[i]);
            s.api.alSourcei(s.sources[i],AL_BUFFER,static_cast<ALint>(s.buffers[i]));
            s.api.alSourcei(s.sources[i],AL_SOURCE_RELATIVE,AL_TRUE);
            s.api.alSourcef(s.sources[i],AL_ROLLOFF_FACTOR,0);
            s.api.alSourcef(s.sources[i],AL_GAIN,config.gain);
            if(s.channels[i].lfe && s.api.alIsExtensionPresent("AL_SOFT_source_spatialize"))
                s.api.alSourcei(s.sources[i],AL_SOURCE_SPATIALIZE_SOFT,AL_FALSE);
        }
        s.Check("create sources");s.api.alSourcePlayv(static_cast<ALsizei>(config.channels),s.sources.data());
        s.Check("start sources");s.opened=true;
        impl_=std::move(fresh);return true;
    }catch(const std::exception &e){error=e.what();return false;}
}
bool SpatialRenderer::Process(const float *input,size_t frames,SpatialMode mode,const Pose &pose,
                              std::vector<float> &stereo,std::string &error) {
    auto &s=*impl_;
    try {
        if(!s.opened || (!input && frames) || frames>4096)throw std::runtime_error("Invalid spatial input block");
        if(!frames){stereo.clear();return true;}
        if(!s.api.alcMakeContextCurrent(s.context))throw std::runtime_error("HRTF context lost");
        const double duration=static_cast<double>(frames)/s.config.rate;
        sony::Quaternion desired{};
        const auto &q=pose.sample.orientation;
        const double norm=std::hypot(std::hypot(q.w,q.x),std::hypot(q.y,q.z));
        s.stats.trackingFresh=mode==SpatialMode::HeadTracked && pose.fresh &&
            std::isfinite(norm) && norm>1e-8;
        if(s.stats.trackingFresh)desired=pose.sample.orientation;
        // Fresh movement uses 10 ms slew; mode/stale fallback remains gentler.
        // The tracker does not add a second report-rate-dependent low-pass.
        const double slew=s.stats.trackingFresh?0.01:0.05;
        s.rotation=sony::slerp(s.rotation,desired,1-std::exp(-duration/slew));
        Pose spatialPose;spatialPose.fresh=true;spatialPose.sample.orientation=s.rotation;
        std::vector<std::array<float,2>> bass(s.config.preserveBass?frames:0);
        for(unsigned channel=0;channel<s.config.channels;++channel) {
            auto &c=s.channels[channel];
            if(c.samples.size()>s.config.rate/5)throw std::runtime_error("Spatial renderer input queue exceeded 200 ms");
            for(size_t frame=0;frame<frames;++frame) {
                float value=input[frame*s.config.channels+channel];
                if(!std::isfinite(value)){value=0;++s.stats.invalidSamples;}
                value=std::clamp(value,-1.0f,1.0f);
                if(c.lfe) {
                    const float alpha=1-std::exp(-2*3.14159265f*120/s.config.rate);
                    s.lfeState+=alpha*(value-s.lfeState);value=s.lfeState*0.5f;
                }
                if(s.config.preserveBass) {
                    float low=c.lfe?s.lfeState:value,high=value;
                    for(auto &filter:c.low)low=filter.Process(low);
                    for(auto &filter:c.high)high=filter.Process(high);
                    Downmix(c.speakerBit,low,bass[frame][0],bass[frame][1]);
                    value=high;
                }
                c.samples.push_back(value);
            }
            auto position=WorldToListener(c.world,spatialPose);
            // Our X/right,Y/forward,Z/up -> OpenAL X/right,Y/up,Z/back.
            s.api.alSource3f(s.sources[channel],AL_POSITION,static_cast<float>(position.x),
                            static_cast<float>(position.z),static_cast<float>(-position.y));
        }
        s.Check("set source directions");
        stereo.resize(frames*2);s.api.render(s.device,stereo.data(),static_cast<ALCsizei>(frames));
        if(s.api.alcGetError(s.device)!=ALC_NO_ERROR)throw std::runtime_error("Loopback rendering failed");
        float target=mode==SpatialMode::Bypass?0.0f:1.0f;
        for(size_t frame=0;frame<frames;++frame) {
            std::array<float,2> directBass{};
            if(s.config.preserveBass) {
                s.bassSamples.push_back(bass[frame]);directBass=s.bassSamples.front();s.bassSamples.pop_front();
            }
            s.wet+=std::clamp(target-s.wet,-1.0f/(s.config.rate*0.03f),1.0f/(s.config.rate*0.03f));
            float left=0,right=0;
            unsigned index=0;
            for(unsigned bit=0;bit<32;++bit)if(s.config.channelMask&(uint32_t(1)<<bit)) {
                float value=input[frame*s.config.channels+index++];
                value=std::isfinite(value)?std::clamp(value,-1.0f,1.0f):0;
                Downmix(uint32_t(1)<<bit,value,left,right);
            }
            const float dry[2]{left*s.config.gain,right*s.config.gain};
            for(unsigned ear=0;ear<2;++ear) {
                float value=(stereo[2*frame+ear]+directBass[ear]*s.config.gain)*s.wet+dry[ear]*(1-s.wet);
                if(!std::isfinite(value)){value=0;++s.stats.invalidSamples;}
                if(std::fabs(value)>0.95f)++s.stats.limitedSamples;
                stereo[2*frame+ear]=std::clamp(value,-0.95f,0.95f);
            }
        }
        s.stats.callbackStarvation=0;
        for(const auto &channel:s.channels) {
            s.stats.maximumReadAhead=std::max(s.stats.maximumReadAhead,channel.requested);
            s.stats.callbackStarvation+=channel.starved;
        }
        s.stats.inputFrames+=frames;return true;
    }catch(const std::exception &e){error=e.what();stereo.assign(frames<=4096?frames*2:0,0);return false;}
}
} // namespace xm5
