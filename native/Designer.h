#pragma once
#include "Bank.h"
#include <atomic>
#include <thread>
#include <chrono>
#include <cstring>

namespace sdn {
// One request and one result. Only the producer writes a free slot.
class Designer {
    struct Request { Spec spec; double fs; int inputs,outputs; };
    Request request{}, last{};
    unsigned epoch=0, requested=0, completed=0;
    Room result{};
    std::atomic<bool> pending{false},ready{false},stop{false};
    std::thread worker;
public:
    Designer():worker([this] {
        while(!stop.load()) {
            if(pending.load() && !ready.load()) {
                auto copy=request;
                completed=requested;
                pending.store(false);
                result=design(copy.spec,copy.fs,copy.inputs,copy.outputs);
                ready.store(true);
            } else std::this_thread::sleep_for(std::chrono::milliseconds(4));
        }
    }) {}
    ~Designer() { stop=true; worker.join(); }
    bool submit(Spec spec,double rate,int ins,int outs,bool immediate=false) {
        // Position updates go directly to the smoothed path interpolators.
        for(auto& point:spec.position) point={};
        spec.angle=spec.width=0;
        spec.cardioid=0;
        if(last.fs==rate &&
           !std::memcmp(&spec,&last.spec,sizeof(Spec))) return false;
        if(immediate) {
            last={spec,rate,ins,outs};
            epoch++;
            return true;
        }
        if(pending.load()) return false;
        requested=++epoch;
        last=request={spec,rate,ins,outs};
        pending.store(true);
        return true;
    }
    bool take(Room& r) {
        if(!ready.load()) return false;
        bool valid=completed==epoch;
        if(valid) r=result;
        ready.store(false);
        return valid;
    }
};
}
