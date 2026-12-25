#pragma once
#include "Designer.h"
#ifdef APP_API
#include "Wave.h"
#endif
#include "Calibration.h"
#include <future>
#include <mutex>
#include <sstream>
#include <iomanip>
#include "IPlug_include_in_plug_hdr.h"
using namespace iplug;
using namespace igraphics;

enum Params {
    RoomIndex, WetTrim, Master, Early, Late, Direct, Diffusion, Spatial, Motion,
    Decay, WidthM, DepthM, HeightM, Angle, Spacing, Pattern, Nodes, Quality,
    Spin, Wander, Stages, Delay1, Delay2, Delay3, Delay4,
    Position, Absorb=Position+9, ScaleBand=Absorb+48, FileLayout=ScaleBand+8,
    EditBase, Count
};

class SDNReverb final : public Plugin {
public:
    explicit SDNReverb(const InstanceInfo& info);
    ~SDNReverb() override;
    void OnReset() override;
    void ProcessBlock(sample** inputs, sample** outputs, int frames) override;
    void OnIdle() override;
    void OnParamChangeUI(int idx,EParamSource source) override;
    sdn::Spec settings();
    void setUI(int idx,double value);
private:
    sdn::Controls mix();
    void layout(IGraphics* g);
    void loadPreset(int idx);
    void runJob(int job);
    double value(int i) { return GetParam(i)->Value(); }
    sdn::Engine engine;
    sdn::Designer designer;
    sdn::Room result{};
    bool prepared=false;
    std::atomic<float> peak{0};
    std::atomic<bool> cancel{false},finished{false};
    std::future<std::string> job;
    std::string status="Ready";
#ifdef APP_API
    std::shared_ptr<sdn::Wave> wave;
    std::mutex playback;
    bool playing=false,restart=false,live=false;
    double cursor=0;
#endif
    sdn::Calibration calibration{};
    std::array<double,Count> snapshot{};
    bool calibrating=false;
};
