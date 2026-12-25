#pragma once
#include "Engine.h"
#include <atomic>
#include <complex>
#include <stdexcept>

namespace sdn {
struct Calibration { Spec spec; std::array<double,8> measured; };

// Third-order Butterworth prototype transformed to an octave bandpass.
struct Bandpass {
    using C=std::complex<double>;
    C poles[6],state[6]{};
    double gain=1;
    Bandpass(double hz,double fs) {
        double lo=tan(3.141592653589793*hz/sqrt(2.)/fs);
        double hi=tan(3.141592653589793*hz*sqrt(2.)/fs);
        double bw=hi-lo;
        gain=bw*bw*bw;
        for(int i=0;i<3;i++) {
            C center=std::polar(.5*bw,(i+2)*3.141592653589793/3);
            C delta=std::sqrt(center*center-lo*hi);
            for(int j=0;j<2;j++) {
                C p=center+(j?delta:-delta);
                poles[2*i+j]=(1.+p)/(1.-p);
                gain/=std::abs(1.-p);
            }
        }
    }
    double tick(double input) {
        C x=input*gain;
        for(int i=0;i<6;i++) {
            C y=x+state[i];
            state[i]=poles[i]*y+(i%2?x:-x);
            x=y;
        }
        return x.real();
    }
};
inline Calibration calibrate(Spec p,int fs,int ns,int nc,Controls controls,
                              const std::atomic<bool>& cancel) {
    constexpr double bands[]={63,125,250,500,1000,2000,4000,8000};
    int n=int(fs*std::clamp(p.rt*2.5,2.,30.));
    controls.wet=-p.wet; controls.output=-p.output; controls.spatial=0;
    std::array<double,8> result{};
    for(int pass=0;pass<=3;pass++) {
        auto room=design(p,fs,ns,nc);
        std::vector<std::array<float,8>> energy(n);
        for(int k=0;k<ns;k++) {
            Engine engine;
            engine.prepare(fs,room);
            std::vector<Bandpass> filters;
            for(int c=0;c<nc;c++) for(auto hz:bands)
                filters.emplace_back(std::min(hz,fs*.33),fs);
            float input[2][256]{},output[8][256],*in[]={input[0],input[1]},*out[8];
            for(int c=0;c<nc;c++) out[c]=output[c];
            in[k][0]=1;
            for(int t=0;t<n;t+=256) {
                if(cancel) throw std::runtime_error("Calibration cancelled");
                int count=std::min(n-t,256);
                engine.process(in,out,count,controls);
                in[k][0]=0;
                for(int c=0;c<nc;c++) for(int b=0;b<8;b++) {
                    if(bands[b]*sqrt(2.)>=fs*.48) continue;
                    auto& filter=filters[c*8+b];
                    for(int i=0;i<count;i++) {
                        double y=filter.tick(out[c][i]);
                        energy[t+i][b]+=float(y*y);
                    }
                }
            }
        }
        bool done=true;
        for(int b=0;b<8;b++) {
            double total=0,sum=0,x=0,y=0,xx=0,xy=0,yy=0,m=0;
            for(auto& row:energy) total+=row[b];
            result[b]=0;
            if(total<=1e-30) continue;
            for(int t=n-1;t>=0;t--) {
                sum+=energy[t][b];
                double db=10*log10(std::max(sum,1e-30)/total);
                if(db<-25 || db>-5) continue;
                double time=double(t)/fs;
                m++; x+=time; y+=db; xx+=time*time; xy+=time*db; yy+=db*db;
            }
            if(m<20) continue;
            double cov=m*xy-x*y,var=m*xx-x*x;
            if(cov>=0 || cov*cov<=.90*var*(m*yy-y*y)) continue;
            result[b]=-60*var/cov;
            double ratio=p.rt*p.ratios[b]/result[b];
            if(std::abs(ratio-1)>=.05) done=false;
        }
        if(done || pass==3) break;
        for(int b=0;b<8;b++) if(result[b]>0) {
            double factor=std::clamp(p.rt*p.ratios[b]/result[b],.5,2.);
            p.scale[b]=std::clamp(p.scale[b]*pow(factor,.7),.2,4.);
        }
    }
    return {p,result};
}
}
