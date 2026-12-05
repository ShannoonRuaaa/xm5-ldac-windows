#include "renderer.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <stdexcept>

static int checks=0,failures=0;
#define CHECK(c) do{++checks;if(!(c)){++failures;std::fprintf(stderr,"line %d: %s\n",__LINE__,#c);}}while(0)
struct Signal {double left=0,right=0;std::vector<float> pcm;};
static Signal Render(unsigned channel,xm5::SpatialConfig config,xm5::SpatialMode mode,
                     double yaw=0,bool fresh=true) {
    xm5::SpatialRenderer renderer;std::string error;
    if(!renderer.Open(config,error))throw std::runtime_error(error);
    CHECK(!renderer.Stats().hrtf.empty());
    Signal result;
    const size_t block=480;
    std::vector<float> input(block*config.channels),output;
    xm5::Pose pose;pose.fresh=fresh;
    pose.sample.orientation=sony::rotationVectorToQuaternion({0,0,yaw});
    for(size_t iteration=0;iteration<100;++iteration) {
        std::fill(input.begin(),input.end(),0.0f);
        for(size_t i=0;i<block;++i)input[i*config.channels+channel]=
            0.2f*static_cast<float>(std::sin(6.283185307179586*1000*(iteration*block+i)/config.rate));
        CHECK(renderer.Process(input.data(),block,mode,pose,output,error));
        CHECK(output.size()==block*2);
        for(size_t i=0;i<output.size();++i)CHECK(std::isfinite(output[i])&&std::fabs(output[i])<=0.95f);
        if(iteration>50)for(size_t i=0;i<block;++i) {
            result.left+=output[2*i]*output[2*i];result.right+=output[2*i+1]*output[2*i+1];
        }
        result.pcm.insert(result.pcm.end(),output.begin(),output.end());
    }
    CHECK(renderer.Stats().inputFrames==48000);
    return result;
}
int main() {
    try {
        auto impulse=[](size_t block) {
            xm5::SpatialRenderer renderer;std::string error;
            if(!renderer.Open({},error))throw std::runtime_error(error);
            std::vector<float> result;
            for(size_t pos=0;pos<9600;) {
                size_t count=std::min(block,size_t(9600)-pos);
                std::vector<float> input(count*2),output;
                if(pos<=1000 && pos+count>1000)input[(1000-pos)*2]=0.5f;
                if(!renderer.Process(input.data(),count,xm5::SpatialMode::Fixed,{},output,error))throw std::runtime_error(error);
                result.insert(result.end(),output.begin(),output.end());pos+=count;
            }
            std::printf("Block %zu: callback request %zu, starvation %llu\n",block,renderer.Stats().maximumReadAhead,renderer.Stats().callbackStarvation);
            CHECK(renderer.Stats().callbackStarvation==0);
            return result;
        };
        auto small=impulse(128),normal=impulse(480),large=impulse(1024),tiny=impulse(1),maximum=impulse(4096);
        double maxError=0;
        for(size_t i=0;i<small.size();++i)maxError=std::max(maxError,std::fabs(double(small[i]-normal[i])));
        for(size_t i=0;i<small.size();++i)maxError=std::max(maxError,std::fabs(double(small[i]-large[i])));
        for(size_t i=0;i<small.size();++i)maxError=std::max(maxError,std::fabs(double(small[i]-tiny[i])));
        for(size_t i=0;i<small.size();++i)maxError=std::max(maxError,std::fabs(double(small[i]-maximum[i])));
        std::printf("HRTF block-size impulse error %.9g\n",maxError);
        CHECK(maxError<1e-6);
        xm5::SpatialConfig stereo;
        auto left=Render(0,stereo,xm5::SpatialMode::Fixed);
        auto right=Render(1,stereo,xm5::SpatialMode::Fixed);
        std::printf("HRTF energy L-only %.6f/%.6f; R-only %.6f/%.6f\n",left.left,left.right,right.left,right.right);
        CHECK(left.left>left.right*1.1);CHECK(right.right>right.left*1.1);
        CHECK(left.left>0.01&&right.right>0.01);
        // A 90-degree head turn moves both virtual front speakers to the right.
        auto turned=Render(0,stereo,xm5::SpatialMode::HeadTracked,1.5707963267948966);
        CHECK(turned.right>turned.left*1.1);
        auto stale=Render(0,stereo,xm5::SpatialMode::HeadTracked,1.5707963267948966,false);
        CHECK(std::fabs(stale.left-left.left)<1e-7);
        auto fixed=Render(0,stereo,xm5::SpatialMode::Fixed,1.5707963267948966);
        CHECK(std::fabs(fixed.left-left.left)<1e-7); // fixed ignores head orientation
        auto bypass=Render(0,stereo,xm5::SpatialMode::Bypass);
        CHECK(bypass.left>0.01);CHECK(bypass.right<1e-9);
        xm5::SpatialConfig surround;surround.channels=8;surround.channelMask=0x63f;
        auto rear=Render(4,surround,xm5::SpatialMode::Fixed);
        CHECK(rear.left>rear.right*1.1);
        auto side=Render(7,surround,xm5::SpatialMode::Fixed);
        CHECK(side.right>side.left*1.1);
        xm5::SpatialRenderer renderer;std::string error;
        CHECK(renderer.Open(surround,error));
        std::vector<float> full(480*8,1),output;
        full[0]=std::numeric_limits<float>::quiet_NaN();
        full[1]=std::numeric_limits<float>::infinity();
        for(int i=0;i<20;++i) {
            CHECK(renderer.Process(full.data(),480,xm5::SpatialMode::Fixed,{},output,error));
            for(float value:output)CHECK(std::isfinite(value)&&std::fabs(value)<=0.95f);
        }
        CHECK(renderer.Stats().invalidSamples>=2);
        // A bad external pose must fall back rather than poison the HRTF
        // orientation and silence all subsequent audio until reinitialization.
        xm5::Pose invalidPose;invalidPose.fresh=true;
        invalidPose.sample.orientation.x=std::numeric_limits<double>::quiet_NaN();
        CHECK(renderer.Process(full.data(),480,xm5::SpatialMode::HeadTracked,invalidPose,output,error));
        CHECK(!renderer.Stats().trackingFresh);
        invalidPose.sample.orientation={0,0,0,0};
        CHECK(renderer.Process(full.data(),480,xm5::SpatialMode::HeadTracked,invalidPose,output,error));
        CHECK(!renderer.Stats().trackingFresh);
        invalidPose.sample.orientation={};
        CHECK(renderer.Process(full.data(),480,xm5::SpatialMode::HeadTracked,invalidPose,output,error));
        CHECK(renderer.Stats().trackingFresh);
        CHECK(!renderer.Process(nullptr,1,xm5::SpatialMode::Fixed,{},output,error));
        CHECK(!renderer.Process(full.data(),4097,xm5::SpatialMode::Fixed,{},output,error));
        xm5::SpatialConfig bad=stereo;bad.channelMask=0;CHECK(!renderer.Open(bad,error));
        bad=stereo;bad.gain=1;CHECK(!renderer.Open(bad,error));
        // Unknown masks must fail rather than silently assign the wrong speakers.
        bad=stereo;bad.channelMask=0x81;CHECK(!renderer.Open(bad,error));
    }catch(const std::exception &e){std::fprintf(stderr,"Renderer exception: %s\n",e.what());++failures;}
    std::printf("Spatial rendering: %d checks, %d failures\n",checks,failures);
    return failures?1:0;
}
