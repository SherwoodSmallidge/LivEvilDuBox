// Real VST2 chunk regression: project settings survive, live controls do not.
#include "mpc_vst2_abi.h"
#include "../src/PageLayout.hpp"
#include <dlfcn.h>
#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <cmath>
#include <iostream>
#include <vector>
using namespace livevil;
static VstTimeInfo tm{};
static VstIntPtr host(AEffect*,VstInt32 op,VstInt32,VstIntPtr,void*,float){
    if(op==audioMasterVersion)return 2400;
    if(op==audioMasterGetTime)return reinterpret_cast<VstIntPtr>(&tm);
    return 0;
}
using Entry=AEffect*(*)(audioMasterCallback);
struct Instance {
    AEffect* p;
    float l[128]{},r[128]{},ol[128]{},orr[128]{};
    explicit Instance(Entry entry):p(entry(host)){
        assert(p&&p->numParams==256);
        call(effOpen);call(effSetSampleRate,0,0,nullptr,float(tm.sampleRate));
        call(effSetBlockSize,0,128);call(effMainsChanged,0,1);run();
    }
    ~Instance(){call(effMainsChanged);call(effClose);}
    VstIntPtr call(int op,int index=0,VstIntPtr value=0,void* ptr=nullptr,float opt=0){return p->dispatcher(p,op,index,value,ptr,opt);}
    void set(int k,float v){p->setParameter(p,k,v);}
    float val(int k){return p->getParameter(p,k);}
    void eq(int k,float v){if(std::abs(val(k)-v)>1e-4){std::cerr<<"param "<<k<<" got "<<val(k)<<" expected "<<v<<"\n";std::abort();}}
    void run(float input=.1f){
        std::fill_n(l,128,input);std::fill_n(r,128,-input);float* in[]={l,r};float* out[]={ol,orr};
        p->processReplacing(p,in,out,128);for(float x:ol)assert(std::isfinite(x));
    }
    void midi(int status,int number,int velocity){
        VstMidiEvent e{};e.type=kVstMidiType;e.byteSize=sizeof(e);e.midiData[0]=char(status);e.midiData[1]=char(number);e.midiData[2]=char(velocity);
        VstEvents es{};es.numEvents=1;es.events[0]=reinterpret_cast<VstEvent*>(&e);call(effProcessEvents,0,0,&es);run();
    }
    void select(unsigned row){set(92,float(row)/(pageFunctionCount-1));run();}
    std::vector<unsigned char> save(){void* b=nullptr;auto n=call(effGetChunk,0,0,&b);assert(n>0&&b);return {static_cast<unsigned char*>(b),static_cast<unsigned char*>(b)+n};}
    void load(std::vector<unsigned char>& b){assert(call(effSetChunk,0,b.size(),b.data())==1);run();}
};
int main(int argc,char** argv){
    assert(argc==2||argc==3);auto lib=dlopen(argv[1],RTLD_NOW);assert(lib);
    auto entry=(Entry)dlsym(lib,"VSTPluginMain");assert(entry);
    tm.sampleRate=argc==3?std::atoi(argv[2]):8000;assert(tm.sampleRate>=8000&&tm.sampleRate<=192000);tm.tempo=137;tm.timeSigNumerator=4;tm.timeSigDenominator=4;tm.flags=kVstTempoValid|kVstTimeSigValid;
    std::vector<unsigned char> chunk;
    // All ordinary continuous settings and mode switches (no live readouts).
    const int persistent[]={0,1,2,3,6,7,15,21,23,24,25,26,28,29,30,31,33,34,35,36,37,39,40,42,43,44,45,47,48,49,50,52,53,54,55,57,58,59,60,61,62,63,64,79,81,82,83,84,85,89,106,107,254};
    std::vector<std::pair<int,float>> expected;
    {
        Instance a(entry);
        a.set(254,0);a.set(89,.27f);
        a.set(0,.72f);a.set(1,.8f);a.set(2,.42f);a.set(35,.64f);a.set(63,.85f);
        a.set(3,1);a.set(21,1);a.set(79,1);a.set(106,0);a.set(107,0);a.run();
        a.eq(106,0);a.eq(107,0); // filter enable switches are persistent
        a.select(34); // Time FX / Echo Mix, not the default selection
        a.set(114,3.f/13);a.run();
        // Host automation of a derived label must not replace the real row.
        float label=a.val(131);a.set(131,1);a.run();a.eq(131,label);
        a.set(98,1);a.set(96,20.f/127);a.set(97,100.f/127);a.set(100,1);a.run();
        a.midi(0xb5,73,60); // Learn reversed CC, MIDI channel 6
        a.eq(99,1);a.eq(93,5.f/15);a.eq(95,73.f/127);a.eq(98,1);
        a.set(103,1);a.run(); // separate saved mapping bank
        a.set(95,74.f/127);a.run(); // active bank differs from saved bank
        // Keep an actual recording in memory; projects must NOT persist loop audio.
        a.set(70,1);a.run();a.set(70,0);for(int i=0;i<20;++i)a.run();
        a.set(71,1);a.run();a.set(71,0);a.run();
        assert(a.val(109)>0);
        // Save with active physical controls, including scratch and learn.
        a.set(4,1);a.set(16,1);a.set(76,.71f);a.set(78,.8f);a.set(100,1);a.run();
        for(int k:persistent)expected.emplace_back(k,a.val(k));
        for(int k=91;k<=99;++k)expected.emplace_back(k,a.val(k));
        expected.emplace_back(114,a.val(114));expected.emplace_back(115,a.val(115));
        for(int r=0;r<7;++r)for(int f=0;f<7;++f){int k=131+r*9+f;expected.emplace_back(k,a.val(k));}
        chunk=a.save();
        // Change page and mapping, then restore into the existing instance.
        a.select(0);a.set(102,1);a.run();a.set(1,.2f);a.run();
        a.load(chunk);
        for(auto [k,v]:expected)a.eq(k,v);
        for(int k:{4,16,76,77,100,101,102,103,104,105,108})a.eq(k,0);
        a.eq(78,.5f);
        assert(a.val(111)!=.2f); // no recording trigger
    }
    {
        Instance b(entry);b.load(chunk);
        for(auto [k,v]:expected)b.eq(k,v);
        for(int k:{4,16,76,77,100,101,102,103,104,105,108,109,110,111})b.eq(k,0);
        b.eq(78,.5f);
        // Active bank still responds to its actual learned MIDI CC.
        // Reversed pickup: start at max effective raw (0), sweep through.
        b.midi(0xb5,74,100);b.midi(0xb5,74,20);b.eq(35,1);
        b.midi(0xb4,74,100);b.eq(35,1); // wrong channel ignored
        b.set(104,1);b.run();b.eq(95,73.f/127); // restore saved bank
        b.midi(0xb5,73,20);b.midi(0xb5,73,100);b.eq(35,0);
        // Page navigation still deliberately resets scroll.
        b.select(0);b.eq(114,0);
    }
    dlclose(lib);
    std::cout<<"PASS VST2 restoration: same/fresh instance settings, selected page/function, scrolled seven-row map, active and saved banks, reversed ranged CC delivery, neutral held controls and no saved audio\n";
}
