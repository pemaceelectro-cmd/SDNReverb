#pragma once
#include "Engine.h"
#include <atomic>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <memory>
#include <string>
#include <cstring>

namespace sdn {
namespace files=std::filesystem;
struct Wave {
    files::path path;
    int rate=0, channels=0;
    std::vector<float> audio;
    size_t frames() const { return audio.size()/channels; }
};
inline uint32_t readLE(std::istream& f,int bytes) {
    uint32_t v=0;
    for(int i=0;i<bytes;i++) {
        int b=f.get();
        if(b<0) throw std::runtime_error("Truncated WAV");
        v|=uint32_t(b)<<(8*i);
    }
    return v;
}
inline Wave load(const files::path& path) {
    std::ifstream f(path,std::ios::binary);
    Wave w;
    w.path=path;
    if(readLE(f,4)!=0x46464952) throw std::runtime_error("Expected RIFF");
    readLE(f,4);
    if(readLE(f,4)!=0x45564157) throw std::runtime_error("Expected WAV");
    int type=0,bits=0,align=0;
    const auto length=files::file_size(path);
    while(f.peek()!=EOF) {
        auto id=readLE(f,4), size=readLE(f,4);
        uint64_t end=uint64_t(f.tellg())+size;
        if(end>length) throw std::runtime_error("Invalid WAV length");
        if(id==0x20746d66 && size>=16) {
            type=readLE(f,2); w.channels=readLE(f,2); w.rate=readLE(f,4);
            readLE(f,4); align=readLE(f,2); bits=readLE(f,2);
            if(type==65534 && size>=40) {
                f.seekg(8,std::ios::cur);
                type=readLE(f,2);
            }
        } else if(id==0x61746164) {
            if(w.channels<1 || w.channels>2 || w.rate<8000 || w.rate>192000 ||
               !((type==1 && (bits==8 || bits==16 || bits==24 || bits==32)) ||
                 (type==3 && (bits==32 || bits==64))) ||
               align!=w.channels*(bits/8) || size==0 || size%align)
                throw std::runtime_error("Choose mono/stereo PCM or float WAV, 8-192 kHz");
            w.audio.resize(size/(bits/8));
            for(auto& x:w.audio) {
                if(type==3) {
                    if(bits==32) f.read((char*)&x,4);
                    else { double v=0; f.read((char*)&v,8); x=float(v); }
                } else {
                    auto v=readLE(f,bits/8);
                    x=bits==8?(int(v)-128)/128.f:float(int32_t(v<<(32-bits))/2147483648.);
                }
                if(!f || !std::isfinite(x)) throw std::runtime_error("Invalid WAV samples");
            }
            return w;
        }
        f.seekg(end+(size&1));
    }
    throw std::runtime_error("No audio in WAV");
}
inline void put(std::ostream& f,uint32_t v,int n) {
    for(int i=0;i<n;++i) f.put(char(v>>(8*i)));
}
inline double render(const Wave& w,const files::path& path,Spec p,Controls controls,
                     int channels,const std::atomic<bool>& cancel) {
    if(files::exists(path) && files::equivalent(path,w.path))
        throw std::runtime_error("Choose a different file from the source");
    auto room=design(p,w.rate,w.channels,channels);
    Engine engine;
    engine.prepare(w.rate,room);
    int ap=0;
    for(int i=0;i<p.stages;i++) ap+=room.lengths[channels-1][i];
    double g=p.diffusion*controls.diffusion;
    double repeats=g>0?1+ceil(log(1e-5)/log(g)):1;
    double scale=*std::max_element(p.scale,p.scale+8);
    auto frames=w.frames()+size_t((1.5*p.rt*std::max(1.,scale)+
        2*std::hypot(p.size[0],p.size[1],p.size[2])/343)*w.rate+repeats*ap);
    uint64_t bytes=frames*channels*3;
    if(bytes>0xffffffffULL-60) throw std::runtime_error("Export exceeds RIFF 4 GB limit");
    auto temp=path;
    temp+=".sdn-part";
    if(files::exists(temp)) throw std::runtime_error("Temporary file already exists");
    double peak=0;
    try {
        std::ofstream f(temp,std::ios::binary);
        f.exceptions(std::ios::failbit|std::ios::badbit);
        f.write("RIFF",4); put(f,uint32_t(bytes)+(channels>2?60:36),4);
        f.write("WAVEfmt ",8); put(f,channels>2?40:16,4);
        put(f,channels>2?65534:1,2); put(f,channels,2);
        put(f,w.rate,4); put(f,w.rate*channels*3,4); put(f,channels*3,2); put(f,24,2);
        if(channels>2) {
            put(f,22,2); put(f,24,2); put(f,channels==6?0x3f:0x63f,4);
            put(f,1,4); put(f,0x00100000,4); put(f,0xaa000080,4); put(f,0x719b3800,4);
        }
        f.write("data",4); put(f,uint32_t(bytes),4);
        float input[2][512],output[8][512],*in[]={input[0],input[1]},*out[8];
        for(int c=0;c<channels;c++) out[c]=output[c];
        for(size_t t=0;t<frames;t+=512) {
            if(cancel) throw std::runtime_error("Export cancelled");
            int n=int(std::min<size_t>(512,frames-t));
            for(int i=0;i<n;i++) for(int c=0;c<w.channels;c++)
                in[c][i]=t+i<w.frames()?w.audio[(t+i)*w.channels+c]:0;
            engine.process(in,out,n,controls);
            for(int i=0;i<n;i++) for(int c=0;c<channels;c++) {
                double x=out[c][i];
                if(!std::isfinite(x)) throw std::runtime_error("Invalid DSP output");
                peak=std::max(peak,std::abs(x));
                put(f,int32_t(std::clamp(x*8388608.,-8388608.,8388607.)),3);
            }
        }
        f.close();
        files::rename(temp,path);
    } catch(...) {
        std::error_code ec;
        files::remove(temp,ec);
        throw;
    }
    return peak;
}
}
