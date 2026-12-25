#pragma once
#include "Bank.h"
#include <algorithm>
#include <cmath>
#include <vector>
#include <cstdint>

namespace sdn {
struct Controls {
    double wet = 0, output = 0, early = 0, late = 0, direct = 0;
    double diffusion = 1, spatial = 1, motion = 1;
};

class Engine {
    struct Line {
        std::vector<float> data;
        unsigned mask = 0;
        void prepare(double capacity) {
            unsigned size = 8;
            while (size < capacity + 8) size *= 2;
            data.resize(size);
            mask = size - 1;
        }
        // Age also invalidates the old room's samples without clearing large buffers.
        double read(uint64_t age, unsigned delay) const {
            return age < delay ? 0 : data[(age-delay) & mask];
        }
        void write(uint64_t age, double value) { data[age & mask] = float(value); }
        double tap(uint64_t age, Path p,bool cubic) const {
            unsigned k = unsigned(p.delay);
            double f = p.delay-k, a = read(age,k-1), b = read(age,k);
            double c = read(age,k+1), d = read(age,k+2);
            if(!cubic) return p.gain*(b+f*(c-b));
            return p.gain*(b+f*((-a/3-b/2+c-d/6)+f*((a/2-b+c/2)+f*(-a/6+b/2-c/2+d/6))));
        }
    };
    struct State {
        double z[7][2][2]{}, mod = 0, step = 0;
        double filter(double x, const Edge& edge, const Room& room) {
            for (int b=0; b<7; ++b) {
                auto a = room.poles[b];
                auto g = edge.b[b];
                for (auto& s : z[b]) {
                    double y = g[0]*x+s[0];
                    s[0] = g[1]*x-a[0]*y+s[1];
                    s[1] = g[2]*x-a[1]*y;
                    x = y;
                }
            }
            return x*edge.b[7][0];
        }
    };
    Line source[2], early[12], late[12], links[132], ap[8][4];
    State state[132];
    Room room{}, next{};
    bool changing=false;
    int morph=0;
    Path send[2][12]{}, receive[8][12]{}, directPath[8][2]{};
    Path glide(Path& a,Path b) {
        a.delay+=smooth*(b.delay-a.delay);
        a.gain+=smooth*(b.gain-a.gain);
        return a;
    }
    uint64_t age = 0;
    double fs = 0, smooth = 0, fade = 1;
    double current[8]{}, target[8]{};
    static double gain(double db) { return std::pow(10., db/20); }

    void select(const Room& r) {
        room=r;
        morph=0;
        for(int i=0;i<2;i++) std::copy_n(r.send[i],12,send[i]);
        for(int i=0;i<8;i++) {
            std::copy_n(r.receive[i],12,receive[i]);
            std::copy_n(r.dry[i],2,directPath[i]);
        }
        age = 0;
        for (int e=0; e<r.count*r.degree; ++e) {
            state[e] = {};
            state[e].mod = r.edges[e].modulation;
        }
    }
public:
    bool prepare(double rate,const Room& initial) {
        if(rate<8000 || rate>192000) return false;
        select(initial);
        changing=false;
        fs = rate;
        fade = 1;
        smooth = 1-std::exp(-1/(.035*fs));
        for (auto& l : source) l.prepare(fs*.51);
        for (auto& l : early) l.prepare(fs*.51);
        for (auto& l : late) l.prepare(fs*.51);
        for (auto& l : links) l.prepare(fs*.51);
        for (auto& channel : ap) for (auto& l : channel) l.prepare(fs*.12);
        return true;
    }

    void replace(const Room& r) {
        select(r);
        fade=1;
        changing=false;
    }
    void change(const Room& r) {
        next=r;
        // RT60 and wall edits only change numerators. Preserve delay and filter history.
        bool same=r.count==room.count && r.degree==room.degree && r.stages==room.stages &&
                  r.period==room.period && r.spin==room.spin && r.wander==room.wander &&
                  r.wet==room.wet && r.output==room.output && r.early==room.early &&
                  r.late==room.late && r.direct==room.direct && r.diffusion==room.diffusion;
        for(int i=0;same && i<r.count*r.degree;++i)
            same=r.edges[i].delay==room.edges[i].delay;
        for(int c=0;same && c<8;c++) for(int j=0;j<r.stages;j++)
            if(room.lengths[c][j]!=r.lengths[c][j]) same=false;
        changing=!same;
        morph=same?int(fs*.35):0;
    }
    void route(int ni,int no,const Spec& p) {
        room.inputs=next.inputs=ni;
        room.outputs=next.outputs=no;
        position(p);
        select(room);
    }
    void position(const Spec& p) {
        geometry(room,p,fs);
        if(changing) geometry(next,p,fs);
    }
    void restart() { select(room); }
    int sources() const { return room.inputs; }
    int channels() const { return room.outputs; }
    template<class T>
    void process(T** in,T** out,int frames,Controls controls={}) {
        bool first=age==0;
        auto update = [&] {
            target[0] = gain(room.wet+controls.wet);
            target[1] = gain(room.output+controls.output);
            target[2] = gain(room.early+controls.early);
            target[3] = gain(room.late+controls.late);
            target[4] = gain(room.direct+controls.direct);
            target[5] = std::clamp(room.diffusion*controls.diffusion,0.,.85);
            target[6] = controls.spatial;
            target[7] = controls.motion;
        };
        update();
        if (first) std::copy_n(target,8,current);
        for (int t=0; t<frames; ++t) {
            if (changing) {
                fade = std::max(0.,fade-100/fs);
                if (fade==0) {
                    select(next); changing=false;
                    update();
                    std::copy_n(target,8,current);
                }
            } else fade = std::min(1.,fade+100/fs);
            for (int i=0; i<8; ++i) current[i] += smooth*(target[i]-current[i]);
            if(morph>0) {
                for(int e=0;e<room.count*room.degree;e++) {
                    for(int b=0;b<8;b++) for(int j=0;j<(b==7?1:3);j++) {
                        auto& a=room.edges[e].b[b][j];
                        auto dest=next.edges[e].b[b][j];
                        a+=smooth*(dest-a);
                        if(morph==1) a=dest;
                    }
                }
                --morph;
            }
            const Room& r = room;
            double incoming[132];
            for (int c=0; c<r.inputs; ++c) source[c].write(age,in[c][t]);
            for (int e=0; e<r.count*r.degree; ++e) {
                const Edge& edge = r.edges[e];
                State& s = state[e];
                if ((age % r.period)==0) {
                    double phase = 6.283185307179586*(age+r.period)/fs;
                    int i=edge.from, j=edge.to;
                    double next = r.spin*std::sin((.31+.013*(i+j))*phase+j*2.1+i)
                                + r.wander*std::sin((.071+.003*i)*phase+i*1.7);
                    s.step = (next*current[7]-s.mod)/r.period;
                }
                s.mod += s.step;
                double d = std::max(2.,edge.delay+s.mod);
                unsigned k = unsigned(d);
                double a = links[e].read(age,k);
                incoming[edge.reverse] = float(a+(d-k)*(links[e].read(age,k+1)-a));
            }
            const double norm = 1/std::sqrt(double(r.degree));
            for (int i=0; i<r.count; ++i) {
                double injection=0;
                for(int k=0;k<r.inputs;k++)
                    injection+=source[k].tap(age,glide(send[k][i],r.send[k][i]),r.period!=64);
                double total = 0;
                int start = i*r.degree;
                for (int e=start; e<start+r.degree; ++e) total += incoming[e];
                early[i].write(age,injection);
                late[i].write(age,total*norm);
                double common = 2*total/r.degree+float(injection)*norm;
                for (int e=start; e<start+r.degree; ++e)
                    links[e].write(age,state[e].filter(common-incoming[e],r.edges[e],r));
            }
            for (int c=0; c<r.outputs; ++c) {
                double a=0, b=0, direct=0;
                for (int i=0; i<r.count; ++i) {
                    auto path=glide(receive[c][i],r.receive[c][i]);
                    a += early[i].tap(age,path,r.period!=64);
                    b += late[i].tap(age,path,r.period!=64);
                }
                for (int j=0; j<r.stages; ++j) {
                    double delayed = ap[c][j].read(age,r.lengths[c][j]);
                    double v = b+current[5]*delayed;
                    ap[c][j].write(age,v);
                    b = delayed-current[5]*v;
                }
                for (int k=0; k<r.inputs; ++k) direct += source[k].tap(age,glide(directPath[c][k],r.dry[c][k]),r.period!=64);
                double dry = (1-current[6])*(c<2?source[c%r.inputs].read(age,0):0.)+current[6]*current[4]*direct;
                double wet = current[2]*a+current[3]*b;
                out[c][t] = T(fade*current[1]*(std::max(0.,1-current[0])*dry+current[0]*wet));
            }
            ++age;
        }
    }
};
}
