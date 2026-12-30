#pragma once
#include <cmath>
#include <algorithm>
namespace livevil {
// A quarter-note lamp. Anchor to valid running host PPQ; otherwise free-run
// at the effective tempo, including when the host transport is stopped.
class BeatLamp {
    double phase_=0;
public:
    void reset(){phase_=0;}
    void advance(double bpm,double sr,int frames,bool anchored=false,double ppq=0){
        if(anchored&&std::isfinite(ppq)&&std::abs(ppq)<1e12)phase_=ppq-std::floor(ppq);
        if(!std::isfinite(bpm)||!std::isfinite(sr)||sr<=0||frames<0)return;
        phase_+=std::clamp(bpm,20.,400.)*frames/(60.*sr);
        phase_-=std::floor(phase_);
    }
    bool lit()const{return phase_<.20;}
    // One smooth rise and fall per quarter note; brightest on the beat.
    // Quantized to 17 UI frames, only one derived parameter changes per frame.
    static constexpr int glowFrames=17;
    float glow()const{
        double envelope=.5+.5*std::cos(6.283185307179586*phase_);
        return float(std::lround(envelope*(glowFrames-1)))/float(glowFrames-1);
    }
};
}
