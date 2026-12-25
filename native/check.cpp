#include "Engine.h"
#include <iostream>
#include <fstream>
int main(int argc, char** argv) {
    sdn::Engine engine;
    constexpr int n = 24000;
    std::vector<float> left(n),right(n),a(n),b(n);
    float* samples[] = {left.data(),right.data()};
    for (int i=0; i<sdn::roomCount; ++i) {
        auto room=sdn::design(sdn::presets[i],48000);
        if (!engine.prepare(48000,room)) return 1;
        std::fill(left.begin(),left.end(),0);
        std::fill(right.begin(),right.end(),0);
        left[0]=1;
        engine.process(samples,samples,n);
        double energy = 0;
        for (int j=n/2; j<n; ++j) energy += left[j]*left[j]+right[j]*right[j];
        if (!std::isfinite(energy) || energy<=0) return 2;
        if (i==4 && argc>1) {
            std::ofstream file(argv[1],std::ios::binary);
            for (auto channel : samples) file.write((char*)channel,n*sizeof(float));
        }
        engine.prepare(48000,room);
        std::fill(a.begin(),a.end(),0);
        std::fill(b.begin(),b.end(),0);
        a[0]=1;
        for (int j=0; j<n; j+=127) {
            float* block[] = {a.data()+j,b.data()+j};
            engine.process(block,block,std::min(127,n-j));
        }
        if (a!=left || b!=right) return 3;
        engine.change(sdn::design(sdn::presets[(i+1)%sdn::roomCount],48000));
        engine.process(samples,samples,n);
        for (auto channel : samples)
            for (int j=0; j<n; ++j) if (!std::isfinite(channel[j])) return 4;
    }
    std::cout << "24 rooms passed at 48 kHz\n";
}
