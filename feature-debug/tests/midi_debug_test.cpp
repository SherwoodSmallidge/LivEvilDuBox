#include "../src/PageLayout.hpp"
#include "../src/BeatLamp.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <set>
using namespace livevil;
int main(){
    MidiLearn m; Event e{}; int n=0;auto emit=[&](Event x){e=x;++n;};
    // All channel and controller/note endpoints, with and without inversion.
    for(unsigned ch=0;ch<16;++ch)for(unsigned num=0;num<128;++num){
        for(bool rev:{false,true}){
            m.learn(Control::Echo,{true,MidiKind::Note,ch,num,0,127,rev});
            int old=n;
            m.receive(MidiKind::Note,(ch+1)%16,num,127,emit);assert(n==old);
            m.receive(MidiKind::Note,ch,(num+1)%128,0,emit);assert(n==old);
            m.receive(MidiKind::Note,ch,num,1,emit);assert(e.value==(rev?0:1));
            m.receive(MidiKind::Note,ch,num,0,emit);assert(e.value==(rev?1:0));
            m.releaseChannel(ch,emit);assert(e.value==0);
            m.clear(Control::Echo);
        }
    }
    // Learn note-up suppression is per binding; other active maps can release.
    m.learn(Control::Echo,{true,MidiKind::Note,0,41,0,127,true});
    m.learn(Control::Verb,{true,MidiKind::Note,0,41});
    m.receive(MidiKind::Note,0,41,127,emit);
    int old=n;m.receive(MidiKind::Note,0,41,0,emit,Control::Echo);
    assert(n==old+1&&e.id==Control::Verb&&e.value==0);
    // Relative switches respond to direction rather than requiring 64 ticks.
    m.learn(Control::Reverse,{true,MidiKind::Relative,15,127});
    m.receive(MidiKind::CC,15,127,1,emit);assert(e.value==1);
    m.receive(MidiKind::CC,15,127,127,emit);assert(e.value==0);
    old=n;m.receive(MidiKind::CC,15,127,0,emit);assert(n==old);
    m.clear(Control::Reverse);
    m.learn(Control::InputVol,{true,MidiKind::CC,15,127,64,64,false});
    m.receive(MidiKind::CC,15,127,0,emit);assert(e.value==0);
    m.receive(MidiKind::CC,15,127,127,emit);assert(e.value==1);
    m.resetGates();old=n;m.releaseChannel(0,emit);assert(n==old);
    // Every mapped function belongs to one of the 6 performance pages;
    // MIDI editor is the seventh page, and shares duplicate Master mappings.
    std::set<unsigned> pages;
    for(auto row:pageFunctions){assert(row.control<Control::Count);pages.insert(row.page);}
    assert(pages.size()==6&&*pages.begin()==1&&*pages.rbegin()==6);
    BeatLamp lamp;
    for(double bpm:{60.,120.,240.}){
        int period=int(48000*60/bpm);
        lamp.reset();assert(lamp.lit()&&lamp.glow()==1);
        lamp.advance(bpm,48000,period/4);assert(lamp.glow()==.5f);
        lamp.advance(bpm,48000,period/4);assert(lamp.glow()==0);
        lamp.reset();
        lamp.advance(bpm,48000,period/2);assert(!lamp.lit());
        lamp.advance(bpm,48000,period/2);assert(lamp.lit()&&lamp.glow()==1);
        lamp.advance(bpm,48000,0,true,3.5);assert(!lamp.lit()&&lamp.glow()==0);
        lamp.advance(bpm,48000,0,true,4.01);assert(lamp.lit()&&lamp.glow()==1);
        lamp.advance(bpm,48000,0,true,-.5);assert(!lamp.lit());
    }
    std::cout<<"PASS: exhaustive 16-channel/128-note inversion, exact route, learn-release isolation, relative CC gates, equal CC limits, reset, six mapping pages and beat lamp at 60/120/240 BPM\n";
}
