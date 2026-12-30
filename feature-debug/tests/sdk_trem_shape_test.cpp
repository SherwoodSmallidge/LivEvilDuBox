// Real VST2 audio and MIDI regression for the formerly unused waveform control.
#include "mpc_vst2_abi.h"
#include "../src/PageLayout.hpp"
#include <dlfcn.h>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>
using namespace livevil;
static VstTimeInfo tm{};
using Entry=AEffect*(*)(audioMasterCallback);
static VstIntPtr host(AEffect*,VstInt32 op,VstInt32,VstIntPtr,void*,float){
    if(op==audioMasterVersion)return 2400;
    if(op==audioMasterGetTime)return reinterpret_cast<VstIntPtr>(&tm);
    return 0;
}
struct Instance {
    AEffect* p;
    float l[128]{},r[128]{},ol[128]{},orr[128]{};
    explicit Instance(Entry e):p(e(host)){
        assert(p&&p->numParams==256);char name[64]{};
        call(effGetParamName,24,0,name);assert(std::strcmp(name,"Wave Shape")==0);
        assert(call(effCanBeAutomated,24)==1&&call(effCanBeAutomated,26)==0);
        call(effOpen);call(effSetSampleRate,0,0,nullptr,float(tm.sampleRate));
        call(effSetBlockSize,0,128);call(effMainsChanged,0,1);run();eq(24,1); // square default
    }
    ~Instance(){call(effMainsChanged);call(effClose);}
    VstIntPtr call(int op,int i=0,VstIntPtr v=0,void* data=nullptr,float opt=0){return p->dispatcher(p,op,i,v,data,opt);}
    void set(int k,float v){p->setParameter(p,k,v);}
    float val(int k){return p->getParameter(p,k);}
    void eq(int k,float x){assert(std::abs(val(k)-x)<1e-4);}
    void run(){
        std::fill_n(l,128,.2f);std::fill_n(r,128,.2f);
        float* in[]={l,r};float* out[]={ol,orr};p->processReplacing(p,in,out,128);
        for(float x:ol)assert(std::isfinite(x));
    }
    void midi(int value){
        VstMidiEvent e{};e.type=kVstMidiType;e.byteSize=sizeof(e);e.midiData[0]=char(0xb3);e.midiData[1]=75;e.midiData[2]=char(value);
        VstEvents es{};es.numEvents=1;es.events[0]=reinterpret_cast<VstEvent*>(&e);call(effProcessEvents,0,0,&es);run();
    }
};
int main(int argc,char** argv){
    assert(argc==2||argc==3);tm.sampleRate=argc==3?std::atoi(argv[2]):8000;tm.tempo=120;
    tm.timeSigNumerator=4;tm.timeSigDenominator=4;tm.flags=kVstTempoValid|kVstTimeSigValid;
    auto lib=dlopen(argv[1],RTLD_NOW);assert(lib);auto entry=(Entry)dlsym(lib,"VSTPluginMain");assert(entry);
    // Chorus/Flange uses 0.05–3 Hz on each half of the same control.
    // Its visible text is derived from precisely the existing DSP formula.
    {
        Instance a(entry);char display[64]{};
        for(auto v:{0.f,.25f,.5f,.5001f,.75f,1.f}){
            a.set(57,v);a.run();std::memset(display,0,sizeof(display));
            a.call(effGetParamDisplay,57,0,display);
            assert(std::strstr(display,"Hz")!=nullptr);
            assert(std::abs(std::atof(display)-chorusRateHz(v))<=.0051);
            a.eq(57,v);
        }
    }
    // Positive 1/6-cycle: cos is 0.5. Negative half of a square is exactly
    // silent, while sine and blend follow their continuous envelope.
    for(float shape:{0.f,.5f,1.f}){
        Instance a(entry);a.set(24,shape);a.set(23,1);a.set(25,1);a.set(22,1);
        size_t period=size_t(tm.sampleRate/2),sample=0;
        float pos=0,neg=0;
        for(;sample<period;){
            a.run();
            for(unsigned j=0;j<128;++j,++sample){
                if(sample==period/6)pos=a.ol[j];
                if(sample==period/3)neg=a.ol[j];
            }
        }
        float expectedPos=.2f*(.75f+.25f*shape),expectedNeg=.2f*(.25f-.25f*shape);
        if(std::abs(pos-expectedPos)>.002f||std::abs(neg-expectedNeg)>.002f){
            std::cerr<<"wave "<<shape<<" got "<<pos<<","<<neg<<" expected "<<expectedPos<<","<<expectedNeg<<"\n";std::abort();
        }
        a.set(25,0);a.run();for(float x:a.ol)assert(std::abs(x-.2f)<1e-4);
    }
    {
        Instance a(entry);
        unsigned row=0;while(row<pageFunctionCount&&pageFunctions[row].control!=Control::TremWaveShape)++row;
        assert(row<pageFunctionCount);
        a.set(92,float(row)/(pageFunctionCount-1));a.run();
        a.set(100,1);a.run();a.midi(127);a.eq(99,1);
        a.midi(127);a.midi(0);a.eq(24,0);
        a.midi(64);a.eq(24,64.f/127);
        void* buf=nullptr;auto n=a.call(effGetChunk,0,0,&buf);assert(n>0&&buf);
        std::vector<unsigned char> saved(static_cast<unsigned char*>(buf),static_cast<unsigned char*>(buf)+n);
        a.midi(127);a.eq(24,1);
        assert(a.call(effSetChunk,0,n,saved.data())==1);a.run();a.eq(24,64.f/127);a.eq(99,1);
    }
    dlclose(lib);
    std::cout<<"PASS: real VST tremolo sine / 50% blend / square amplitude, mix bypass, MIDI Learn and project restoration\n";
}
