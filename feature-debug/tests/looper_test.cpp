#include "../src/Looper.hpp"
#include "../src/Gesture.hpp"
#include <iostream>
#include <cstdlib>
#include <vector>
#include <limits>
using namespace livevil;
#define CHECK(x) do { if(!(x)){std::cerr<<"FAIL "<<__LINE__<<": "<<#x<<"\n"; std::exit(1);} }while(0)
static bool eq(float a,float b){return std::abs(a-b)<1e-5;}
static std::vector<float> run(Looper& l,std::vector<float> x){
    auto r=x;
    l.process(x.data(),r.data(),x.data(),r.data(),x.size());
    for(auto v:x)CHECK(std::isfinite(v));
    return x;
}
static void zeros(Looper& l,int n){run(l,std::vector<float>(n));}
static void wait(Looper& l){for(int i=0;l.status().busy&&i<100000;++i)zeros(l,1);CHECK(!l.status().busy);}
static void record(Looper& l){
    l.transport();run(l,{.1,.2,.3,.4,.5,.6,.7,.8});l.transport();CHECK(l.status().frames==8);
}
int main(){
    Looper l;l.prepare(8000,.02,0);Controls c;c.monitor=false;l.controls(c);
    record(l);auto x=run(l,{0,0,0,0,0,0,0,0,0});CHECK(eq(x[0],.1)&&eq(x[7],.8)&&eq(x[8],.1));
    l.padDown(1);x=run(l,{0,0,0,0,0});CHECK(eq(x[0],.3)&&eq(x[1],.4)&&eq(x[2],.3));
    l.padDown(3);l.padUp(1);CHECK(l.status().pad==3);x=run(l,{0,0,0});CHECK(eq(x[0],.7)&&eq(x[1],.8)&&eq(x[2],.7));
    l.padUp(3);CHECK(l.status().mode==Mode::Stopped);CHECK(eq(run(l,{0})[0],0));l.play();CHECK(eq(run(l,{0})[0],.1));
    l.doubleLength();wait(l);CHECK(l.status().frames==16);l.play();x=run(l,std::vector<float>(16));CHECK(eq(x[0],.1)&&eq(x[8],.1)&&eq(x[15],.8));
    l.undo();CHECK(l.status().frames==8);l.redo();CHECK(l.status().frames==16);
    l.undo();l.keepSecond();wait(l);CHECK(l.status().frames==4);l.play();CHECK(eq(run(l,{0})[0],.5));l.undo();CHECK(l.status().frames==8);l.redo();CHECK(l.status().frames==4);
    l.undo();l.keepFirst();wait(l);l.play();CHECK(eq(run(l,{0})[0],.1));CHECK(l.status().frames==4);l.undo();
    l.play();l.transport();wait(l);CHECK(l.status().mode==Mode::Overdub);
    run(l,std::vector<float>(8,.1));l.transport();l.play();CHECK(eq(run(l,{0})[0],.2));l.undo();l.play();CHECK(eq(run(l,{0})[0],.1));l.redo();l.play();CHECK(eq(run(l,{0})[0],.2));
    l.reverse(true);l.play();x=run(l,{0,0,0});CHECK(eq(x[0],.2)&&eq(x[1],.9));l.reverse(false);
    l.speed(.5);l.play();x=run(l,{0,0,0});CHECK(eq(x[0],.2)&&eq(x[1],.25)&&eq(x[2],.3));l.speed(2);l.play();x=run(l,{0,0,0});CHECK(eq(x[0],.2)&&eq(x[1],.4));l.speed(1);
    l.stopTap();l.stopTap();CHECK(l.status().frames==0);l.undo();CHECK(l.status().frames==8);l.redo();CHECK(l.status().frames==0);
    // A single STOP retains audio; only two presses within 300ms erase.
    {
        Looper a;a.prepare(8000,1,0);a.controls(c);record(a);
        a.stopTap();CHECK(a.status().mode==Mode::Stopped&&a.status().frames==8);
        zeros(a,2401);a.stopTap();CHECK(a.status().frames==8);
        zeros(a,2400);a.stopTap();CHECK(a.status().frames==0);
        a.clear();a.stopTap();a.stopTap(); // repeated empty clear preserves undo
        a.undo();CHECK(a.status().frames==8&&a.status().mode==Mode::Stopped);
        a.stopTap();CHECK(a.status().frames==8); // restored loop not erased by stale tap
        a.play();CHECK(eq(run(a,{0})[0],.1));
        a.stopTap();a.play();a.stopTap();CHECK(a.status().frames==8);
        a.stop();a.stopTap();CHECK(a.status().frames==8); // direct stop/reset disarms
        a.clear();a.undo();a.redo();CHECK(a.status().frames==0);a.undo();
        a.play();CHECK(eq(run(a,{0})[0],.1));
        // Restore synced beat length even if the BPM changed while empty.
        a.clear();a.undo();a.syncToTempo();a.clear();a.tempo(60);a.undo();
        a.play();zeros(a,100);CHECK(a.status().frames==8);
        CHECK(a.status().position>0&&a.status().position<1); // preserved quarter-beat length
    }
    std::cout<<"PASS: timed STOP/clear, undo/redo audio, repeated empty clears, stale-gesture cancellation and synced loop recall\n";
    c.recordMute=true;c.monitor=true;l.controls(c);l.transport();CHECK(eq(run(l,{.4,.4,.4,.4})[0],.4));l.transport();c.monitor=false;l.controls(c);CHECK(eq(run(l,{0})[0],0));
    l.clear();l.transport();zeros(l,1000);CHECK(l.status().frames==l.capacity());CHECK(l.status().mode==Mode::Playing);l.doubleLength();CHECK(!l.status().busy);
    c.outputMute=true;c.monitor=true;l.controls(c);CHECK(eq(run(l,{1})[0],0));c.outputMute=false;l.controls(c);
    auto nan=std::numeric_limits<float>::quiet_NaN();CHECK(std::isfinite(run(l,{nan})[0]));
    l.tempo(90,3);CHECK(l.status().bpm==90);
    CHECK(l.status().bars>0);
    // Hold and double-tap latch with single tap to unlatch.
    HoldLatch h;CHECK(h.update(true,0,300));CHECK(!h.update(false,30,300));
    CHECK(h.update(true,100,300));CHECK(h.update(false,130,300));
    CHECK(!h.update(true,400,300));CHECK(!h.update(false,430,300));
    Rack rack;rack.prepare(8000);FxControls fx;fx.tremolo=true;fx.shape=1;
    CHECK(eq(rack.process({.5,.5},fx,120).l,.5));
    Stereo y{};for(int i=0;i<2100;++i)y=rack.process({.5,.5},fx,120);
    CHECK(eq(y.l,0));fx.tremolo=false;fx.tubeBit=true;fx.bit=1;fx.tone=1;fx.pan=1;
    y=rack.process({.33,.33},fx,120);CHECK(eq(y.l,0)&&eq(y.r,.5));
    // Verify PRE records processed audio; POST does not.
    Looper pre;pre.prepare(8000,.02,0);Controls pc;pc.monitor=false;pre.controls(pc);
    fx.pre=true;pre.effects(fx);pre.transport();run(pre,{.33,.33,.33,.33});pre.transport();pre.effects({});CHECK(eq(run(pre,{0})[0],0));
    Looper post;post.prepare(8000,.02,0);post.controls(pc);fx.pre=false;post.effects(fx);
    post.transport();run(post,{.33,.33,.33,.33});post.transport();post.effects({});CHECK(eq(run(post,{0})[0],.33));
    // Echo: at 120 BPM, straight 1/32 = 500 frames at 8 kHz.
    Echo e;e.prepare(8000);
    CHECK(std::abs(Echo::beats(1)-.125)<1e-9);
    CHECK(std::abs(Echo::beats(0)-1./12)<1e-9);
    CHECK(Echo::beats(16,3)==3);
    for(float fb : {0.f,.5f,1.f}){
        e.clear();
        for(int n=0;n<100;++n)e.process({},true,1,1,1,fb,120,4);
        e.process({.2f,-.1f},true,1,1,1,fb,120,4);
        for(int n=1;n<=4000;++n){
            auto v=e.process({},true,1,1,1,fb,120,4);
            float expected=n%500==0?.2f*std::pow(fb,n/500-1):0;
            if(n%500==0 && (n/500)%2==0){CHECK(eq(v.l,-expected*.25f));CHECK(eq(v.r,expected));}
            else {CHECK(eq(v.l,expected));CHECK(eq(v.r,-expected*.25f));}
        }
    }
    e.clear();
    for(int n=0;n<100;++n)e.process({},true,1,1,1,1,120,4);
    e.process({.95f,0},true,1,1,1,1,120,4);
    for(int n=1;n<=1000;++n){
        auto v=e.process({},true,1,1,1,1,120,4);
        if(n==500)CHECK(eq(v.l,.95f));
        if(n==1000)CHECK(v.r<.95f&&v.r>.2f);
    }
    for(int n=0;n<4100;++n)e.process({},false,1,1,1,1,120,4);
    CHECK(eq(e.process({.3f,-.2f},false,1,1,1,1,120,4).l,.3f));
    std::cout<<"PASS: Echo timing, independent stereo, single repeat, feedback, unity low-level repeats, saturation and release\n";
    std::cout<<"PASS: hold/latch, tremolo, tube/bit, PRE/POST routing\n";
    std::cout<<"PASS: recording, playback, quarter pads, cuts, duplication, undo/redo, overdub, reverse, speed, clear, silent capture, bounds, mute, finite output, tempo readout\n";
}
