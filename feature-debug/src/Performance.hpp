#pragma once
#include "Looper.hpp"
#include "Gesture.hpp"
#include <optional>

namespace livevil {
// Control IDs shared by the native engine, future touchscreen skin, and MIDI.
// Values for all knobs are normalized 0..1; pan uses center = 0.5.
// Actions use 1 on press and 0 on release. No audio is shared between peers.
enum class Control : unsigned {
    InputVol,InputMute,OutputVol,OutputMute,LoopVol,LoopMute,
    RecVol,RecMute,Monitor,LoopPan,AutoPan,Transport,Stop,Clear,DoubleLength,
    Undo,Redo,HalfTime,DoubleTime,NormalTime,KeepFirst,KeepSecond,Reverse,
    Pad25,Pad50,Pad75,Pad100,AutoMode,
    ScratchBegin,ScratchRate,ScratchEnd,
    Echo,Verb,Trem,Phaser,ReverseEcho,Tube,Chorus,Random,Set1,Set2,UnlatchAll,
    EchoTime,EchoTone,EchoMix,EchoFeedback,VerbTone,VerbDecay,VerbMix,VerbPan,
    TremTime,TremWaveShape,TremMix,TremPan,PhaseTime,PhaseRes,PhaseMix,PhasePan,
    ReverseTime,ReverseTone,ReverseMix,ReverseFeedback,TubeGain,TubeBit,TubeTone,TubePan,
    ChorusTime,ChorusRes,ChorusMix,ChorusPan,HPF,HPFRes,LPF,LPFRes,Pitch,Pre,
    ScratchLink,LooperLink,FxLink,
    Record,Play,Overdub,VinylForward,VinylBackward,ScratchWheel,SyncToMpc,PitchLock,Tempo,Pitch2,Pitch5,Pitch7,HPFEnable,LPFEnable,PitchEnable,TempoFollow,Count
};
struct Event {Control id;float value;};
enum class Link {None,Scratch,Looper,Fx};
inline Link linkFor(Control c){
    if((c>=Control::ScratchBegin&&c<=Control::ScratchEnd)||c==Control::VinylForward||c==Control::VinylBackward||c==Control::ScratchWheel)return Link::Scratch;
    if((c>=Control::RecVol&&c<=Control::AutoMode)||c==Control::Record||c==Control::Play||c==Control::Overdub||c==Control::SyncToMpc||c==Control::PitchLock)return Link::Looper;
    if((c>=Control::Echo&&c<=Control::Pre)||c==Control::Pitch2||c==Control::Pitch5||c==Control::Pitch7||c==Control::HPFEnable||c==Control::LPFEnable||c==Control::PitchEnable)return Link::Fx;
    return Link::None; // protected mixing controls never broadcast
}
inline bool knob(Control c) {
    return c==Control::InputVol||c==Control::OutputVol||c==Control::LoopVol||
        c==Control::RecVol||c==Control::LoopPan||c==Control::ScratchRate||c==Control::VinylForward||c==Control::VinylBackward||c==Control::ScratchWheel||c==Control::Tempo||
        (c>=Control::EchoTime&&c<=Control::Pitch);
}

inline bool scratchControl(Control c){return c==Control::ScratchRate||c==Control::VinylForward||c==Control::VinylBackward||c==Control::ScratchWheel;}

class Performance {
    Looper engine_;
    Controls c_{};
    FxControls parameters_{};
    std::array<HoldLatch,8> latches_{}; // seven FX + RND
    std::array<HoldLatch,3> mute_{};
    std::array<bool,unsigned(Control::Count)> down_{};
    struct SnapshotButton {bool pressed=false,saved=false;std::uint64_t start=0;};
    std::array<SnapshotButton,2> buttons_{};
    double sr_=44100,bpm_=120,beat_=0;
    std::uint64_t clock_=0;
    std::int64_t previousBeat_=0;
    int selected_=-1;
    float vinylForward_=0,vinylBackward_=0,wheel_=0;
    std::uint64_t wheelUntil_=0;
    bool tempoFollow_=true;
    bool pitchLock_=true,hpfOn_=true,lpfOn_=true;
    HoldLatch pitchGate_;
    std::array<bool,3> localLinks_{};
    bool randomWas_=false,groupRandom_=false;
    std::uint32_t seed_=1;
    static std::uint32_t hash(std::uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
    static float pan(float v){return v*2-1;}
    static int choice(float v,int last){return int(std::lround(v*last));}
    static constexpr unsigned fxFirst=unsigned(Control::Echo);
    static constexpr unsigned paramFirst=unsigned(Control::EchoTime);
    static constexpr unsigned paramCount=unsigned(Control::Pre)-paramFirst+1;
public:
    // Snapshot state deliberately has no audio buffers or activation/latch fields.
    using Snapshot=std::array<float,paramCount>;
    struct Presets {std::array<Snapshot,2> values{};std::array<bool,2> valid{};};
private:
    Snapshot values_{};
    Presets presets_{};
    std::uint32_t presetRevision_=0;
    void setParam(Control id,float v){
        values_[unsigned(id)-paramFirst]=v;
        auto& f=parameters_;
        switch(id){
        case Control::EchoTime:f.echoDivision=choice(v,16);break;
        case Control::EchoTone:f.echoTone=v;break;case Control::EchoMix:f.echoMix=v;break;case Control::EchoFeedback:f.echoFeedback=v;break;
        case Control::VerbTone:f.verbTone=v;break;case Control::VerbDecay:f.verbDecay=v;break;case Control::VerbMix:f.verbMix=v;break;case Control::VerbPan:f.verbPan=pan(v);break;
        case Control::TremTime:f.rateBeats=float(tremoloBeats(choice(v,16)));break;
        case Control::TremWaveShape:f.shape=v;f.depth=1;break;case Control::TremMix:f.mix=v;break;case Control::TremPan:f.tremPan=pan(v);break;
        case Control::PhaseTime:f.phaseDivision=choice(v,16);break;case Control::PhaseRes:f.phaseRes=v;break;case Control::PhaseMix:f.phaseMix=v;break;case Control::PhasePan:f.phasePan=pan(v);break;
        case Control::ReverseTime:f.reverseDivision=choice(v,4);break;case Control::ReverseTone:f.reverseTone=v;break;case Control::ReverseMix:f.reverseMix=v;break;case Control::ReverseFeedback:f.reverseFeedback=v;break;
        case Control::TubeGain:f.gain=v;break;case Control::TubeBit:f.bit=v;break;case Control::TubeTone:f.tone=v;break;case Control::TubePan:f.pan=pan(v);break;
        case Control::ChorusTime:f.chorusTime=v;break;case Control::ChorusRes:f.chorusRes=v;break;case Control::ChorusMix:f.chorusMix=v;break;case Control::ChorusPan:f.chorusPan=pan(v);break;
        case Control::HPF:f.hpf=v;break;case Control::HPFRes:f.hpfRes=v;break;case Control::LPF:f.lpf=v;break;case Control::LPFRes:f.lpfRes=v;break;
        case Control::Pitch:f.pitch=v;break;case Control::Pre:f.pre=v>=.5f;break;default:break;
        }
    }
    void initialParameters(){
        const Snapshot initial{{10.f/16,1,.35f,.35f, .5f,.5f,.35f,.5f,
            1,1,1,.5f,13.f/16,.5f,.5f,.5f,.5f,1,.35f,.35f,
            0,0,.5f,.5f,.25f,.3f,.5f,.5f,0,0,1,0,1,0}};
        recall(initial);
    }
    void updateScratch(){
        double rate=wheel_!=0?wheel_:8.*(vinylForward_-vinylBackward_);
        if(rate==0&&vinylForward_==0&&vinylBackward_==0){engine_.scratchEnd();return;}
        if(engine_.status().scratching||engine_.scratchBegin())engine_.scratchMove(rate);
    }
    void tickSnapshots(){
        for(unsigned i=0;i<2;++i){auto& b=buttons_[i];if(b.pressed&&!b.saved&&clock_-b.start>=std::uint64_t(sr_*3)){
            presets_.values[i]=values_;presets_.valid[i]=true;b.saved=true;++presetRevision_;
        }}
    }
    void snapshot(unsigned i,bool press){
        auto& b=buttons_[i];
        if(press&&!b.pressed){b={true,false,clock_};}
        else if(!press&&b.pressed){
            tickSnapshots();
            if(!b.saved&&presets_.valid[i])recall(presets_.values[i]);
            b.pressed=false;
        }
    }
public:
    explicit Performance(std::uint32_t seed=1):seed_(seed){initialParameters();}
    void prepare(double sr,double seconds=30,double fade=3){
        engine_.prepare(sr,seconds,fade);sr_=std::clamp(sr,8000.,192000.);
        clock_=0;beat_=0;bpm_=120;latches_={};mute_={};buttons_={};down_={};randomWas_=false;selected_=-1;c_={};vinylForward_=vinylBackward_=wheel_=0;wheelUntil_=0;pitchLock_=true;hpfOn_=lpfOn_=true;pitchGate_={};engine_.pitchLock(true);
    }
    void resetTransient(){
        engine_.scratchEnd();engine_.stop();engine_.reverse(false);vinylForward_=vinylBackward_=wheel_=0;wheelUntil_=0;
        latches_={};mute_={};buttons_={};down_={};randomWas_=false;selected_=-1;pitchGate_={};
        c_.inputMute=c_.outputMute=c_.loopMute=false;engine_.controls(c_);
    }
    Looper& engine(){return engine_;}
    const Controls& mixer() const{return c_;}
    const FxControls& parameters() const{return parameters_;}
    const Snapshot& snapshotValues() const{return values_;}
    Presets presets()const{return presets_;}
    std::uint32_t presetRevision()const{return presetRevision_;}
    void loadPresets(const Presets& p){presets_=p;for(auto& s:presets_.values)for(auto& v:s)v=u01(v);++presetRevision_;}
    void recall(const Snapshot& s){for(unsigned i=0;i<paramCount;++i)setParam(Control(paramFirst+i),u01(s[i]));}
    void linkedRandom(bool v){groupRandom_=v;}
    int randomSelection()const{return selected_;} // 0..6 normal FX, 7 HPF, 8 LPF
    bool fxActive(unsigned i)const{return i<latches_.size()&&latches_[i].active();}
    bool saved(unsigned i)const{return i<2&&buttons_[i].saved;}
    void hostBeat(double bpm,double q,bool valid=true,double bar=4){
        if(std::isfinite(bpm)&&bpm>=20&&bpm<=400)bpm_=bpm;
        if(valid&&std::isfinite(q)&&std::abs(q)<1e12)beat_=q;
        engine_.hostBeat(bpm,q,valid,bar);
    }
    double bpm()const{return bpm_;}
    bool linkEnabled(unsigned i)const{return i<3&&localLinks_[i];}
    bool followsTempo()const{return tempoFollow_;}
    bool wheelActive()const{return wheel_!=0;}
    bool filterOn(bool high)const{return high?hpfOn_:lpfOn_;}
    float controlValue(Control id)const{
        switch(id){
        case Control::InputVol:return c_.input;case Control::OutputVol:return c_.output;case Control::LoopVol:return c_.loop;case Control::RecVol:return c_.record;case Control::LoopPan:return (c_.loopPan+1)*.5f;case Control::Tempo:return float((bpm_-20)/380);
        default:if(id>=Control::EchoTime&&id<=Control::Pre)return values_[unsigned(id)-paramFirst];return id==Control::ScratchWheel||id==Control::ScratchRate?.5f:0.f;
        }
    }
    void apply(Event e){
        const auto id=e.id;
        if(id>=Control::Count||!std::isfinite(e.value))return;
        auto v=u01(e.value);auto ix=unsigned(id);bool press=v>=.5f;
        bool edge=press&&!down_[ix];down_[ix]=press;
        if(id>=Control::EchoTime&&id<=Control::Pre){setParam(id,v);return;}
        auto window=std::uint64_t(sr_*.30);
        if(id>=Control::Echo&&id<=Control::Random){
            latches_[ix-fxFirst].update(press,clock_,window);return;
        }
        switch(id){
        case Control::InputVol:c_.input=v;break;case Control::OutputVol:c_.output=v;break;case Control::LoopVol:c_.loop=v;break;
        case Control::InputMute:c_.inputMute=mute_[0].update(press,clock_,window);break;
        case Control::OutputMute:c_.outputMute=mute_[1].update(press,clock_,window);break;
        case Control::LoopMute:c_.loopMute=mute_[2].update(press,clock_,window);break;
        case Control::RecVol:c_.record=v;break;case Control::RecMute:c_.recordMute=press;break;case Control::Monitor:c_.monitor=press;break;
        case Control::LoopPan:c_.loopPan=pan(v);break;case Control::AutoPan:c_.autoPan=press;break;
        case Control::Record:if(edge)engine_.recordAction();break;
        case Control::Play:if(edge)engine_.play();break;
        case Control::Overdub:if(edge)engine_.overdubAction();break;
        case Control::VinylForward:vinylForward_=v;updateScratch();break;
        case Control::VinylBackward:vinylBackward_=v;updateScratch();break;
        case Control::ScratchWheel:
            wheel_=std::abs(v-.5f)<=.004f?0.f:(v*2-1)*8;
            wheelUntil_=clock_+std::uint64_t(sr_*.12);updateScratch();break;
        case Control::SyncToMpc:if(edge)engine_.syncToTempo();break;
        case Control::HPFEnable:hpfOn_=press;break;case Control::LPFEnable:lpfOn_=press;break;
        case Control::PitchEnable:pitchGate_.update(press,clock_,window);break;
        case Control::PitchLock:pitchLock_=press;engine_.pitchLock(press);break;
        case Control::Tempo:hostBeat(20+380*v,0,false);break;
        case Control::TempoFollow:tempoFollow_=press;break;
        case Control::Pitch2:case Control::Pitch5:case Control::Pitch7:
            if(edge){setParam(Control::Pitch,1.f-(id==Control::Pitch2?2:id==Control::Pitch5?5:7)/12.f);}break;
        case Control::ScratchLink:case Control::LooperLink:case Control::FxLink:
            localLinks_[ix-unsigned(Control::ScratchLink)]=press;break;
        case Control::Transport:if(edge)engine_.transport();break;case Control::Stop:if(edge)engine_.stopTap();break;case Control::Clear:if(edge)engine_.clear();break;
        case Control::DoubleLength:if(edge)engine_.doubleLength();break;case Control::Undo:if(edge)engine_.undo();break;case Control::Redo:if(edge)engine_.redo();break;
        case Control::KeepFirst:if(edge)engine_.keepFirst();break;case Control::KeepSecond:if(edge)engine_.keepSecond();break;
        case Control::HalfTime:if(edge)engine_.speed(.5);break;case Control::DoubleTime:if(edge)engine_.speed(2);break;case Control::NormalTime:if(edge)engine_.speed(1);break;
        case Control::Reverse:engine_.reverse(press);break;case Control::AutoMode:engine_.autoSync(press);break;
        case Control::Pad25:case Control::Pad50:case Control::Pad75:case Control::Pad100:
            if(press&&edge)engine_.padDown(int(ix-unsigned(Control::Pad25)));else if(!press)engine_.padUp(int(ix-unsigned(Control::Pad25)));break;
        case Control::ScratchBegin:if(edge)engine_.scratchBegin();break;
        case Control::ScratchRate:engine_.scratchMove((v*2-1)*8);break;
        case Control::ScratchEnd:if(edge){vinylForward_=vinylBackward_=wheel_=0;engine_.scratchEnd();down_[unsigned(Control::ScratchBegin)]=false;}break;
        case Control::Set1:snapshot(0,press);break;case Control::Set2:snapshot(1,press);break;
        case Control::UnlatchAll:if(edge){for(auto& l:latches_)l.unlatch();pitchGate_.unlatch();selected_=-1;}break;
        default:break;
        }
        engine_.controls(c_);
    }
    // On group disconnect or mailbox overflow, release transient gates, not
    // stored knobs, persistent mode choices, or double-tap latched effects.
    void releaseLink(unsigned mask){
        if(mask&1){
            vinylForward_=vinylBackward_=wheel_=0;
            engine_.scratchEnd();down_[unsigned(Control::ScratchBegin)]=false;
            down_[unsigned(Control::ScratchEnd)]=false;
        }
        if(mask&2){
            engine_.cancelStopTap();
            apply({Control::Reverse,0});
            for(auto c:{Control::Pad25,Control::Pad50,Control::Pad75,Control::Pad100})apply({c,0});
            for(unsigned i=0;i<unsigned(Control::Count);++i)if(linkFor(Control(i))==Link::Looper&&!knob(Control(i)))down_[i]=false;
        }
        if(mask&4){
            for(unsigned i=0;i<latches_.size();++i){latches_[i].update(false,clock_,0);down_[fxFirst+i]=false;}
            pitchGate_.update(false,clock_,0);down_[unsigned(Control::PitchEnable)]=false;
            for(auto& b:buttons_)b.pressed=false;
            down_[unsigned(Control::Set1)]=down_[unsigned(Control::Set2)]=false;
            down_[unsigned(Control::UnlatchAll)]=false;
        }
    }
    void process(const float* l,const float* r,float* ol,float* or_,std::size_t n){
        for(std::size_t offset=0;offset<n;){
            tickSnapshots();
            if(wheel_!=0&&clock_>=wheelUntil_){wheel_=0;updateScratch();}
            // Update at the next quarter-note sample boundary, or after
            // at most 64 samples so parameter sweeps have bounded resolution.
            auto whole=std::int64_t(std::floor(beat_));double fraction=beat_-double(whole);
            auto count=std::min({n-offset,std::size_t(64),std::max<std::size_t>(1,std::size_t(std::ceil((1-fraction)*sr_*60/bpm_)))});
            auto f=parameters_;
            if(!hpfOn_)f.hpf=0;
            if(!lpfOn_)f.lpf=1;
            if(!pitchGate_.active())f.pitch=1;
            bool random=latches_[7].active();
            if(random&&(!randomWas_||whole!=previousBeat_)){
                const std::uint32_t seed=groupRandom_?0x4c764462u:seed_;
                // Guaranteed no immediate repeat over successive quarter notes.
                // Nine implemented effects; pitch is deliberately not selected
                // until its duration-preserving DSP is available.
                auto permutation=[&](std::int64_t block){
                    std::array<int,9> p{{0,1,2,3,4,5,6,7,8}};
                    auto bits=hash(std::uint32_t(block)^seed);
                    for(int j=8;j>0;--j){bits=hash(bits+unsigned(j));std::swap(p[std::size_t(j)],p[bits%unsigned(j+1)]);}
                    return p;
                };
                auto slot=int((whole%9+9)%9);auto block=(whole-slot)/9;
                auto p=permutation(block);
                if(p[0]==permutation(block-1)[8])std::swap(p[0],p[1]);
                int next=p[std::size_t(slot)];
                selected_=next;previousBeat_=whole;
            }
            if(!random)selected_=-1;
            randomWas_=random;
            auto enabled=[&](unsigned i){return latches_[i].active()||selected_==int(i);};
            f.echo=enabled(0);f.verb=enabled(1);f.tremolo=enabled(2);f.phaser=enabled(3);f.reverseEcho=enabled(4);f.tubeBit=enabled(5);f.chorus=enabled(6);
            float sweep=float(1-std::abs(2*fraction-1));
            if(selected_==7)f.hpf=std::max(f.hpf,sweep*.85f);
            if(selected_==8)f.lpf=std::min(f.lpf,1-sweep*.85f);
            engine_.effects(f);engine_.controls(c_);
            engine_.process(l?l+offset:nullptr,r?r+offset:nullptr,ol+offset,or_+offset,count);
            clock_+=count;beat_+=double(count)*bpm_/(60*sr_);offset+=count;
        }
        tickSnapshots();
    }
};

// Reference group router. Use on one serialized control/audio thread ONLY.
// It demonstrates exact six-peer semantics without relying on unknown MPC
// process boundaries or touching another instance's audio from a UI thread.
// Production SDK bridge must marshal timestamped events to each owner thread.
class Group {
    std::array<Performance*,6> members_{};
    std::array<bool,3> links_{};
public:
    bool attach(unsigned i,Performance& p){
        if(i>=members_.size()||members_[i])return false;
        for(auto* m:members_)if(m==&p)return false;
        members_[i]=&p;p.linkedRandom(links_[2]);return true;
    }
    void detach(unsigned i){if(i<members_.size())members_[i]=nullptr;}
    bool linked(Link l)const{return l!=Link::None&&links_[unsigned(l)-1];}
    void send(unsigned source,Event e){
        if(source>=members_.size()||!members_[source])return;
        if(e.id>=Control::ScratchLink&&e.id<=Control::FxLink){
            unsigned i=unsigned(e.id)-unsigned(Control::ScratchLink);bool was=links_[i];links_[i]=e.value>=.5f;
            if(i==2)for(auto* p:members_)if(p)p->linkedRandom(links_[2]);
            // Release all grabbed platters if the group is disconnected.
            if(i==0&&was&&!links_[i])for(auto* p:members_)if(p){p->apply({Control::VinylForward,0});p->apply({Control::VinylBackward,0});p->apply({Control::ScratchWheel,.5f});p->apply({Control::ScratchEnd,1});p->apply({Control::ScratchEnd,0});}
            return;
        }
        auto* origin=members_[source];
        // Recall applies the source snapshot's exact knob values to linked peers,
        // preserving each peer's stored snapshots.
        if(linked(Link::Fx)&&(e.id==Control::Set1||e.id==Control::Set2)){
            origin->apply(e);
            if(e.value>=.5f){for(unsigned i=0;i<6;++i)if(i!=source&&members_[i])members_[i]->apply(e);}
            else{
                auto after=origin->snapshotValues();unsigned index=e.id==Control::Set1?0:1;
                bool recallOrigin=origin->presets().valid[index]&&!origin->saved(index);
                for(unsigned i=0;i<6;++i)if(i!=source&&members_[i]){members_[i]->apply(e);if(recallOrigin)members_[i]->recall(after);}
            }
            return;
        }
        origin->apply(e);
        if(linked(linkFor(e.id)))for(unsigned i=0;i<6;++i)if(i!=source&&members_[i])members_[i]->apply(e);
    }
};

// Channels are zero-based internally, displayed as 1–16. 0/127 are MIDI endpoints.
enum class MidiKind {CC,Note,Relative};
struct MidiBinding {
    bool valid=false;MidiKind kind=MidiKind::CC;unsigned channel=0,number=0;
    unsigned minimum=0,maximum=127;bool reversed=false;
};
inline bool validBinding(const MidiBinding& b){
    return unsigned(b.kind)<=unsigned(MidiKind::Relative)&&b.channel<16&&b.number<128&&b.minimum<=b.maximum&&b.maximum<128;
}
inline std::uint32_t packBinding(const MidiBinding& b){
    return (b.valid?1u:0u)|(unsigned(b.kind)<<1)|(b.channel<<3)|(b.number<<7)|(b.minimum<<14)|(b.maximum<<21)|(unsigned(b.reversed)<<28);
}
inline MidiBinding unpackBinding(std::uint32_t v){
    MidiBinding b{bool(v&1),MidiKind((v>>1)&3),(v>>3)&15,(v>>7)&127,(v>>14)&127,(v>>21)&127,bool((v>>28)&1)};
    return validBinding(b)?b:MidiBinding{};
}
class MidiLearn {
    struct Pickup { bool waiting=false; int previous=-1; };
    std::array<Pickup,unsigned(Control::Count)> pickup_{};
    std::array<MidiBinding,unsigned(Control::Count)> map_{};
    std::array<float,unsigned(Control::Count)> current_{};
    std::array<bool,unsigned(Control::Count)> active_{};
    void arm(Control c){
        auto i=unsigned(c);
        pickup_[i]={knob(c)&&!scratchControl(c)&&map_[i].kind==MidiKind::CC&&map_[i].minimum!=map_[i].maximum,-1};
    }
    static float mapped(const MidiBinding& b,unsigned raw){
        float v=b.maximum==b.minimum?(raw>=b.minimum?1.f:0.f):
            u01((float(raw)-float(b.minimum))/float(b.maximum-b.minimum));
        return b.reversed?1-v:v;
    }
public:
    void learn(Control c,MidiBinding b){
        if(c<Control::Count&&validBinding(b)){b.valid=true;map_[unsigned(c)]=b;active_[unsigned(c)]=false;arm(c);}
    }
    void clear(Control c){if(c<Control::Count){map_[unsigned(c)]={};active_[unsigned(c)]=false;}}
    template<class Fn> void release(Control c,Fn fn){
        if(c>=Control::Count)return;
        auto i=unsigned(c);
        if(active_[i])fn(Event{c,c==Control::ScratchWheel||c==Control::ScratchRate?.5f:0.f});
        active_[i]=false;
    }
    template<class Fn> void releaseChannel(unsigned channel,Fn fn){
        for(unsigned i=0;i<map_.size();++i)if(map_[i].valid&&map_[i].channel==channel)release(Control(i),fn);
    }
    void value(Control c,float v){
        if(c>=Control::Count||!std::isfinite(v))return;
        auto& current=current_[unsigned(c)];
        if(current!=u01(v)){current=u01(v);arm(c);}
    }
    void resetGates(){active_.fill(false);for(unsigned i=0;i<map_.size();++i)arm(Control(i));}
    const auto& mappings()const{return map_;}
    template<class Fn> void receive(MidiKind kind,unsigned channel,unsigned number,unsigned value,Fn fn,Control skip=Control::Count){
        if(channel>=16||number>=128||value>=128)return;
        for(unsigned i=0;i<map_.size();++i){
            const auto& b=map_[i];auto c=Control(i);
            if(c==skip||!b.valid||b.channel!=channel||b.number!=number)continue;
            if(kind==MidiKind::Note?b.kind!=MidiKind::Note:b.kind==MidiKind::Note)continue;
            auto& pickup=pickup_[i];
            if(pickup.waiting){
                float targetValue=b.reversed?1-current_[i]:current_[i];
                int target=int(std::lround(b.minimum+targetValue*(b.maximum-b.minimum)));
                int diff=int(value)-target,previous=pickup.previous;pickup.previous=int(value);
                if(diff!=0&&(previous<0||(previous-target)*diff>0))continue;
                pickup.waiting=false;
            }
            float v=mapped(b,value);
            if(b.kind==MidiKind::Note){
                bool on=(value!=0)!=b.reversed;
                // Real Note Off (including velocity-zero Note On) is binary for actions.
                // For continuous knobs the two endpoints are the configured output limits.
                v=knob(c)&&!scratchControl(c)?float(on?b.maximum:b.minimum)/127.f:(on?1.f:0.f);
                if(c==Control::ScratchWheel||c==Control::ScratchRate)v=on?1.f:.5f;
            }
            if(b.kind==MidiKind::Relative){
                int delta=value<64?int(value):int(value)-128;
                if(b.reversed)delta=-delta;
                if(c==Control::ScratchWheel||c==Control::ScratchRate)
                    v=u01(.5f+float(delta)/16.f);
                else if(c==Control::VinylForward||c==Control::VinylBackward)
                    v=u01(float(delta)/8.f);
                else if(!knob(c)){
                    if(delta==0)continue;
                    v=delta>0?1.f:0.f;
                }else v=std::clamp(current_[i]+float(delta)/127,b.minimum/127.f,b.maximum/127.f);
            }
            if(c==Control::ScratchWheel&&b.kind==MidiKind::CC&&value==64&&b.minimum==0&&b.maximum==127)v=.5f;
            if(!knob(c))v=v>=.5f?1.f:0.f;
            if(!knob(c)||scratchControl(c))active_[i]=c==Control::ScratchWheel||c==Control::ScratchRate?std::abs(v-.5f)>.004f:v>0;
            current_[i]=v;fn(Event{c,v});
        }
    }
};
}
