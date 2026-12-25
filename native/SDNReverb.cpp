#include "SDNReverb.h"
#include "IPlug_include_in_plug_src.h"
#include "IControls.h"

static constexpr int counts[]={6,8,12};
static constexpr int channels[]={2,6,8};
static constexpr const char* frequencies[]={"63","125","250","500","1k","2k","4k","8k"};
static constexpr const char* walls[]={"Left","Right","Front","Back","Floor","Ceiling"};
static constexpr int MapTag=700, StatusTag=701, PeakTag=702;

SDNReverb::SDNReverb(const InstanceInfo& info) : iplug::Plugin(info, MakeConfig(Count, 1)) {
    const auto& p=sdn::presets[4];
    GetParam(RoomIndex)->InitEnum("Room",4,sdn::roomCount);
    for(int i=0;i<sdn::roomCount;i++) GetParam(RoomIndex)->SetDisplayText(i,sdn::presets[i].name);
    auto param=[&](int i,const char* name,double v,double lo,double hi,double step,const char* unit="") {
        GetParam(i)->InitDouble(name,v,lo,hi,step,unit);
    };
    const char* labels[]={"Wet trim","Output trim","Early trim","Late trim","Direct trim"};
    for(int i=WetTrim;i<=Direct;i++) param(i,labels[i-1],0,-60,i==WetTrim?30:24,.01,"dB");
    param(Diffusion,"Diffusion gain",p.diffusion,0,.85,.001);
    param(Spatial,"Spatial dry",100,0,100,.1,"%");
    param(Motion,"Motion",100,0,100,.1,"%");
    param(Decay,"RT60",p.rt,.1,30,.001,"s");
    const char* dims[]={"Width","Depth","Height"};
    for(int i=0;i<3;i++) param(WidthM+i,dims[i],p.size[i],2,100,.01,"m");
    param(Angle,"Orientation",p.angle,-180,180,.1,"deg");
    param(Spacing,"Mic spacing",p.width,0,3,.001,"m");
    GetParam(Pattern)->InitEnum("Microphones",0,{"Omni","Cardioid"});
    GetParam(Nodes)->InitEnum("Junctions",1,{"6","8","12"});
    GetParam(Quality)->InitEnum("Quality",1,{"Eco","Standard","High"});
    param(Spin,"Spin",p.spin,0,2,.001,"samples");
    param(Wander,"Wander",p.wander,0,2,.001,"samples");
    GetParam(Stages)->InitEnum("All-pass stages",p.stages,{"Off","1","2","3","4"});
    for(int i=0;i<4;i++) param(Delay1+i,("Delay "+std::to_string(i+1)).c_str(),p.ms[i],.5,80,.01,"ms");
    const char* coords[]={"Left X","Left Y","Left Z","Right X","Right Y","Right Z","Listener X","Listener Y","Listener Z"};
    for(int i=0;i<9;i++) param(Position+i,coords[i],100*p.position[i/3][i%3],0,100,.00001,"%");
    for(int i=0;i<48;i++) {
        auto name=std::string(walls[i/8])+" "+frequencies[i%8]+" Hz";
        param(Absorb+i,name.c_str(),p.absorption[i/8][i%8],0,.99,.00001);
    }
    for(int i=0;i<8;i++) param(ScaleBand+i,(std::string(frequencies[i])+" Hz").c_str(),p.scale[i],.2,4,.00001);
    GetParam(FileLayout)->InitEnum("Output",0,{"Stereo","5.1","7.1"});
    GetParam(EditBase)->InitInt("Edited room",4,0,23);
    mMakeGraphicsFunc=[&] {
        return MakeGraphics(*this,PLUG_WIDTH,PLUG_HEIGHT,PLUG_FPS,GetScaleForScreen(PLUG_WIDTH,PLUG_HEIGHT));
    };
    mLayoutFunc=[this](IGraphics* g) { layout(g); };
}

SDNReverb::~SDNReverb() {
    cancel=true;
    if(job.valid()) job.wait();
}

void SDNReverb::setUI(int i,double v) {
    double norm=GetParam(i)->ToNormalized(v);
    BeginInformHostOfParamChangeFromUI(i);
    SendParameterValueFromUI(i,norm);
    EndInformHostOfParamChangeFromUI(i);
    SendParameterValueFromDelegate(i,norm,true);
}

void SDNReverb::loadPreset(int idx) {
    auto& p=sdn::presets[idx];
    for(int i=WetTrim;i<=Direct;i++) setUI(i,0);
    setUI(Diffusion,p.diffusion); setUI(Spatial,100); setUI(Motion,100);
    setUI(Decay,p.rt); setUI(Angle,p.angle); setUI(Spacing,p.width);
    setUI(Pattern,p.cardioid); setUI(Quality,p.quality);
    setUI(Nodes,p.count==6?0:p.count==8?1:2);
    setUI(Spin,p.spin); setUI(Wander,p.wander); setUI(Stages,p.stages);
    for(int i=0;i<3;i++) setUI(WidthM+i,p.size[i]);
    for(int i=0;i<4;i++) setUI(Delay1+i,p.ms[i]);
    for(int i=0;i<9;i++) setUI(Position+i,100*p.position[i/3][i%3]);
    for(int i=0;i<48;i++) setUI(Absorb+i,p.absorption[i/8][i%8]);
    for(int i=0;i<8;i++) setUI(ScaleBand+i,p.scale[i]);
    setUI(EditBase,idx);
}

void SDNReverb::OnParamChangeUI(int idx,EParamSource source) {
    if(idx==RoomIndex && source==EParamSource::kUI) loadPreset(int(value(idx)));
    if(auto* g=GetUI()) if(auto* map=g->GetControlWithTag(MapTag)) map->SetDirty(false);
}

sdn::Spec SDNReverb::settings() {
    int index=int(value(RoomIndex));
    auto p=sdn::presets[index];
    if(int(value(EditBase))!=index) return p;
    p.rt=value(Decay); p.angle=value(Angle); p.width=value(Spacing);
    p.spin=value(Spin); p.wander=value(Wander);
    p.count=counts[int(value(Nodes))]; p.quality=int(value(Quality));
    p.cardioid=int(value(Pattern)); p.stages=int(value(Stages));
    for(int i=0;i<3;i++) p.size[i]=value(WidthM+i);
    for(int i=0;i<4;i++) p.ms[i]=value(Delay1+i);
    for(int i=0;i<9;i++) p.position[i/3][i%3]=value(Position+i)*.01;
    for(int i=0;i<48;i++) p.absorption[i/8][i%8]=value(Absorb+i);
    for(int i=0;i<8;i++) p.scale[i]=value(ScaleBand+i);
    return p;
}
sdn::Controls SDNReverb::mix() {
    auto& p=sdn::presets[int(value(RoomIndex))];
    return {std::min(value(WetTrim),12-p.wet),std::min(value(Master),12-p.output),
            value(Early),value(Late),value(Direct),
            value(EditBase)==value(RoomIndex)?value(Diffusion)/p.diffusion:1,
            value(Spatial)*.01,value(Motion)*.01};
}

void SDNReverb::OnReset() {
    double fs=GetSampleRate();
    prepared=fs>=8000 && fs<=192000;
    if(!prepared) return;
    auto p=settings();
    int ni=NInChansConnected()==1?1:2, no=NOutChansConnected();
    if(no!=6 && no!=8) no=2;
    designer.submit(p,fs,ni,no,true);
    engine.prepare(fs,sdn::design(p,fs,ni,no));
    SetTailSize(int(fs*std::max(30.,p.rt*6+4)));
}

void SDNReverb::ProcessBlock(sample** in,sample** out,int frames) {
    int ni=NInChansConnected(),no=NOutChansConnected();
#ifdef VST3_API
    const bool validInput=ni==2;
#else
    const bool validInput=ni==1 || ni==2;
#endif
    if(!prepared || !validInput || (no!=2 && no!=6 && no!=8)) {
        for(int c=0;c<no;c++) std::fill_n(out[c],frames,0);
        return;
    }
    auto p=settings();
    auto controls=mix();
    double fs=GetSampleRate();
#ifdef APP_API
    int selected=std::min(no,channels[int(value(FileLayout))]);
    for(int c=selected;c<no;c++) std::fill_n(out[c],frames,0);
    no=selected;
    std::unique_lock<std::mutex> lock(playback,std::try_to_lock);
    if(!lock.owns_lock() || (!live && !playing)) {
        if(lock.owns_lock()) {
            designer.submit(p,fs,ni,no);
            if(designer.take(result)) {
                result.inputs=ni; result.outputs=no;
                sdn::geometry(result,p,fs);
                engine.replace(result);
            }
        }
        for(int c=0;c<no;c++) std::fill_n(out[c],frames,0);
        peak.store(0);
        return;
    }
    bool file=playing && wave;
    if(live && restart) { engine.restart(); restart=false; }
    if(file) ni=wave->channels;
#endif
    if(engine.channels()!=no || engine.sources()!=ni) engine.route(ni,no,p);
    bool offline=GetRenderingOffline();
    bool changed=designer.submit(p,fs,ni,no,offline);
    if(offline && changed) engine.change(sdn::design(p,fs,ni,no));
    if(designer.take(result)) {
        result.inputs=ni;
        result.outputs=no;
        sdn::geometry(result,p,fs);
        engine.change(result);
    }
    engine.position(p);
#ifdef APP_API
    if(file) {
        if(restart) { engine.restart(); restart=false; }
        sample data[2][512],*input[]={data[0],data[1]};
        for(int t=0;t<frames;t+=512) {
            int n=std::min(512,frames-t);
            for(int j=0;j<n;j++,cursor+=wave->rate/fs) {
                size_t k=size_t(cursor);
                for(int c=0;c<ni;c++) {
                    double a=k<wave->frames()?wave->audio[k*ni+c]:0;
                    double b=k+1<wave->frames()?wave->audio[(k+1)*ni+c]:0;
                    input[c][j]=a+(cursor-k)*(b-a);
                }
            }
            sample* dest[8];
            for(int c=0;c<no;c++) dest[c]=out[c]+t;
            engine.process(input,dest,n,controls);
        }
        if(cursor>wave->frames()+wave->rate*(6*p.rt+5)) {
            playing=false;
            finished=true;
        }
    } else
#endif
    engine.process(in,out,frames,controls);
    float v=0;
    for(int c=0;c<no;c++) for(int t=0;t<frames;t++) v=std::max(v,float(std::abs(out[c][t])));
    peak.store(std::max(v,peak.load()));
}

#include "Editor.inc"
#include "Jobs.inc"
