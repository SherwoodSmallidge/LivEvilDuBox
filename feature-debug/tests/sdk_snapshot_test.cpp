// Exercise real VST project chunks, not just Performance's in-memory bank.
#include "mpc_vst2_abi.h"
#include "../src/SnapshotState.hpp"
#include <dlfcn.h>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace livevil;
static VstTimeInfo tm{};
using Bytes=std::vector<unsigned char>;
static VstIntPtr host(AEffect*,VstInt32 op,VstInt32,VstIntPtr,void*,float){
    if(op==audioMasterVersion)return 2400;
    if(op==audioMasterGetTime)return reinterpret_cast<VstIntPtr>(&tm);
    return 0;
}
using Entry=AEffect*(*)(audioMasterCallback);
struct Instance {
    AEffect* p;
    float l[128]{},r[128]{},ol[128]{},orr[128]{};
    explicit Instance(Entry e):p(e(host)){
        assert(p&&p->numParams==256);
        // Host-side MIDI Learn can target live performance buttons and knobs,
        // never editor commands or meter readouts.
        for(int k:{0,4,8,9,16,17,32,67,68,70,76,77,78,108})assert(call(effCanBeAutomated,k)==1);
        for(int k:{90,100,101,102,103,104,105,112,131,138,139,255})assert(call(effCanBeAutomated,k)==0);
        call(effOpen);call(effSetSampleRate,0,0,nullptr,float(tm.sampleRate));
        call(effSetBlockSize,0,128);call(effMainsChanged,0,1);run();
    }
    ~Instance(){call(effMainsChanged);call(effClose);}
    VstIntPtr call(int op,int index=0,VstIntPtr value=0,void* data=nullptr,float opt=0){return p->dispatcher(p,op,index,value,data,opt);}
    void set(int k,float v){p->setParameter(p,k,v);}
    float val(int k){return p->getParameter(p,k);}
    void eq(int k,float x){if(std::abs(val(k)-x)>1e-4){std::cerr<<"param "<<k<<" got "<<val(k)<<" expected "<<x<<"\n";std::abort();}}
    void run(){
        float* in[]={l,r};float* out[]={ol,orr};p->processReplacing(p,in,out,128);
        for(float v:ol)assert(std::isfinite(v));
    }
    void tap(int k){set(k,1);run();set(k,0);run();}
    void hold(int k){
        set(k,1);
        for(unsigned b=0;b<unsigned(tm.sampleRate*3/128)+3;++b)run();
    }
    void release(int k){set(k,0);run();}
    Bytes save(){void* b=nullptr;auto n=call(effGetChunk,0,0,&b);assert(n>0&&b);return {static_cast<unsigned char*>(b),static_cast<unsigned char*>(b)+n};}
    void load(Bytes& b,bool render=true){assert(call(effSetChunk,0,b.size(),b.data())==1);if(render)run();}
    void values(float mix,float pan,float pre){set(35,mix);set(45,pan);set(21,pre);set(24,mix);run();}
    void check(float mix,float pan,float pre,float shape=-1){eq(35,mix);eq(45,pan);eq(21,pre);eq(24,shape<0?mix:shape);}
};
static uint32_t u32(const Bytes& b,size_t p){assert(p+4<=b.size());uint32_t v=0;for(unsigned j=0;j<4;++j)v|=uint32_t(b[p+j])<<(8*j);return v;}
static void put(Bytes& b,size_t p,uint32_t v){assert(p+4<=b.size());for(unsigned j=0;j<4;++j)b[p+j]=uint8_t(v>>(8*j));}
static size_t extraLengthOffset(const Bytes& b){
    assert(b.size()>12&&b[0]=='M'&&b[1]=='P'&&b[2]=='C'&&b[3]=='P');
    auto version=u32(b,4),count=u32(b,8);size_t pos=12;
    for(unsigned i=0;i<count;++i){assert(pos<b.size());pos+=1+b[pos]+(version>=2?8:4);}
    assert(pos+4+u32(b,pos)==b.size());return pos;
}
static Bytes legacy(Bytes b,bool shorter=false){
    auto pos=extraLengthOffset(b),extra=pos+4;
    assert(b[extra+3]==3);b[extra+3]=1;
    constexpr auto snapBytes=4*SnapshotState::wordCount;
    b.resize(b.size()-snapBytes);
    if(shorter){
        // Older build omitted the final TempoFollow mapping in each bank.
        unsigned nc=unsigned(Control::Count);
        b.erase(b.begin()+extra+5+8*nc-4,b.begin()+extra+5+8*nc);
        b.erase(b.begin()+extra+5+4*nc-4,b.begin()+extra+5+4*nc);
    }
    put(b,pos,uint32_t(b.size()-extra));return b;
}
int main(int argc,char** argv){
    assert(argc==2||argc==3);
    tm.sampleRate=argc==3?std::atoi(argv[2]):8000;assert(tm.sampleRate>=8000&&tm.sampleRate<=192000);
    tm.tempo=120;tm.timeSigNumerator=4;tm.timeSigDenominator=4;tm.flags=kVstTempoValid|kVstTimeSigValid;
    auto lib=dlopen(argv[1],RTLD_NOW);assert(lib);auto entry=(Entry)dlsym(lib,"VSTPluginMain");assert(entry);
    Bytes chunk;
    {
        Instance a(entry);
        a.values(.2f,.3f,1);a.hold(67);a.release(67);
        a.values(.8f,.7f,0);a.hold(68);a.release(68);
        a.values(.45f,.55f,0);
        // Two independent slots work in the same instance.
        a.tap(67);a.check(.2f,.3f,1);
        a.tap(68);a.check(.8f,.7f,0);
        a.values(.45f,.55f,0);chunk=a.save();
        // Overwrite SET 1, reload the original project, then recall both.
        a.values(.9f,.1f,0);a.hold(67);a.release(67);
        a.load(chunk,false);assert(a.save()==chunk);a.run();
        a.check(.45f,.55f,0);
        a.tap(67);a.check(.2f,.3f,1);
        a.tap(68);a.check(.8f,.7f,0);
    }
    {
        Instance a(entry);a.load(chunk,false);assert(a.save()==chunk);a.run();
        a.check(.45f,.55f,0);a.eq(111,0);
        a.tap(67);a.check(.2f,.3f,1);a.tap(68);a.check(.8f,.7f,0);
        // The older state formats must clear stale snapshots.
        for(bool shorter:{false,true}){
            a.load(chunk);auto old=legacy(chunk,shorter);a.load(old);
            a.check(.45f,.55f,0,1);a.tap(67);a.tap(68);a.check(.45f,.55f,0,1);
        }
        // V2 contained depth in the same ordinal; both old snapshots
        // and the current value migrate to the original square waveform.
        auto v2=chunk;v2[extraLengthOffset(v2)+7]=2;a.load(v2);
        a.check(.45f,.55f,0,1);a.tap(67);a.check(.2f,.3f,1,1);
        a.tap(68);a.check(.8f,.7f,0,1);
        // Unknown or non-finite snapshot words do not partially overwrite banks.
        a.load(chunk);
        auto bad=chunk;put(bad,bad.size()-4,0x7fc00000u);a.load(bad);a.tap(67);a.check(.2f,.3f,1);
        // Save while a new SET 1 gesture is held but has not reached 3 seconds.
        a.values(.6f,.4f,0);a.set(67,1);a.run();auto held=a.save();
        a.load(held);a.eq(67,0);a.tap(67);a.check(.2f,.3f,1);
    }
    dlclose(lib);
    std::cout<<"PASS VST SET 1/2: distinct saved snapshots, same/fresh-instance reload, PRE/pan/knob recall, immediate exact chunk, both legacy formats, invalid snapshot defense, held SET release\n";
}
