#include "../src/Performance.hpp"
#include <iostream>
#include <cstdlib>
#include <vector>
using namespace livevil;
#define CHECK(x) do { if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<"\n";std::exit(1);} }while(0)
static bool close(double a,double b,double eps=1e-5){return std::abs(a-b)<eps;}
static void frames(Performance& p,std::size_t n,float input=0){
    std::vector<float> l(n,input),r(n,input);
    p.process(l.data(),r.data(),l.data(),r.data(),n);
    for(auto v:l)CHECK(std::isfinite(v)&&std::abs(v)<=1);
    for(auto v:r)CHECK(std::isfinite(v)&&std::abs(v)<=1);
}
static void tap(Group& g,unsigned i,Control c){g.send(i,{c,1});g.send(i,{c,0});}
int main(){
    CHECK(close(musicalBeats(0),1./12));CHECK(close(musicalBeats(2),3./16));CHECK(close(musicalBeats(16),4));
    CHECK(close(tremoloBeats(0),1./48));CHECK(close(tremoloBeats(16),1));CHECK(close(reverseBeats(3),6));
    std::array<Performance,6> p;Group g;
    for(unsigned i=0;i<6;++i){p[i].prepare(8000,1,0);CHECK(g.attach(i,p[i]));}
    CHECK(!g.attach(6,p[0]));CHECK(!g.attach(5,p[0]));
    // Recording controls are linked, audio buffers independent.
    g.send(0,{Control::LooperLink,1});CHECK(g.linked(Link::Looper));
    tap(g,5,Control::Transport);
    for(unsigned i=0;i<6;++i){CHECK(p[i].engine().status().mode==Mode::Recording);frames(p[i],4000,float(i)*.1f);}
    tap(g,2,Control::Transport);
    for(auto& x:p)CHECK(x.engine().status().mode==Mode::Playing&&x.engine().status().frames==4000);
    // All six mixing controls protected even with every link active.
    g.send(2,{Control::ScratchLink,1});g.send(3,{Control::FxLink,1});
    for(auto id:{Control::InputVol,Control::OutputVol,Control::LoopVol})g.send(1,{id,.2f});
    for(auto id:{Control::InputMute,Control::OutputMute,Control::LoopMute})g.send(1,{id,1});
    for(unsigned i=0;i<6;++i){auto c=p[i].mixer();float v=i==1?.2f:1.f;
        CHECK(close(c.input,v)&&close(c.output,v)&&close(c.loop,v));
        CHECK(c.inputMute==(i==1)&&c.outputMute==(i==1)&&c.loopMute==(i==1));}
    for(auto id:{Control::InputMute,Control::OutputMute,Control::LoopMute})g.send(1,{id,0});
    // Scratch all linked loops at negative speed, freeze, resume without
    // changing the visual angle. AUTO restores exact underlying beat phase.
    g.send(1,{Control::AutoMode,1});
    for(auto& x:p){x.hostBeat(120,1);x.engine().syncPrototype(1);x.hostBeat(120,1.25);}
    g.send(5,{Control::ScratchBegin,1});g.send(5,{Control::ScratchRate,.375f}); // -2x
    for(auto& x:p){CHECK(x.engine().status().scratching);frames(x,100);CHECK(close(x.engine().status().position,800));}
    g.send(5,{Control::ScratchRate,.5f});
    for(auto& x:p){frames(x,100);CHECK(close(x.engine().status().position,800));}
    std::array<double,6> angles{};
    for(unsigned i=0;i<6;++i){p[i].hostBeat(120,1.5);angles[i]=p[i].engine().status().reelAngle;}
    tap(g,0,Control::ScratchEnd);
    for(unsigned i=0;i<6;++i){auto s=p[i].engine().status();CHECK(!s.scratching&&close(s.position,2000)&&close(s.reelAngle,angles[i]));}
    // Long-position block alignment does not depend on how many buffers passed.
    for(auto& x:p){x.hostBeat(120,12345.75);CHECK(close(x.engine().status().position,3000));}
    tap(g,4,Control::Stop);tap(g,4,Control::Transport);
    for(auto& x:p)CHECK(close(x.engine().status().position,3000));
    g.send(3,{Control::ScratchLink,0});CHECK(!g.linked(Link::Scratch));
    g.send(2,{Control::ScratchBegin,1});
    for(unsigned i=0;i<6;++i)CHECK(p[i].engine().status().scratching==(i==2));
    tap(g,2,Control::ScratchEnd);g.send(2,{Control::ScratchBegin,0});
    // Linked FX knobs and momentary/latch gestures.
    g.send(4,{Control::EchoMix,.77f});
    for(auto& x:p)CHECK(close(x.parameters().echoMix,.77f));
    tap(g,0,Control::Echo);tap(g,5,Control::Echo);
    for(auto& x:p)CHECK(x.fxActive(0));
    tap(g,1,Control::UnlatchAll);
    for(auto& x:p)CHECK(!x.fxActive(0)&&close(x.parameters().echoMix,.77f));
    // Hold for 3s: save; short tap: recall. No latch changes.
    g.send(0,{Control::Set1,1});for(auto& x:p)frames(x,24000);
    g.send(0,{Control::Set1,0});for(auto& x:p)CHECK(x.presets().valid[0]);
    g.send(5,{Control::EchoMix,.1f});tap(g,2,Control::Set1);
    for(auto& x:p)CHECK(close(x.parameters().echoMix,.77f)&&!x.fxActive(0));
    // Snapshots round trip through portable host-facing representation.
    auto save=p[0].presets();p[5].loadPresets(save);
    CHECK(p[5].presets().valid[0]);
    // RND uses shared beat and seed while FX linked; repeats don't select twice.
    g.send(1,{Control::Random,1});
    int prev=-1;
    for(int beat=30;beat<48;++beat){
        for(auto& x:p){x.hostBeat(120,beat);frames(x,1);CHECK(x.randomSelection()>=0&&x.randomSelection()<9);}
        int curr=p[0].randomSelection();CHECK(curr!=prev);for(auto& x:p)CHECK(x.randomSelection()==curr);prev=curr;
    }
    g.send(1,{Control::Random,0});
    for(auto& x:p){frames(x,1);CHECK(x.randomSelection()==-1);}
    // MIDI notes and relative CC translated into portable events.
    MidiLearn midi;midi.learn(Control::Pad25,{true,MidiKind::Note,0,36});midi.learn(Control::EchoMix,{true,MidiKind::Relative,0,10});
    midi.value(Control::EchoMix,.5f);
    midi.receive(MidiKind::Note,0,36,100,[&](Event e){g.send(0,e);});
    for(auto& x:p)CHECK(x.engine().status().pad==0);
    midi.receive(MidiKind::Note,0,36,0,[&](Event e){g.send(0,e);});
    for(auto& x:p)CHECK(x.engine().status().mode==Mode::Stopped);
    midi.receive(MidiKind::CC,0,10,1,[&](Event e){g.send(0,e);});
    for(auto& x:p)CHECK(close(x.parameters().echoMix,.5+1./127));
    // Absolute knobs wait for the nearest step or a crossing, in either direction.
    MidiLearn pickup;
    constexpr auto level=Control::LoopVol;
    pickup.value(level,.5f);
    pickup.learn(level,{true,MidiKind::CC,2,7});
    int sent=0;
    auto cc=[&](unsigned value){
        pickup.receive(MidiKind::CC,2,7,value,[&](Event e){
            CHECK(e.id==level&&close(e.value,value/127.0));
            ++sent;pickup.value(level,e.value);
        });
    };
    cc(0);cc(63);CHECK(sent==0);
    cc(66);cc(100);CHECK(sent==2);
    pickup.value(level,.25f);cc(90);CHECK(sent==2);
    cc(28);CHECK(sent==3);
    pickup.value(level,1);cc(127);CHECK(sent==4);
    pickup.clear(level);cc(10);CHECK(sent==4);
    pickup.learn(level,{true,MidiKind::CC,2,7});cc(10);CHECK(sent==4);
    pickup.learn(Control::Stop,{true,MidiKind::CC,2,8});
    pickup.receive(MidiKind::CC,2,8,127,[&](Event e){CHECK(e.id==Control::Stop);++sent;});
    CHECK(sent==5);
    std::cout<<"PASS: MIDI CC pickup, recall, re-learn and button bypass\n";
    // Reverse chunk, first repeat at half-right, next reverse repeat swapped.
    ReverseEcho re;re.prepare(8000);
    for(int i=0;i<4000;++i)re.process({},true,0,1,1,.5,120,4);
    Stereo y{};
    for(int i=0;i<4000;++i)y=re.process(i==3999?Stereo{.4f,.4f}:Stereo{},true,0,1,1,.5,120,4);
    y=re.process({},true,0,1,1,.5,120,4);CHECK(close(y.l,.4)&&close(y.r,.2));
    for(int i=0;i<3999;++i)re.process({},true,0,1,1,.5,120,4);
    for(int i=0;i<4000;++i)y=re.process({},true,0,1,1,.5,120,4);
    CHECK(close(y.l,.1)&&close(y.r,.2));
    // DSP rack stability smoke test: all new processors, including high resonance.
    Rack rack;rack.prepare(8000);FxControls f;f.echo=f.reverseEcho=f.verb=f.tremolo=f.phaser=f.tubeBit=f.chorus=true;
    f.hpf=.2;f.lpf=.7;f.hpfRes=f.lpfRes=1;f.echoFeedback=f.reverseFeedback=1;f.phaseRes=f.chorusRes=1;f.rateBeats=float(tremoloBeats(0));
    for(int i=0;i<20000;++i){y=rack.process({i%100==0?.2f:0,0},f,120);CHECK(std::isfinite(y.l)&&std::isfinite(y.r));}
    std::cout<<"PASS: 17/17/5 timing, six-peer links, protected mix/mutes, group scratch, host phase, snapshots, unlatch, random, MIDI routing, reverse echo, rack finite output\n";
}
