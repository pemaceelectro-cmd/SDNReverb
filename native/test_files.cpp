#include "Wave.h"
#include "Calibration.h"
#include <iostream>
using namespace sdn;
int main() {
    std::atomic<bool> cancel{false};
    auto p=presets[18];
    p.rt=.25;
    p.quality=0;
    p.cardioid=1;
    Wave w{"test-input.wav",22050,1,{1.f,0.f,.125f}};
    for(int nc:{2,6,8}) {
        auto path=files::path("test-"+std::to_string(nc)+".wav");
        if(files::exists(path)) return 1;
        double v=render(w,path,p,{},nc,cancel);
        if(!std::isfinite(v) || v<=0) return 2;
        if(nc==2) {
            Wave stereo=load(path);
            if(stereo.channels!=2 || stereo.frames()<=w.frames() || stereo.rate!=w.rate) return 3;
        }
        std::ifstream f(path,std::ios::binary);
        f.seekg(22);
        if(readLE(f,2)!=nc || readLE(f,4)!=w.rate) return 4;
        f.seekg(34);
        if(readLE(f,2)!=24) return 5;
        if(nc>2) {
            f.seekg(40);
            if(readLE(f,4)!=(nc==6?0x3f:0x63f)) return 6;
            f.seekg(68);
            unsigned any[8]{};
            while(f.peek()!=EOF) for(int c=0;c<nc;c++) any[c]|=readLE(f,3);
            for(int c=0;c<nc;c++) if((c==3)!=(any[c]==0)) return 7;
        }
        f.close();
        files::remove(path);
    }
    auto cal=calibrate(p,16000,1,2,{},cancel);
    if(cal.measured[3]<=0 || !std::isfinite(cal.measured[3])) return 8;
    std::cout<<"500 Hz RT60: "<<cal.measured[3]<<" s\n";
    p.count=12; p.quality=2; p.size={100,100,100};
    auto room=design(p,96000,2,8);
    if(room.degree!=11 || room.edges[131].from!=11) return 9;
    for(int i=0;i<132;i++) if(room.edges[room.edges[i].reverse].reverse!=i) return 10;
}
