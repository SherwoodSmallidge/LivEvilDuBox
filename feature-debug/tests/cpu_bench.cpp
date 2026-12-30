#include "../src/Looper.hpp"
#include <chrono>
#include <iostream>
#include <array>
#include <iomanip>
using namespace livevil;
int main(){
    constexpr int n=128,sr=44100,blocks=3000;
    std::array<Looper,6> engines;
    std::array<float,n> in{},outL{},outR{};
    for(int i=0;i<n;++i)in[i]=float(i%17-8)*.02f;
    for(auto& e:engines){
        e.prepare(sr,30);
        e.transport();
        for(int i=0;i<689;++i)e.process(in.data(),in.data(),outL.data(),outR.data(),n);
        e.transport();
    }
    volatile float sink=0;
    for(int mode=0;mode<5;++mode){
        FxControls f;
        if(mode>=1)f.echo=true;
        if(mode>=2){f.tubeBit=f.tremolo=true;f.gain=.6;f.bit=.4;f.shape=.4;}
        if(mode>=3){f.verb=f.phaser=f.reverseEcho=f.chorus=true;f.hpf=.15;f.lpf=.8;}
        for(auto& e:engines){e.effects(f);if(mode==4){e.scratchBegin();e.scratchMove(-1.5);}}
        for(int trial=0;trial<2;++trial){
            auto t=std::chrono::steady_clock::now();
            for(int b=0;b<blocks;++b)for(auto& e:engines){
                e.process(in.data(),in.data(),outL.data(),outR.data(),n);
                sink=sink+outL[b%n];
            }
            auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-t).count();
            std::cout<<(mode==0?"Six loopers; FX bypass":mode==1?"Six loopers; Echo":mode==2?"Six loopers; Echo+Tremolo+Tube/Bit":mode==3?"Six loopers; all implemented FX":"Six loopers; all implemented FX + scratch")
                     <<" trial "<<trial+1<<": "<<std::fixed<<std::setprecision(3)<<elapsed<<" s; "
                     <<100*elapsed/(double(blocks)*n/sr)<<"% single-thread real-time budget\n";
        }
    }
    return sink==123456.f;
}
