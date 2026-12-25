#define NOMINMAX
#include <windows.h>
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include <iostream>
#include <cmath>
#include <vector>
using namespace Steinberg;
using namespace Steinberg::Vst;
int main(int argc,char** argv) {
    if(argc!=2) return 1;
    auto module=LoadLibraryA(argv[1]);
    if(!module) return 2;
    auto init=(bool(*)())GetProcAddress(module,"InitDll");
    if(!init || !init()) return 3;
    auto factory=((IPluginFactory*(*)())GetProcAddress(module,"GetPluginFactory"))();
    PClassInfo info{};
    if(factory->getClassInfo(0,&info)!=kResultOk) return 4;
    IComponent* plug=nullptr;
    if(factory->createInstance(info.cid,IComponent_iid,(void**)&plug)!=kResultOk) return 5;
    if(plug->initialize(nullptr)!=kResultOk) return 6;
    IAudioProcessor* audio=nullptr;
    if(plug->queryInterface(IAudioProcessor_iid,(void**)&audio)!=kResultOk) return 7;
    BusInfo bus{};
    if(plug->getBusCount(kAudio,kInput)!=1 ||
       plug->getBusInfo(kAudio,kInput,0,bus)!=kResultOk || bus.channelCount!=2) return 12;
    constexpr int ni=2;
    for(int no:{2,6,8}) {
        std::vector<double> left,right;
        for(int mode=0;mode<3;mode++) {
        std::cout<<ni<<" -> "<<no<<std::endl;
        SpeakerArrangement a=SpeakerArr::kStereo,mono=SpeakerArr::kMono;
        SpeakerArrangement b=no==2?SpeakerArr::kStereo:no==6?SpeakerArr::k51:SpeakerArr::k71CineSideFill;
        if(audio->setBusArrangements(&mono,1,&b,1)==kResultTrue) return 13;
        if(audio->setBusArrangements(&a,1,&b,1)!=kResultTrue) return 8;
        ProcessSetup setup{kRealtime,kSample64,128,48000};
        if(audio->setupProcessing(setup)!=kResultOk) return 9;
        plug->activateBus(kAudio,kInput,0,true);
        plug->activateBus(kAudio,kOutput,0,true);
        plug->setActive(true);
        audio->setProcessing(true);
        double x[2][128]{},y[8][128]{},*in[]={x[0],x[1]},*out[8],energy[8]{};
        for(int i=0;i<8;i++) out[i]=y[i];
        AudioBusBuffers src,dst;
        src.numChannels=ni; src.channelBuffers64=in;
        dst.numChannels=no; dst.channelBuffers64=out;
        ProcessData data;
        data.symbolicSampleSize=kSample64; data.numSamples=128;
        data.numInputs=data.numOutputs=1; data.inputs=&src; data.outputs=&dst;
        x[0][0]=mode==1?0:1;
        x[1][0]=mode==0?0:1;
        size_t pos=0;
        double difference=0;
        for(int j=0;j<96;j++) {
            if(audio->process(data)!=kResultOk) return 10;
            x[0][0]=x[1][0]=0;
            // Only measure the reverb tail, beyond the direct arrivals.
            if(j<32) continue;
            for(int c=0;c<no;c++) for(auto v:y[c]) {
                energy[c]+=v*v;
                if(mode==0) left.push_back(v);
                if(mode==1) right.push_back(v);
                if(mode==2) {
                    if(std::abs(v-left[pos]-right[pos])>1e-6) return 14;
                    difference+=std::abs(left[pos]-right[pos]);
                    ++pos;
                }
            }
        }
        for(int c=0;c<no;c++) if(!std::isfinite(energy[c]) || (c==3?energy[c]!=0:energy[c]<=0)) return 11;
        if(mode==2 && difference<1e-6) return 15;
        audio->setProcessing(false);
        plug->setActive(false);
        }
    }
    audio->release();
    plug->terminate();
    plug->release();
    factory->release();
    ((bool(*)())GetProcAddress(module,"ExitDll"))();
    FreeLibrary(module);
}
