#include "mpc_vst2_abi.h"
#include "../src/PageLayout.hpp"
#include <dlfcn.h>
#include <cassert>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <iostream>
#include <vector>
using namespace livevil;
static VstTimeInfo tm{};
static VstIntPtr host(AEffect*,VstInt32 op,VstInt32,VstIntPtr,void*,float){
    if(op==audioMasterVersion)return 2400;
    if(op==audioMasterGetTime)return reinterpret_cast<VstIntPtr>(&tm);
    return 0;
}
int main(int argc,char** argv){
    assert(argc==2||argc==3);auto lib=dlopen(argv[1],RTLD_NOW);assert(lib);
    auto entry=(AEffect*(*)(audioMasterCallback))dlsym(lib,"VSTPluginMain");assert(entry);
    tm.sampleRate=argc==3?std::atoi(argv[2]):8000;assert(tm.sampleRate>=8000&&tm.sampleRate<=192000);tm.tempo=137;tm.timeSigNumerator=4;tm.timeSigDenominator=4;
    tm.flags=kVstTempoValid|kVstTimeSigValid;
    AEffect* p=entry(host);assert(p&&p->numParams>=114);
    p->dispatcher(p,effOpen,0,0,nullptr,0);p->dispatcher(p,effSetSampleRate,0,0,nullptr,float(tm.sampleRate));
    p->dispatcher(p,effSetBlockSize,0,128,nullptr,0);p->dispatcher(p,effMainsChanged,0,1,nullptr,0);
    auto set=[&](int k,float v){p->setParameter(p,k,v);};
    auto val=[&](int k){return p->getParameter(p,k);};
    float l[128],r[128],ol[128],orr[128];float* in[]={l,r};float* out[]={ol,orr};
    auto run=[&](){std::fill_n(l,128,.1f);std::fill_n(r,128,-.1f);p->processReplacing(p,in,out,128);for(float v:ol)assert(std::isfinite(v));};
    auto midi=[&](int status,int number,int velocity,int offset=0){
        VstMidiEvent e{};e.type=kVstMidiType;e.byteSize=sizeof(e);e.deltaFrames=offset;e.midiData[0]=char(status);e.midiData[1]=char(number);e.midiData[2]=char(velocity);
        VstEvents es{};es.numEvents=1;es.events[0]=reinterpret_cast<VstEvent*>(&e);p->dispatcher(p,effProcessEvents,0,0,&es,0);run();
    };
    auto select=[&](Control c){for(unsigned i=0;i<pageFunctionCount;++i)if(pageFunctions[i].control==c){set(92,float(i)/(pageFunctionCount-1));run();return;}assert(false);};
    run();assert(std::abs(val(90)-(137.f-20)/380)<.001);
    select(Control::InputMute);set(98,1);set(100,1);run();
    midi(0x91,64,110);assert(val(99)==1&&std::abs(val(93)-1.f/15)<.001&&std::abs(val(95)-64.f/127)<.001);
    // Invert note gate: Note On leaves the dry input audible; Note Off mutes.
    midi(0x81,64,23);assert(std::abs(ol[127]-.1f)<1e-5); // learn key release must not activate inverted gate
    midi(0x91,64,127,32);assert(std::abs(ol[127]-.1f)<1e-5);
    midi(0x81,64,23,64);assert(std::abs(ol[32]-.1f)<1e-5&&std::abs(ol[127])<1e-5);
    // Cut releases an active hold. Saved map is independently reloadable.
    set(103,1);run();set(101,1);run();assert(val(99)==0);run();assert(std::abs(ol[127]-.1f)<1e-5);
    set(104,1);run();assert(val(99)==1&&val(98)==1);
    void* buf=nullptr;auto bytes=p->dispatcher(p,effGetChunk,0,0,&buf,0);assert(bytes>0&&buf);
    std::vector<unsigned char> chunk(static_cast<unsigned char*>(buf),static_cast<unsigned char*>(buf)+bytes);
    set(102,1);run();assert(val(99)==0);
    assert(p->dispatcher(p,effSetChunk,0,bytes,chunk.data(),0)==1);run();assert(val(98)==1&&val(99)==1);
    // Note-On velocity zero behaves as Note Off, not a second press.
    midi(0x91,64,127);midi(0x91,64,0);assert(std::abs(ol[127])<1e-5);
    // MIDI editor row 1 on page 1 controls input gain. Manual binding uses channel 16 CC127.
    set(91,0);set(114,0);run();
    constexpr int row1=131;
    set(row1+1,1);set(row1+2,0);set(row1+3,1);set(row1+4,20.f/127);set(row1+5,100.f/127);set(row1+6,1);run();
    assert(std::abs(val(row1+1)-1)<1e-5&&std::abs(val(row1+3)-1)<1e-5);
    midi(0x9f,64,127);midi(0x91,64,127); // release inverted mute
    midi(0xbf,127,20);midi(0xbf,127,60);midi(0xbf,127,100);
    assert(std::abs(val(1))<1e-4);
    midi(0xbe,127,20);assert(std::abs(val(1))<1e-4);
    midi(0xbf,127,20);assert(std::abs(val(1)-1)<1e-4);
    set(row1+7,1);run();assert(val(row1+1)==0);
    // Real MIDI scratch direction test uses a recorded loop and position readout.
    set(70,1);run();set(70,0);for(int i=0;i<32;++i)run();
    set(71,1);run();set(71,0);run();
    assert(val(111)>.4f&&val(111)<.6f);
    select(Control::VinylForward);set(100,1);run();midi(0x90,40,100);midi(0x80,40,0);
    select(Control::VinylBackward);set(100,1);run();midi(0x90,41,100);midi(0x80,41,0);
    float pos=val(130);midi(0x90,40,127);float fwd=val(130);
    auto diff=[](float from,float to){float d=to-from;return d>.5f?d-1:d<-.5f?d+1:d;};
    assert(diff(pos,fwd)>.12f);
    midi(0x80,40,0);pos=val(130);midi(0x90,41,127);float back=val(130);assert(diff(pos,back)<-.12f);
    midi(0x80,41,0);pos=val(130);run();assert(diff(pos,val(130))>0);
    // Native momentary STOP button: release is not a second tap.
    auto tapParam=[&](int k){set(k,1);run();set(k,0);run();};
    auto originalLength=val(110);assert(originalLength>0);
    tapParam(9);assert(val(111)==1&&val(110)==originalLength);
    for(int i=0;i<int(tm.sampleRate*.31/128)+1;++i)run();
    tapParam(9);assert(val(110)==originalLength);
    tapParam(9);assert(val(111)==0&&val(110)==0);
    tapParam(13);assert(val(111)==1&&val(110)==originalLength);
    tapParam(71);assert(std::abs(val(111)-.5f)<1e-5);
    // Learn STOP as a MIDI note and use both press/release pairs.
    select(Control::Stop);set(100,1);run();midi(0x90,52,100);midi(0x80,52,0);
    midi(0x90,52,127);midi(0x80,52,0);assert(val(111)==1&&val(110)==originalLength);
    midi(0x90,52,127);midi(0x80,52,0);assert(val(111)==0&&val(110)==0);
    tapParam(13);assert(val(110)==originalLength);
    // Dedicated Clear button uses the same recoverable undo history.
    tapParam(65);assert(val(110)==0);tapParam(13);assert(val(110)==originalLength);
    std::cout<<"PASS: VST button and learned MIDI double STOP clear, recoverable undo, separate clear/undo\n";
    // Verify actual VST readout is phase-synced to host PPQ, not GUI time.
    assert(p->numParams==256);
    tm.flags=kVstTempoValid|kVstTimeSigValid|kVstPpqPosValid|kVstTransportPlaying;
    tm.ppqPos=10.0;run();assert(val(255)==1);
    tm.ppqPos=10.5;run();assert(val(255)==0);
    tm.ppqPos=11.0;run();assert(val(255)==1);
    p->dispatcher(p,effMainsChanged,0,0,nullptr,0);p->dispatcher(p,effClose,0,0,nullptr,0);dlclose(lib);
    std::cout<<"PASS SDK VST: actual note input at sample offset, inverted gate, learn, cut and release, save/load, VST chunk round trip, BPM readout, seven-row editor, MIDI scratching both directions and host-synced amber lamp\n";
}
