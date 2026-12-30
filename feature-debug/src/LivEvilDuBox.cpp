// Developer: Sherwood Smallidge
// SDK-facing adapter; requires the real inMusic MPC Plugin Builder SDK.
// See docs/MPC_BUILD.md. No host calls or allocations in process().
#include "mpc_plugin.h"
#include "PageLayout.hpp"
#include "LinkBus.hpp"
#include "BeatLamp.hpp"
#include "SnapshotState.hpp"
#include <atomic>

class LivEvilDuBox final : public mpc::Plugin {
    enum P { Output,Input,Record,RecMute,InMute,OutMute,Monitor,AutoPan,
        Transport,Stop,Double,First,Second,Undo,Redo,Speed,Reverse,
        Pad1,Pad2,Pad3,Pad4,Pre,Trem,TremRate,TremWaveShape,TremMix,LegacyTremShape,
        Tube,Gain,Bit,Tone,Pan,EchoOn,EchoRate,EchoTone,EchoMix,EchoFeedback,LoopVol,LoopMute,LoopPan,TremPan,VerbOn,VerbTone,VerbDecay,VerbMix,VerbPan,
        PhaseOn,PhaseRate,PhaseRes,PhaseMix,PhasePan,RevEchoOn,RevEchoRate,RevEchoTone,RevEchoMix,RevEchoFeedback,
        ChorusOn,ChorusTime,ChorusRes,ChorusMix,ChorusPan,HPF,HPFRes,LPF,LPFRes,Clear,Rnd,Set1,Set2,Unlatch,
        Rec,Play,Overdub,Half,Normal,Twice,VinylFwd,VinylBack,Wheel,AutoMode,Sync,PitchLock,ScratchLink,LooperLink,FxLink,Pitch,Pitch2,Pitch5,Pitch7,Tempo,BpmDisplay,
        MapPage,MapFunction,MapChannel,MapType,MapNumber,MapMin,MapMax,MapReverse,MapEnabled,MapLearn,MapCut,MapClear,MapSave,MapLoad,MidiIn,HPFEnable,LPFEnable,PitchEnable,LoopBars,LoopSeconds,LoopStatus,PeakL,PeakR,
        MapScroll,MapLearnTarget,LinkCount,HostTempoState,VuBacklight,TapePosition,VuL,VuR,InputLedL,InputLedR,RecordLedL,RecordLedR,OutputLedL,OutputLedR,HpfGraph,LpfGraph,LoopPosition,
        TableBase,TableEnd=TableBase+7*9,WaveBase=TableEnd,TempoFollowParam=WaveBase+60,BpmLamp,Count };
    livevil::Performance performance_;
    livevil::SnapshotState stagedSnapshots_,liveSnapshots_;
    std::atomic<std::uint32_t> appliedSnapshotGeneration_{0};
    std::uint32_t publishedSnapshotRevision_=0;
    void publishSnapshots(){
        auto revision=performance_.presetRevision();
        if(revision!=publishedSnapshotRevision_){
            liveSnapshots_.write(livevil::SnapshotState::pack(performance_.presets()));
            publishedSnapshotRevision_=revision;
        }
    }
    void restoreSnapshots(){
        if(stagedSnapshots_.generation()==appliedSnapshotGeneration_.load())return;
        livevil::SnapshotState::Words w{};std::uint32_t generation=0;
        if(!stagedSnapshots_.tryRead(w,generation))return;
        livevil::Performance::Presets p{};
        if(!livevil::SnapshotState::unpack(w,p))return;
        performance_.loadPresets(p);publishSnapshots();
        appliedSnapshotGeneration_.store(generation);
    }
    std::array<float,Count> last_{};
    std::array<bool,Count> blocked_{};
    bool armed_=false;
    using C=livevil::Control;
    static constexpr unsigned nc=unsigned(C::Count);
    livevil::LinkBus& bus_=livevil::processLinkBus();
    livevil::LinkBus::Handle linkHandle_{};
    livevil::LinkBus::Reader linkReader_{};
    bool firstLink_=false;
    mpc::Transport blockTransport_{};
    unsigned lastLinkMask_=0;
    void mirror(livevil::Event e){
        int p=parameterFor_[unsigned(e.id)];
        if(p>=0){setNormalised(p,e.value);last_[p]=e.value;}
    }
    void releaseLinked(unsigned mask){
        performance_.releaseLink(mask);
        for(unsigned i=0;i<nc;++i){
            C c=C(i);auto l=livevil::linkFor(c);
            if(l==livevil::Link::None||!(mask&(1u<<(unsigned(l)-1))))continue;
            if(livevil::scratchControl(c))mirror({c,c==C::ScratchWheel||c==C::ScratchRate?.5f:0.f});
            else if((l==livevil::Link::Looper&&!livevil::knob(c)&&c!=C::RecMute&&c!=C::Monitor&&c!=C::AutoPan&&c!=C::AutoMode&&c!=C::PitchLock)||
                    (c>=C::Echo&&c<=C::UnlatchAll)||c==C::PitchEnable)mirror({c,0});
        }
    }
    void dispatch(livevil::Event e,bool broadcast){
        bool snapshot=e.id==C::Set1||e.id==C::Set2;
        unsigned index=e.id==C::Set2?1:0;
        if(e.id==C::SyncToMpc&&e.value>=.5f&&blockTransport_.tempoValid){
            performance_.apply({C::TempoFollow,1});set(TempoFollowParam,1);last_[TempoFollowParam]=1;
            performance_.hostBeat(blockTransport_.bpm,blockTransport_.ppqPos,blockTransport_.ppqValid,
                4.0*blockTransport_.timeSigNumerator/std::max(1,blockTransport_.timeSigDenominator));
        }
        performance_.apply(e);
        if(broadcast&&linkHandle_){
            bus_.send(linkHandle_,e);
            if(snapshot&&e.value<.5f&&performance_.presets().valid[index]&&!performance_.saved(index)){
                auto& values=performance_.snapshotValues();
                for(unsigned i=0;i<values.size();++i)bus_.send(linkHandle_,{C(unsigned(C::EchoTime)+i),values[i]});
            }
        }
    }
    void pollLinks(){
        if(!linkHandle_)return;
        for(unsigned i=0;i<3;++i){
            auto p=P(unsigned(ScratchLink)+i);bool current=getBool(p);
            if((!armed_&&(firstLink_||(reload_.load()&&bus_.activeCount()==1)))||(armed_&&current!=(last_[p]>=.5f)))
                bus_.setLink(linkHandle_,livevil::Link(i+1),current);
        }
        firstLink_=false;
        auto flags=bus_.links();
        if(lastLinkMask_&~flags)releaseLinked(lastLinkMask_&~flags);
        for(unsigned i=0;i<3;++i){
            auto p=P(unsigned(ScratchLink)+i);bool current=(flags&(1u<<i))!=0;
            parameterFor_[unsigned(C::ScratchLink)+i]=p;
            if(getBool(p)!=current)set(p,current);
            last_[p]=current;performance_.apply({C(unsigned(C::ScratchLink)+i),float(current)});
        }
        performance_.linkedRandom((flags&4)!=0);lastLinkMask_=flags;
    }
    void receiveLinks(){
        bus_.drain(linkHandle_,linkReader_,[&](const livevil::LinkBus::Message& m){
            if(m.releaseMask){releaseLinked(m.releaseMask);return;}
            if(m.event.id>=C::Count)return;
            auto l=livevil::linkFor(m.event.id);
            if(!bus_.linked(l))return;
            dispatch(m.event,false);mirror(m.event);
            if(livevil::knob(m.event.id)&&!livevil::scratchControl(m.event.id))midi_.value(m.event.id,m.event.value);
        });
    }
    livevil::MidiLearn midi_;
    std::array<int,nc> parameterFor_{};
    std::array<std::atomic<std::uint32_t>,nc> published_{}, saved_{};
    std::atomic<bool> reload_{false},savedValid_{false};
    int selectedRow_=0,selectedPage_=0;
    livevil::MidiBinding edited_{};
    bool learning_=false;
    static constexpr unsigned tableRows=7,tableFields=9;
    enum RowField {rowName,rowChannel,rowType,rowNumber,rowMin,rowMax,rowReverse,rowCut,rowPick};
    int tablePage_=-1,tableScroll_=-1;
    bool restoreTableScroll_=false;
    std::array<int,tableRows> tableIndex_{};
    std::array<std::uint32_t,tableRows> tableCache_{};
    int displayTick_=0;
    static int tableParam(unsigned row,RowField f){return int(TableBase)+int(row*tableFields+unsigned(f));}
    unsigned pageStart(int page)const{
        for(unsigned i=0;i<livevil::pageFunctionCount;++i)if(int(livevil::pageFunctions[i].page)==page+1)return i;
        return 0;
    }
    unsigned pageLength(int page)const{
        unsigned i=pageStart(page),start=i;
        while(i<livevil::pageFunctionCount&&int(livevil::pageFunctions[i].page)==page+1)++i;
        return i-start;
    }
    void showTableRow(unsigned r,int index){
        tableIndex_[r]=index;
        auto b=index<0?livevil::MidiBinding{}:livevil::unpackBinding(published_[unsigned(livevil::pageFunctions[index].control)].load());
        tableCache_[r]=livevil::packBinding(b);
        set(tableParam(r,rowName),index+1);
        set(tableParam(r,rowChannel),b.valid?b.channel+1:0);set(tableParam(r,rowType),unsigned(b.kind));
        set(tableParam(r,rowNumber),b.number);set(tableParam(r,rowMin),b.minimum);set(tableParam(r,rowMax),b.maximum);
        set(tableParam(r,rowReverse),b.reversed);set(tableParam(r,rowCut),0);set(tableParam(r,rowPick),0);
    }
    void tableEditor(){
        unsigned count=pageLength(selectedPage_);
        int scroll=std::clamp(getInt(MapScroll),0,std::max(0,int(count)-int(tableRows)));
        if(selectedPage_!=tablePage_&&!restoreTableScroll_){scroll=0;}
        restoreTableScroll_=false;
        if(scroll!=getInt(MapScroll))set(MapScroll,scroll);
        if(tablePage_!=selectedPage_||scroll!=tableScroll_){
            tablePage_=selectedPage_;tableScroll_=scroll;
            unsigned start=pageStart(tablePage_);
            for(unsigned r=0;r<tableRows;++r)showTableRow(r,unsigned(scroll)+r<count?int(start+unsigned(scroll)+r):-1);
        }else for(unsigned r=0;r<tableRows;++r){
            int index=tableIndex_[r];
            // Row names are derived labels, never editable host values.
            if(getInt(tableParam(r,rowName))!=index+1)set(tableParam(r,rowName),index+1);
            if(index<0){
                // A host may write automation into an unused row: discard it.
                if(getInt(tableParam(r,rowChannel))||getInt(tableParam(r,rowType))||
                    getInt(tableParam(r,rowNumber))||getInt(tableParam(r,rowMin))||
                    getInt(tableParam(r,rowMax))!=127||getBool(tableParam(r,rowReverse))||
                    getBool(tableParam(r,rowCut))||getBool(tableParam(r,rowPick)))showTableRow(r,-1);
                continue;
            }
            C c=livevil::pageFunctions[index].control;
            if(published_[unsigned(c)].load()!=tableCache_[r]){
                showTableRow(r,index);continue;
            }
            if(getBool(tableParam(r,rowPick))){
                selectedRow_=index;set(MapFunction,index);showMapping();set(tableParam(r,rowPick),0);
            }
            if(getBool(tableParam(r,rowCut))){
                publish(c,{});showTableRow(r,index);
                if(selectedRow_==index)showMapping();
                continue;
            }
            auto previous=livevil::unpackBinding(tableCache_[r]);
            int ch=getInt(tableParam(r,rowChannel));
            livevil::MidiBinding b{ch!=0,livevil::MidiKind(getInt(tableParam(r,rowType))),unsigned(ch>0?ch-1:previous.channel),unsigned(getInt(tableParam(r,rowNumber))),unsigned(getInt(tableParam(r,rowMin))),unsigned(getInt(tableParam(r,rowMax))),getBool(tableParam(r,rowReverse))};
            if(b.minimum>b.maximum){
                if(b.minimum!=previous.minimum){b.maximum=b.minimum;set(tableParam(r,rowMax),b.maximum);}
                else {b.minimum=b.maximum;set(tableParam(r,rowMin),b.minimum);}
            }
            if(livevil::packBinding(b)!=tableCache_[r]){
                publish(c,b);tableCache_[r]=livevil::packBinding(b);
                if(selectedRow_==index)showMapping();
            }
        }
        set(MapLearnTarget,selectedRow_+1);
    }
    void updateVisuals(const mpc::ProcessContext& ctx,const livevil::Status& status){
        auto setChanged=[&](int p,float v){if(std::abs(get(p)-v)>1e-5f)set(p,v);};
        auto peakDb=[](float v){return 20*std::log10(std::max(.001f,v));};
        auto vu=[&](float v){return std::clamp((peakDb(v)+42.f)/33.f,0.f,1.f);};
        auto led=[&](float v){return std::clamp((peakDb(v)+48.f)/48.f,0.f,1.f);};
        setChanged(VuBacklight,beatLamp_.glow());setChanged(TapePosition,float(1.-status.reelAngle));
        setChanged(VuL,vu(status.outputPeak.l));setChanged(VuR,vu(status.outputPeak.r));
        setChanged(InputLedL,led(status.inputPeak.l));setChanged(InputLedR,led(status.inputPeak.r));
        setChanged(RecordLedL,led(status.recordPeak.l));setChanged(RecordLedR,led(status.recordPeak.r));
        setChanged(OutputLedL,led(status.outputPeak.l));setChanged(OutputLedR,led(status.outputPeak.r));
        auto graph=[](float f,float res,bool enabled,bool high){
            if(!enabled||(high&&f<=0)||(!high&&f>=1))return 64.f;
            return float(std::lround(f*15)*4+std::lround(res*3));
        };
        auto& fx=performance_.parameters();
        setChanged(HpfGraph,graph(fx.hpf,fx.hpfRes,performance_.filterOn(true),true));
        setChanged(LpfGraph,graph(fx.lpf,fx.lpfRes,performance_.filterOn(false),false));
        setChanged(LoopPosition,status.frames?float(status.position/status.frames):0.f);
        setChanged(HostTempoState,ctx.transport.tempoValid&&performance_.followsTempo()?1.f:0.f);
        setChanged(LinkCount,float(bus_.activeCount()));
        displayTick_-=ctx.numFrames;
        if(displayTick_<=0){
            displayTick_=std::max(1,int(ctx.sampleRate/25));
            auto wave=performance_.engine().waveform<60>();
            for(unsigned i=0;i<wave.size();++i)setChanged(int(WaveBase)+i,std::sqrt(std::clamp(wave[i],0.f,1.f)));
        }
    }
    std::array<bool,4> editorActions_{};
    bool midiSeen_=false;int midiLight_=0;
    livevil::BeatLamp beatLamp_;
    C suppressedLearnRelease_=C::Count;
    unsigned learnedChannel_=0,learnedNumber_=0;
    void publish(C c,livevil::MidiBinding b){
        midi_.release(c,[&](livevil::Event e){routeMidi(e);});
        if(b.valid)midi_.learn(c,b);else midi_.clear(c);
        published_[unsigned(c)].store(livevil::packBinding(b),std::memory_order_relaxed);
    }
    void routeMidi(livevil::Event e){
        if(e.id>=C::ScratchLink&&e.id<=C::FxLink){
            bus_.setLink(linkHandle_,livevil::Link(unsigned(e.id)-unsigned(C::ScratchLink)+1),e.value>=.5f);
            performance_.apply(e);
        }else if(e.id!=C::Tempo||!performance_.followsTempo()||!blockTransport_.tempoValid)dispatch(e,true);
        // Continuous and stateful params mirror the actual MIDI value, using
        // the same normalized representation as the SDK polling bridge.
        int p=parameterFor_[unsigned(e.id)];
        if(p>=0&&!livevil::scratchControl(e.id)){
            setNormalised(p,e.value);last_[p]=e.value;blocked_[p]=false;
        }
    }
    void showMapping(){
        edited_=livevil::unpackBinding(published_[unsigned(livevil::pageFunctions[selectedRow_].control)].load());
        set(MapChannel,edited_.channel+1);set(MapType,unsigned(edited_.kind));set(MapNumber,edited_.number);
        set(MapMin,edited_.minimum);set(MapMax,edited_.maximum);set(MapReverse,edited_.reversed);set(MapEnabled,edited_.valid);
    }
    void editor(){
        if(reload_.exchange(false)){
            for(unsigned i=0;i<nc;++i)publish(C(i),livevil::unpackBinding(published_[i].load()));
            // The decoded bank is authoritative, not the stale editor fields.
            selectedRow_=std::clamp(getInt(MapFunction),0,int(livevil::pageFunctionCount)-1);
            selectedPage_=int(livevil::pageFunctions[selectedRow_].page)-1;
            set(MapPage,selectedPage_);
            learning_=false;set(MapLearn,0);showMapping();tablePage_=-1;
            restoreTableScroll_=true;suppressedLearnRelease_=C::Count;
        }
        int page=getInt(MapPage),row=getInt(MapFunction);
        if(page!=selectedPage_&&row==selectedRow_){
            for(unsigned i=0;i<livevil::pageFunctionCount;++i)if(int(livevil::pageFunctions[i].page)==page+1){row=int(i);break;}
            set(MapFunction,row);
        }
        if(row!=selectedRow_||page!=selectedPage_){
            selectedRow_=row;selectedPage_=int(livevil::pageFunctions[row].page)-1;
            set(MapPage,selectedPage_);showMapping();learning_=false;set(MapLearn,0);
        }
        C c=livevil::pageFunctions[selectedRow_].control;
        livevil::MidiBinding b{getBool(MapEnabled),livevil::MidiKind(getInt(MapType)),unsigned(getInt(MapChannel)-1),unsigned(getInt(MapNumber)),unsigned(getInt(MapMin)),unsigned(getInt(MapMax)),getBool(MapReverse)};
        if(b.minimum>b.maximum){
            if(b.minimum!=edited_.minimum){b.maximum=b.minimum;set(MapMax,b.maximum);}
            else {b.minimum=b.maximum;set(MapMin,b.minimum);}
        }
        if(livevil::packBinding(b)!=livevil::packBinding(edited_)){publish(c,b);edited_=b;}
        learning_=getBool(MapLearn);
        auto pressed=[&](P p,unsigned i){bool now=getBool(p);bool edge=armed_&&now&&!editorActions_[i];editorActions_[i]=now;if(edge){set(p,0);editorActions_[i]=false;}return edge;};
        if(pressed(MapCut,0)){publish(c,{});showMapping();set(MapLearn,0);learning_=false;}
        if(pressed(MapClear,1)){for(unsigned i=0;i<nc;++i)publish(C(i),{});showMapping();set(MapLearn,0);learning_=false;}
        if(pressed(MapSave,2)){for(unsigned i=0;i<nc;++i)saved_[i].store(published_[i].load());savedValid_.store(true);}
        if(pressed(MapLoad,3)&&savedValid_.load()){for(unsigned i=0;i<nc;++i)publish(C(i),livevil::unpackBinding(saved_[i].load()));showMapping();}
    }
    void receive(const mpc::MidiEvent& e){
        if(e.size<3||(!e.isNoteOn()&&!e.isNoteOff()&&!e.isController()))return;
        midiSeen_=true;
        if(e.isAllNotesOff()&&e.data[2]==0){
            midi_.releaseChannel(e.channel(),[&](livevil::Event x){routeMidi(x);});
            if(e.channel()==learnedChannel_)suppressedLearnRelease_=C::Count;
            return;
        }
        auto kind=e.isController()?livevil::MidiKind::CC:livevil::MidiKind::Note;
        unsigned number=e.data[1],value=e.isNoteOff()?0:e.data[2];
        if(number>=128||value>=128)return;
        if(learning_&&!e.isNoteOff()){
            auto b=edited_;b.valid=true;b.channel=e.channel();b.number=number;
            b.kind=e.isController()&&b.kind==livevil::MidiKind::Relative?livevil::MidiKind::Relative:kind;
            C learned=livevil::pageFunctions[selectedRow_].control;
            publish(learned,b);
            if(kind==livevil::MidiKind::Note){suppressedLearnRelease_=learned;learnedChannel_=e.channel();learnedNumber_=number;}
            showMapping();learning_=false;set(MapLearn,0);return;
        }
        C skip=C::Count;
        if(kind==livevil::MidiKind::Note&&e.channel()==learnedChannel_&&number==learnedNumber_){
            if(e.isNoteOff())skip=suppressedLearnRelease_;
            suppressedLearnRelease_=C::Count;
        }
        midi_.receive(kind,e.channel(),number,value,[&](livevil::Event x){routeMidi(x);},skip);
    }

    static mpc::PluginInfo makeInfo(){
        mpc::PluginInfo i;
        i.name="LivEvil DuBox";i.vendor="KingDubby FXs";
        i.uniqueId=MPC_FOURCC('L','v','D','b');i.version=308;
        i.isInstrument=false;i.numInputs=2;i.numOutputs=2;i.wantsMidi=true;
        return i;
    }
    void moment(const char* id,const char* name,bool hostControl=true){
        // Host MIDI Learn/automation may only expose automatable VST params.
        // Performance buttons are legitimate targets; editor commands are not.
        auto p=mpc::boolParam(id,name,false);p.automatable=hostControl;addParam(p);
    }
public:
    LivEvilDuBox():mpc::Plugin(makeInfo()){
        linkHandle_=bus_.attach(&firstLink_);
        parameterFor_.fill(-1);
        for(unsigned i=0;i<nc;++i){published_[i].store(livevil::packBinding({}));saved_[i].store(livevil::packBinding({}));}
        // 0 is passive; MPC can briefly change it during load.
        addParam(mpc::floatParam("output","Output",0,1,1));
        addParam(mpc::floatParam("input","Input",0,1,1));
        addParam(mpc::floatParam("record","Record",0,1,1));
        addParam(mpc::boolParam("rec_mute","Rec Mute",false));
        moment("input_mute","Input Mute");moment("output_mute","Output Mute");
        addParam(mpc::boolParam("monitor","Monitor",true));
        addParam(mpc::boolParam("auto_pan","Auto Pan",false));
        moment("transport","Rec/Odub/Play");moment("stop","Stop/Clear");
        moment("double","2x Length");moment("first","Keep 1st");moment("second","Keep 2nd");
        moment("undo","Undo");moment("redo","Redo");
        addParam(mpc::choiceParam("speed","Speed",{"Half","Normal","Double"},1));
        moment("reverse","Reverse");
        moment("pad1","Quarter 1");moment("pad2","Quarter 2");moment("pad3","Quarter 3");moment("pad4","Quarter 4");
        addParam(mpc::boolParam("pre","FX Pre",false));
        moment("trem","Tremolo");
        addParam(mpc::choiceParam("tremrate","Trem Rate",{"1/128T","1/128","1/128D","1/64T","1/64","1/64D","1/32T","1/32","1/32D","1/16T","1/16","1/16D","1/8T","1/8","1/8D","1/4T","1/4"},16));
        addParam(mpc::floatParam("tremdepth","Wave Shape",0,1,1));
        addParam(mpc::floatParam("tremmix","Trem Mix",0,1,1));
        // Keep the old, unused VST slot for compatibility, not on any page.
        auto legacyShape=mpc::floatParam("tremshape","Reserved",0,1,0);
        legacyShape.automatable=false;addParam(legacyShape);
        moment("tube","Tube/Bit");
        addParam(mpc::floatParam("gain","Tube Gain",0,1,0));
        addParam(mpc::floatParam("bit","Bit",0,1,0));
        addParam(mpc::floatParam("tone","Tube Tone",0,1,.5));
        addParam(mpc::floatParam("pan","Tube Pan",-1,1,0));
        moment("echo","Echo");
        addParam(mpc::choiceParam("echo_rate","Echo Timing",{"1/32T","1/32","1/32D","1/16T","1/16","1/16D","1/8T","1/8","1/8D","1/4T","1/4","1/4D","1/2T","1/2","1/2D","1 Bar T","1 Bar"},10));
        addParam(mpc::floatParam("echo_tone","Echo Tone",0,1,1));
        addParam(mpc::floatParam("echo_mix","Echo Mix",0,1,.35));
        addParam(mpc::floatParam("echo_feedback","Echo Feedback",0,1,.35));
        addParam(mpc::floatParam("loop_vol","Loop Vol",0,1,1));moment("loop_mute","Loop Mute");
        addParam(mpc::floatParam("loop_pan","Loop Pan",-1,1,0));addParam(mpc::floatParam("trem_pan","Trem Pan",-1,1,0));
        moment("verb","Verb");addParam(mpc::floatParam("verb_tone","Verb Tone",0,1,.5));
        addParam(mpc::floatParam("verb_decay","Verb Decay",0,1,.5));addParam(mpc::floatParam("verb_mix","Verb Mix",0,1,.35));addParam(mpc::floatParam("verb_pan","Verb Pan",-1,1,0));
        moment("phaser","Phaser");addParam(mpc::choiceParam("phase_rate","Phase Timing",{"1/32T","1/32","1/32D","1/16T","1/16","1/16D","1/8T","1/8","1/8D","1/4T","1/4","1/4D","1/2T","1/2","1/2D","1 Bar T","1 Bar"},13));
        addParam(mpc::floatParam("phase_res","Phase Res",0,1,.5));addParam(mpc::floatParam("phase_mix","Phase Mix",0,1,.5));addParam(mpc::floatParam("phase_pan","Phase Pan",-1,1,0));
        moment("rev_echo","Reverse Echo");
        addParam(mpc::choiceParam("rev_echo_rate","Reverse Timing",{"1/4","1/2","1 Bar","1.5 Bars","2 Bars"},2));
        addParam(mpc::floatParam("rev_echo_tone","Reverse Tone",0,1,1));addParam(mpc::floatParam("rev_echo_mix","Reverse Mix",0,1,.35));addParam(mpc::floatParam("rev_echo_feedback","Reverse Feedback",0,1,.35));
        moment("chorus","Chorus/Flange");addParam(mpc::floatParam("chorus_time","Chorus Time",0,1,.25));addParam(mpc::floatParam("chorus_res","Chorus Res",0,1,.3));addParam(mpc::floatParam("chorus_mix","Chorus Mix",0,1,.5));addParam(mpc::floatParam("chorus_pan","Chorus Pan",-1,1,0));
        addParam(mpc::floatParam("hpf","HPF",0,1,0));addParam(mpc::floatParam("hpf_res","HPF Res",0,1,0));addParam(mpc::floatParam("lpf","LPF",0,1,1));addParam(mpc::floatParam("lpf_res","LPF Res",0,1,0));moment("clear","Clear Loop");
        moment("rnd","RND");moment("set1","SET 1");moment("set2","SET 2");moment("unlatch","UNLATCH ALL");
        moment("rec_separate","REC");moment("play_separate","PLAY");moment("overdub_separate","OVERDUB");
        moment("half_time","Half Time");moment("normal_time","Normal");moment("double_time","Double Time");
        addParam(mpc::floatParam("vinyl_fwd","Vinyl Scratch Fwd",0,1,0));
        addParam(mpc::floatParam("vinyl_back","Vinyl Scratch Back",0,1,0));
        addParam(mpc::floatParam("scratch_wheel","Scratch Wheel",-1,1,0));
        addParam(mpc::boolParam("auto_mode","AUTO / FREE",false));moment("sync_mpc","Sync to MPC");
        addParam(mpc::boolParam("pitch_lock","Pitch Lock",true));
        addParam(mpc::boolParam("scratch_link","Scratch Link",false));addParam(mpc::boolParam("looper_link","Looper Link",false));addParam(mpc::boolParam("fx_link","FX Link",false));
        addParam(mpc::floatParam("pitch_drop","Pitch Drop",-12,0,0,"st",1));
        moment("pitch2","-2 st");moment("pitch5","-5 st");moment("pitch7","-7 st");
        addParam(mpc::floatParam("tempo","Tempo",20,400,120,"BPM",1));
        auto bp=mpc::floatParam("bpm_display","BPM Display",20,400,120,"",1);bp.automatable=false;addParam(bp);
        auto config=[&](mpc::Param p){p.automatable=false;addParam(p);};
        config(mpc::choiceParam("map_page","Map Page",{"1 Looper","2 Bobbitt","3 Time FX","4 Mod FX","5 Tone","6 Master"}));
        std::vector<std::string> names;for(auto& r:livevil::pageFunctions)names.push_back(std::to_string(r.page)+" "+r.name);
        config(mpc::choiceParam("map_function","Function",std::move(names)));
        config(mpc::intParam("map_channel","MIDI Channel",1,16,1));
        config(mpc::choiceParam("map_type","MIDI Type",{"CC","Note","Relative CC"}));
        config(mpc::intParam("map_number","Note / CC",0,127,0));
        config(mpc::intParam("map_min","MIN",0,127,0));config(mpc::intParam("map_max","MAX",0,127,127));
        config(mpc::boolParam("map_reverse","Reverse MIDI",false));config(mpc::boolParam("map_enabled","Mapped",false));
        config(mpc::boolParam("map_learn","MIDI Learn",false));moment("map_cut","CUT",false);moment("map_clear","Clear Map",false);moment("map_save","Save Map",false);moment("map_load","Load Map",false);
        config(mpc::boolParam("midi_in","MIDI In",false));
        addParam(mpc::boolParam("hpf_enable","HPF On",true));addParam(mpc::boolParam("lpf_enable","LPF On",true));moment("pitch_enable","Pitch On");
        config(mpc::floatParam("loop_bars","Loop Bars",0,256,0,"bars",1));
        config(mpc::floatParam("loop_seconds","Loop Seconds",0,60,0,"s",2));
        config(mpc::choiceParam("loop_status","Loop Status",{"EMPTY","REC","PLAY","ODUB","STOP"}));
        config(mpc::floatParam("peak_l","Peak L",-60,0,-60,"dB",1));
        config(mpc::floatParam("peak_r","Peak R",-60,0,-60,"dB",1));
        config(mpc::intParam("map_scroll","Map Scroll",0,13,0));
        std::vector<std::string> rowNames{"—"};for(auto& r:livevil::pageFunctions)rowNames.push_back(r.name);
        config(mpc::choiceParam("map_target","Learn Target",rowNames,1));
        config(mpc::intParam("link_count","Linked Instances",0,6,0));
        config(mpc::choiceParam("tempo_source","Tempo Source",{"LOCAL","MPC HOST"},0));
        // Reuse only the unused stationary-vinyl display slot, retaining its ID and ordinal.
        for(auto p:std::array<std::pair<const char*,const char*>,10>{{{"reel_angle","VU Backlight"},{"tape_angle","Tape Angle"},{"vu_l","VU L"},{"vu_r","VU R"},{"led_in_l","Input LED L"},{"led_in_r","Input LED R"},{"led_rec_l","Record LED L"},{"led_rec_r","Record LED R"},{"led_out_l","Output LED L"},{"led_out_r","Output LED R"}}})
            config(mpc::floatParam(p.first,p.second,0,1,0));
        config(mpc::intParam("hpf_graph","HPF Graph",0,64,64));config(mpc::intParam("lpf_graph","LPF Graph",0,64,64));
        config(mpc::floatParam("loop_position","Loop Position",0,1,0));
        for(unsigned r=0;r<tableRows;++r){
            auto prefix="row_"+std::to_string(r+1)+"_";auto title="Row "+std::to_string(r+1)+" ";
            auto add=[&](mpc::Param p){config(std::move(p));};
            add(mpc::choiceParam((prefix+"name").c_str(),(title+"Name").c_str(),rowNames));
            add(mpc::intParam((prefix+"channel").c_str(),(title+"CH").c_str(),0,16,0));
            add(mpc::choiceParam((prefix+"type").c_str(),(title+"Type").c_str(),{"CC","NOTE","REL CC"}));
            add(mpc::intParam((prefix+"number").c_str(),(title+"Num").c_str(),0,127,0));
            add(mpc::intParam((prefix+"min").c_str(),(title+"Min").c_str(),0,127,0));
            add(mpc::intParam((prefix+"max").c_str(),(title+"Max").c_str(),0,127,127));
            add(mpc::boolParam((prefix+"reverse").c_str(),(title+"Rev").c_str(),false));
            moment((prefix+"cut").c_str(),(title+"Cut").c_str(),false);
            moment((prefix+"pick").c_str(),(title+"Pick").c_str(),false);
        }
        for(unsigned i=0;i<60;++i){
            std::string id="wave_"+std::to_string(i+1),name="Wave "+std::to_string(i+1);
            config(mpc::floatParam(id.c_str(),name.c_str(),0,1,0));
        }
        addParam(mpc::boolParam("follow_mpc_bpm","Follow MPC BPM",true));
        config(mpc::boolParam("bpm_lamp","BPM Lamp",true));
        tableIndex_.fill(-1);


    }
    ~LivEvilDuBox() override {bus_.detach(linkHandle_);}
    bool formatValue(int index,float plain,std::string& out) override {
        if(index>=TableBase&&index<TableEnd&&(index-TableBase)%tableFields==rowChannel&&plain==0){out="—";return true;}
        if(index==TremWaveShape){
            if(plain<=.0001f)out="SINE";
            else if(plain>=.9999f)out="SQUARE";
            else {char text[16];std::snprintf(text,sizeof(text),"%d%%",int(std::lround(plain*100)));out=text;}
            return true;
        }
        if(index==ChorusTime){
            char text[24];std::snprintf(text,sizeof(text),"%.2f Hz",livevil::chorusRateHz(std::clamp(plain,0.f,1.f)));out=text;return true;
        }
        if(index==BpmDisplay){char text[32];std::snprintf(text,sizeof(text),"%.1f BPM",double(plain));out=text;return true;}
        return false;
    }
    void saveExtraState(std::vector<uint8_t>& out) override {
        out={'L','V','M',3,uint8_t(savedValid_.load())};
        auto put=[&](std::uint32_t v){for(unsigned j=0;j<4;++j)out.push_back(uint8_t(v>>(j*8)));};
        for(unsigned bank=0;bank<2;++bank)for(unsigned i=0;i<nc;++i)put((bank?saved_[i]:published_[i]).load());
        std::uint32_t generation=0;
        auto w=stagedSnapshots_.read(generation);
        if(generation==appliedSnapshotGeneration_.load())w=liveSnapshots_.read(generation);
        for(auto v:w)put(v);
    }
    void loadExtraState(const uint8_t* data,size_t size) override {
        if(!data||size<5||data[0]!='L'||data[1]!='V'||data[2]!='M')return;
        constexpr size_t snapshotBytes=4*livevil::SnapshotState::wordCount;
        const bool old=data[3]==1&&(size==5+8*nc||size==5+8*(nc-1));
        const bool current=(data[3]==2||data[3]==3)&&size==5+8*nc+snapshotBytes;
        if(!old&&!current)return;
        unsigned oldCount=old?unsigned((size-5)/8):nc;
        size_t pos=5;
        auto getWord=[&](){std::uint32_t v=0;for(unsigned j=0;j<4;++j)v|=std::uint32_t(data[pos++])<<(j*8);return v;};
        // Validate the whole extra chunk before modifying either bank.
        std::array<std::array<std::uint32_t,nc>,2> maps{};
        for(unsigned bank=0;bank<2;++bank)for(unsigned i=0;i<nc;++i){
            auto v=i<oldCount?getWord():livevil::packBinding({});
            maps[bank][i]=livevil::packBinding(livevil::unpackBinding(v));
        }
        livevil::SnapshotState::Words w{};
        if(current)for(auto& v:w)v=getWord();
        livevil::Performance::Presets p{};
        if(!livevil::SnapshotState::unpack(w,p))return;
        // V1/V2 used this stable slot for depth; wave shape was hardwired
        // square. Preserve that waveform on migration, not a depth-as-shape.
        if(data[3]<3){
            set(TremWaveShape,1.f);
            constexpr auto slot=unsigned(C::TremWaveShape)-unsigned(C::EchoTime);
            for(unsigned i=0;i<2;++i)if(p.valid[i])p.values[i][slot]=1;
        }
        for(unsigned bank=0;bank<2;++bank)for(unsigned i=0;i<nc;++i)(bank?saved_[i]:published_[i]).store(maps[bank][i]);
        savedValid_.store(data[4]!=0);
        stagedSnapshots_.write(livevil::SnapshotState::pack(p));reload_.store(true);
    }
    void prepare(double sr,int) override {
        performance_.prepare(sr,30);armed_=false;beatLamp_.reset();midi_.resetGates();suppressedLearnRelease_=C::Count;
    }
    void reset() override {
        performance_.resetTransient();restoreSnapshots();midi_.resetGates();beatLamp_.reset();suppressedLearnRelease_=C::Count;
        armed_=false;tablePage_=-1;tableScroll_=-1;restoreTableScroll_=true;
        // Never replay a physical press, editor command, or scratch movement
        // from a project chunk. Persistent knobs and switches are untouched.
        for(P p:{InMute,OutMute,Transport,Stop,Double,First,Second,Undo,Redo,
            Reverse,Pad1,Pad2,Pad3,Pad4,Trem,Tube,EchoOn,LoopMute,VerbOn,
            PhaseOn,RevEchoOn,ChorusOn,Clear,Rnd,Set1,Set2,Unlatch,Rec,Play,
            Overdub,Half,Normal,Twice,Sync,Pitch2,Pitch5,Pitch7,PitchEnable,
            MapLearn,MapCut,MapClear,MapSave,MapLoad,VinylFwd,VinylBack,Wheel})set(p,0);
        for(unsigned r=0;r<tableRows;++r){set(tableParam(r,rowCut),0);set(tableParam(r,rowPick),0);}
        editorActions_.fill(false);learning_=false;midiLight_=0;displayTick_=0;
    }
    void process(mpc::ProcessContext& ctx) override {
        if(ctx.numFrames<=0||ctx.numOutputs<2||!ctx.outputs||!ctx.outputs[0]||!ctx.outputs[1])return;
        blockTransport_=ctx.transport;
        pollLinks();
        auto send=[&](P p,C c,float v,bool transient=false){
            parameterFor_[unsigned(c)]=p;
            if(!armed_)blocked_[p]=transient&&v>=.5f;
            if(blocked_[p]&&v<.5f)blocked_[p]=false;
            if(blocked_[p])return;
            if(!armed_||last_[p]!=v){dispatch({c,v},armed_);last_[p]=v;
                if(livevil::knob(c)&&!livevil::scratchControl(c))midi_.value(c,v);}
        };
        auto value=[&](P p,C c){send(p,c,get(p));};
        auto pan=[&](P p,C c){send(p,c,(get(p)+1)*.5f);};
        auto flag=[&](P p,C c){send(p,c,getBool(p)?1.f:0.f);};
        auto action=[&](P p,C c){send(p,c,getBool(p)?1.f:0.f,true);};
        // The generated MPC switches toggle. Treat each change of the
        // transport and stop switch as a tap, ignoring initial host state.
        auto tap=[&](P p,C c){
            float v=getBool(p)?1.f:0.f;
            if(armed_ && last_[p]!=v){
                dispatch({c,1},true);dispatch({c,0},true);
            }
            last_[p]=v;
        };
        auto choice=[&](P p,C c,int max){send(p,c,float(getInt(p))/max);};
        flag(TempoFollowParam,C::TempoFollow);
        if(ctx.transport.tempoValid&&performance_.followsTempo())performance_.hostBeat(ctx.transport.bpm,ctx.transport.ppqPos,ctx.transport.ppqValid,4.0*ctx.transport.timeSigNumerator/std::max(1,ctx.transport.timeSigDenominator));
        else if(!performance_.followsTempo())performance_.hostBeat(get(Tempo),0,false);
        value(Input,C::InputVol);value(Output,C::OutputVol);value(LoopVol,C::LoopVol);
        action(InMute,C::InputMute);action(OutMute,C::OutputMute);action(LoopMute,C::LoopMute);
        value(Record,C::RecVol);flag(RecMute,C::RecMute);flag(Monitor,C::Monitor);flag(AutoPan,C::AutoPan);pan(LoopPan,C::LoopPan);
        tap(Transport,C::Transport);action(Stop,C::Stop);action(Clear,C::Clear);action(Double,C::DoubleLength);
        action(First,C::KeepFirst);action(Second,C::KeepSecond);action(Undo,C::Undo);action(Redo,C::Redo);
        action(Reverse,C::Reverse);action(Pad1,C::Pad25);action(Pad2,C::Pad50);action(Pad3,C::Pad75);action(Pad4,C::Pad100);
        int speed=getInt(Speed);
        if(!armed_||last_[Speed]!=float(speed)){
            C cmd=speed==0?C::HalfTime:speed==2?C::DoubleTime:C::NormalTime;
            dispatch({cmd,1},armed_);dispatch({cmd,0},armed_);last_[Speed]=float(speed);
        }
        flag(Pre,C::Pre);action(EchoOn,C::Echo);choice(EchoRate,C::EchoTime,16);
        value(EchoTone,C::EchoTone);value(EchoMix,C::EchoMix);value(EchoFeedback,C::EchoFeedback);
        action(VerbOn,C::Verb);value(VerbTone,C::VerbTone);value(VerbDecay,C::VerbDecay);value(VerbMix,C::VerbMix);pan(VerbPan,C::VerbPan);
        action(Trem,C::Trem);choice(TremRate,C::TremTime,16);value(TremWaveShape,C::TremWaveShape);value(TremMix,C::TremMix);pan(TremPan,C::TremPan);
        action(PhaseOn,C::Phaser);choice(PhaseRate,C::PhaseTime,16);value(PhaseRes,C::PhaseRes);value(PhaseMix,C::PhaseMix);pan(PhasePan,C::PhasePan);
        action(RevEchoOn,C::ReverseEcho);choice(RevEchoRate,C::ReverseTime,4);value(RevEchoTone,C::ReverseTone);value(RevEchoMix,C::ReverseMix);value(RevEchoFeedback,C::ReverseFeedback);
        action(Tube,C::Tube);value(Gain,C::TubeGain);value(Bit,C::TubeBit);value(Tone,C::TubeTone);pan(Pan,C::TubePan);
        action(ChorusOn,C::Chorus);value(ChorusTime,C::ChorusTime);value(ChorusRes,C::ChorusRes);value(ChorusMix,C::ChorusMix);pan(ChorusPan,C::ChorusPan);
        value(HPF,C::HPF);value(HPFRes,C::HPFRes);value(LPF,C::LPF);value(LPFRes,C::LPFRes);
        action(Rnd,C::Random);action(Set1,C::Set1);action(Set2,C::Set2);action(Unlatch,C::UnlatchAll);
        action(Rec,C::Record);action(Play,C::Play);action(Overdub,C::Overdub);
        action(Half,C::HalfTime);action(Normal,C::NormalTime);action(Twice,C::DoubleTime);
        value(VinylFwd,C::VinylForward);value(VinylBack,C::VinylBackward);pan(Wheel,C::ScratchWheel);
        flag(AutoMode,C::AutoMode);action(Sync,C::SyncToMpc);flag(PitchLock,C::PitchLock);
        if(!linkHandle_){flag(ScratchLink,C::ScratchLink);flag(LooperLink,C::LooperLink);flag(FxLink,C::FxLink);}
        send(Pitch,C::Pitch,(get(Pitch)+12)/12);action(Pitch2,C::Pitch2);action(Pitch5,C::Pitch5);action(Pitch7,C::Pitch7);
        send(Tempo,C::Tempo,(get(Tempo)-20)/380);
        flag(HPFEnable,C::HPFEnable);flag(LPFEnable,C::LPFEnable);action(PitchEnable,C::PitchEnable);
        editor();
        tableEditor();
        receiveLinks();
        armed_=true;
        // Read host tempo and beat; no documented SDK host-tempo write API.
        if(ctx.transport.tempoValid&&performance_.followsTempo())performance_.hostBeat(ctx.transport.bpm,ctx.transport.ppqPos,ctx.transport.ppqValid,
            4.0*ctx.transport.timeSigNumerator/std::max(1,ctx.transport.timeSigDenominator));
        midiSeen_=false;
        auto run=[&](int offset,int n){
            if(n<=0)return;
            const float* l=ctx.numInputs>0&&ctx.inputs?ctx.inputs[0]:nullptr;
            const float* r=ctx.numInputs>1&&ctx.inputs?ctx.inputs[1]:nullptr;
            performance_.process(l?l+offset:nullptr,r?r+offset:nullptr,ctx.outputs[0]+offset,ctx.outputs[1]+offset,size_t(n));
        };
        int cursor=0;
        for(int i=0;ctx.midi&&i<ctx.numMidiEvents;++i){
            int offset=std::clamp(ctx.midi[i].sampleOffset,cursor,ctx.numFrames);
            run(cursor,offset-cursor);cursor=offset;receive(ctx.midi[i]);
        }
        run(cursor,ctx.numFrames-cursor);
        publishSnapshots();
        set(BpmDisplay,float(performance_.bpm()));
        beatLamp_.advance(performance_.bpm(),ctx.sampleRate,ctx.numFrames,
            performance_.followsTempo()&&ctx.transport.playing&&ctx.transport.ppqValid,ctx.transport.ppqPos);
        if(getBool(BpmLamp)!=beatLamp_.lit())set(BpmLamp,beatLamp_.lit());
        auto status=performance_.engine().status();
        set(LoopBars,float(status.bars));set(LoopSeconds,float(status.frames/ctx.sampleRate));set(LoopStatus,unsigned(status.mode));
        auto db=[](float v){return 20*std::log10(std::max(.001f,v));};
        set(PeakL,db(status.outputPeak.l));set(PeakR,db(status.outputPeak.r));
        updateVisuals(ctx,status);
        if(!performance_.wheelActive()&&std::abs(get(Wheel))>1e-5f){set(Wheel,0);last_[Wheel]=.5f;}
        if(ctx.transport.tempoValid&&performance_.followsTempo()){set(Tempo,float(performance_.bpm()));last_[Tempo]=(get(Tempo)-20)/380;}
        if(midiSeen_)midiLight_=int(ctx.sampleRate*.2);else midiLight_=std::max(0,midiLight_-ctx.numFrames);
        set(MidiIn,midiLight_>0?1:0);
        // The PRE switch is also in the snapshot, although not a MIDI knob.
        // Mirror recalls into the host parameter so the next project save
        // keeps the actual routing rather than the pre-recall switch value.
        float pre=performance_.controlValue(C::Pre);
        if(last_[Pre]!=pre){setNormalised(Pre,pre);last_[Pre]=pre;}
        // Snapshot recalls and pitch buttons update the portable engine; keep
        // absolute CC pickup aligned with each actual control target.
        for(unsigned i=0;i<nc;++i)if(livevil::knob(C(i))&&!livevil::scratchControl(C(i))){
            float v=performance_.controlValue(C(i));midi_.value(C(i),v);
            int p=parameterFor_[i];
            if(p>=0&&p!=Tempo&&last_[p]!=v){setNormalised(p,v);last_[p]=v;}
        }
    }
};
MPC_PLUGIN_ENTRY(LivEvilDuBox)
