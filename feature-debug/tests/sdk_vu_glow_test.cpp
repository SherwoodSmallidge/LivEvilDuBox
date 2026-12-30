#include "mpc_vst2_abi.h"
#include <dlfcn.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>
static VstTimeInfo tm{};
static VstIntPtr host(AEffect*,VstInt32 op,VstInt32,VstIntPtr,void*,float){
    if(op==audioMasterVersion)return 2400;
    if(op==audioMasterGetTime)return reinterpret_cast<VstIntPtr>(&tm);
    return 0;
}
int main(int argc,char** argv){
    assert(argc==2||argc==3);
    tm.sampleRate=argc==3?std::atoi(argv[2]):48000;
    tm.flags=kVstTempoValid|kVstPpqPosValid|kVstTransportPlaying|kVstTimeSigValid;
    tm.tempo=120;tm.timeSigNumerator=4;tm.timeSigDenominator=4;
    auto lib=dlopen(argv[1],RTLD_NOW);assert(lib);
    auto entry=(AEffect*(*)(audioMasterCallback))dlsym(lib,"VSTPluginMain");assert(entry);
    auto p=entry(host);assert(p&&p->numParams==256);
    auto call=[&](int op,int i=0,VstIntPtr v=0,void* ptr=nullptr,float f=0){return p->dispatcher(p,op,i,v,ptr,f);};
    char name[64]{};call(effGetParamName,118,0,name);assert(std::strcmp(name,"VU Backlight")==0);
    assert(call(effCanBeAutomated,118)==0);
    call(effOpen);call(effSetSampleRate,0,0,nullptr,float(tm.sampleRate));call(effSetBlockSize,0,128);call(effMainsChanged,0,1);
    float l[128]{},r[128]{},ol[128]{},orr[128]{};
    auto val=[&](int i){return p->getParameter(p,i);};
    auto run=[&](double phase,float left=0,float right=0){
        tm.ppqPos=phase-128*tm.tempo/(60*tm.sampleRate);
        std::fill_n(l,128,left);std::fill_n(r,128,right);
        float* in[]={l,r};float* out[]={ol,orr};p->processReplacing(p,in,out,128);
        for(unsigned j=0;j<128;++j){assert(std::abs(ol[j]-left)<1e-5);assert(std::abs(orr[j]-right)<1e-5);}
    };
    for(double bpm:{60.,120.,175.,240.}){
        tm.tempo=bpm;
        for(int step=0;step<=16;++step){
            double phase=step/16.;run(8+phase,.25f,.025f);
            float want=float(std::round((.5+.5*std::cos(6.283185307179586*phase))*16)/16);
            assert(std::abs(val(118)-want)<1e-5);
            assert(val(120)>val(121)); // Independent L/R audio needles.
        }
    }
    run(10,.1f,.25f);assert(val(118)==1);
    run(10.5,.1f,.25f);assert(val(118)==0);
    // The glow continues to move with no signal when transport is stopped.
    tm.flags=kVstTempoValid|kVstTimeSigValid;tm.tempo=120;
    run(0);float initial=val(118);bool changed=false;
    for(int i=0;i<int(tm.sampleRate/128);++i){run(0);changed|=val(118)!=initial;}
    assert(changed);
    // Disabling host follow uses local tempo, ignoring even valid host PPQ.
    p->setParameter(p,254,0);p->setParameter(p,89,float((60.-20)/380));
    tm.flags|=kVstPpqPosValid|kVstTransportPlaying;tm.tempo=240;
    run(0);initial=val(118);changed=false;
    for(int i=0;i<int(tm.sampleRate/128);++i){run(0);changed|=val(118)!=initial;}
    assert(changed);
    call(effMainsChanged);call(effClose);dlclose(lib);
    std::cout<<"PASS: real VST quarter-note VU glow, host PPQ, BPM changes, free run, nonautomatable visual slot, L/R audio and untouched audio path\n";
}
