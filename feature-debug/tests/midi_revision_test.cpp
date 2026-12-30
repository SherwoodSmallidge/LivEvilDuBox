#include "../src/PageLayout.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>
using namespace livevil;
static bool near(float a,float b){return std::abs(a-b)<.001f;}
int main(){
    MidiLearn m; Event e{}; int n=0;auto emit=[&](Event x){e=x;++n;};
    m.learn(Control::Echo,{true,MidiKind::Note,15,127,0,127,false});
    m.receive(MidiKind::Note,15,127,1,emit);assert(e.value==1);
    m.receive(MidiKind::Note,15,127,0,emit);assert(e.value==0);
    m.learn(Control::Echo,{true,MidiKind::Note,15,127,0,127,true});
    m.receive(MidiKind::Note,15,127,127,emit);assert(e.value==0);
    m.receive(MidiKind::Note,15,127,0,emit);assert(e.value==1);
    int count=n;m.receive(MidiKind::Note,14,127,0,emit);assert(n==count);
    m.releaseChannel(15,emit);assert(e.value==0&&n==count+1);
    m.clear(Control::Echo);
    m.receive(MidiKind::Note,15,127,0,emit);assert(n==count+1);
    m.learn(Control::LoopVol,{true,MidiKind::CC,0,8,20,100,true});
    m.value(Control::LoopVol,.5f);
    m.receive(MidiKind::CC,0,8,20,emit);assert(n==count+1);
    m.receive(MidiKind::CC,0,8,60,emit);assert(near(e.value,.5f));
    m.receive(MidiKind::CC,0,8,10,emit);assert(e.value==1);
    m.receive(MidiKind::CC,0,8,120,emit);assert(e.value==0);
    auto b=m.mappings()[unsigned(Control::LoopVol)];assert(packBinding(unpackBinding(packBinding(b)))==packBinding(b));
    m.learn(Control::InputVol,{true,MidiKind::Note,1,11,20,110,true});
    m.receive(MidiKind::Note,1,11,127,emit);assert(near(e.value,20.f/127));
    m.receive(MidiKind::Note,1,11,0,emit);assert(near(e.value,110.f/127));
    Performance p;p.prepare(8000,2,0);
    auto apply=[&](Event x){p.apply(x);};
    std::vector<float> l(8000,.05f),r(8000,.08f);auto frames=[&](int k){p.process(l.data(),r.data(),l.data(),r.data(),k);};
    p.apply({Control::Record,1});p.apply({Control::Record,0});frames(4000);
    p.apply({Control::Play,1});p.apply({Control::Play,0});assert(p.engine().status().mode==Mode::Playing);
    m.learn(Control::VinylForward,{true,MidiKind::Note,0,41});
    m.learn(Control::VinylBackward,{true,MidiKind::Note,0,42});
    m.learn(Control::ScratchWheel,{true,MidiKind::Relative,0,43});
    m.receive(MidiKind::Note,0,41,127,apply);assert(p.engine().status().scratching);frames(10);assert(near(p.engine().status().position,80));
    m.receive(MidiKind::Note,0,41,0,apply);assert(!p.engine().status().scratching);
    m.receive(MidiKind::Note,0,42,127,apply);frames(10);assert(near(p.engine().status().position,0));
    m.receive(MidiKind::Note,0,42,0,apply);assert(!p.engine().status().scratching);
    m.receive(MidiKind::CC,0,43,127,apply);assert(p.engine().status().scratching);frames(1200);assert(!p.engine().status().scratching);
    // Page 1 has precisely 16 assignable functions; BPM not in the list.
    int page1=0;for(auto row:pageFunctions)if(row.page==1)++page1;assert(page1==16);
    p.hostBeat(123,0,false);p.apply({Control::SyncToMpc,1});p.apply({Control::SyncToMpc,0});
    frames(3000);for(float x:l)assert(std::isfinite(x));assert(p.bpm()==123);
    std::cout<<"PASS: note inversion/zero velocity, channel filtering, release, CC reverse and clipped range/pickup, note endpoints, binding pack, independent vinyl directions, relative wheel timeout, page 1 count, tempo and sync finite output\n";
}
