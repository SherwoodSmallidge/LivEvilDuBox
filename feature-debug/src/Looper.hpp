#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>
#include "Timing.hpp"

namespace livevil {
struct Stereo { float l=0, r=0; };
inline Stereo operator+(Stereo a,Stereo b) { return {a.l+b.l,a.r+b.r}; }
inline Stereo operator*(Stereo a,float b) {return {a.l*b,a.r*b};}
// Drop inaudible residuals below -600 dBFS before they become subnormal.
inline float flushTiny(float x){return std::abs(x)<1.e-30f?0.f:x;}
inline Stereo flushTiny(Stereo x){return {flushTiny(x.l),flushTiny(x.r)};}
inline Stereo clean(Stereo a) {
    auto c=[](float x){return std::isfinite(x)?std::clamp(x,-1.f,1.f):0.f;};
    return flushTiny(Stereo{c(a.l),c(a.r)});
}
// Echo uses one stereo delay line. Inactive processing is constant-time.
class Echo {
    std::vector<Stereo> ring_;
    std::size_t write_=0, filled_=0, delay_=1, oldDelay_=1;
    unsigned fade_=0, fadeLength_=1;
    double sr_=44100, lastBpm_=0, lastBar_=0;
    int lastDivision_=-1;
    float wet_=0, tone_=0, toneCoef_=1;
    std::size_t tail_=0;
    Stereo filter_{};
    Stereo tap(std::size_t d) const {
        return filled_>=d?ring_[write_>=d?write_-d:write_+ring_.size()-d]:Stereo{};
    }
    static float shape(float x,float f){
        if(f<=.5f)return x;
        const float k=1-.8f*(2*f-1), a=std::abs(x);
        if(a<=k)return x;
        const float v=a-k;
        return std::copysign(k+v/(1+2*v),x);
    }
public:
    static double beats(int i,double bar=4){return musicalBeats(i,bar);}
    void prepare(double sr){
        sr_=sr; ring_.assign(std::size_t(std::ceil(sr*12))+1,{});
        fadeLength_=std::max(1u,unsigned(sr*.02));lastDivision_=-1;tone_=-1;clear();
    }
    void clear(){write_=filled_=tail_=0;wet_=0;fade_=0;filter_={};}
    Stereo process(Stereo x,bool on,int division,float tone,float mix,float feedback,double bpm,double bar){
        if(ring_.empty()||(!on&&tail_==0&&wet_<=0))return x;
        if(!on){
            wet_=std::max(0.f,wet_-float(1/(sr_*.005)));
            if(tail_>0)--tail_;
            if(tail_==0&&wet_==0){clear();return x;}
        }else wet_=std::min(1.f,wet_+float(1/(sr_*.005)));
        if(division!=lastDivision_||bpm!=lastBpm_||bar!=lastBar_){
            auto d=std::size_t(std::clamp(std::round(sr_*60/bpm*beats(division,bar)),1.,double(ring_.size()-1)));
            if(d!=delay_){oldDelay_=delay_;delay_=d;fade_=filled_?fadeLength_:0;}
            lastDivision_=division;lastBpm_=bpm;lastBar_=bar;
        }
        auto y=tap(delay_);
        if(fade_){const float t=1-float(fade_)/float(fadeLength_);y=y*t+tap(oldDelay_)*(1-t);--fade_;}
        if(on)tail_=delay_*8; // finite tails even when feedback was latched at unity
        const float f=std::clamp(feedback,0.f,on?1.f:.80f);
        // First repeat 50% left, feedback swaps channels each repeat.
        ring_[write_]=clean((on?Stereo{x.l,x.r*.5f}:Stereo{})+
                            Stereo{shape(y.r,f),shape(y.l,f)}*f);
        if(++write_==ring_.size())write_=0;
        filled_=std::min(filled_+1,ring_.size());
        if(tone!=tone_){tone_=tone;toneCoef_=tone>=1?1:float(1-std::exp(-6.28318530718*(120+16000*tone*tone)/sr_));}
        filter_.l+=toneCoef_*(y.l-filter_.l);filter_.r+=toneCoef_*(y.r-filter_.r);filter_=flushTiny(filter_);
        const float m=std::clamp(mix,0.f,1.f);
        return x*(1-wet_*m)+filter_*(on?wet_*m:m*std::min(1.f,float(tail_)/float(std::max<std::size_t>(1,delay_))));
    }
};
inline Stereo panStereo(Stereo x,float p){
    p=std::clamp(p,-1.f,1.f);return {x.l*std::min(1.f,1-p),x.r*std::min(1.f,1+p)};
}
inline Stereo lerp(Stereo a,Stereo b,float f){return a*(1-f)+b*f;}
inline float u01(float x){return std::isfinite(x)?std::clamp(x,0.f,1.f):0.f;}

// Reverse echo: exchange two fixed chunks and play the completed chunk
// backwards. No recording-buffer copies while processing; range changes
// restart the echo (not yet crossfaded).
class ReverseEcho {
    std::array<std::vector<Stereo>,2> bank_;
    std::size_t length_=1,index_=0,tail_=0;
    int write_=0; bool valid_=false;
    double sr_=44100; Stereo tone_{};
public:
    void prepare(double sr){
        sr_=sr;
        for(auto& b:bank_)b.assign(std::size_t(std::ceil(sr*24))+1,{});
        clear();
    }
    void clear(){index_=tail_=0;write_=0;valid_=false;tone_={};}
    Stereo process(Stereo x,bool on,int division,float tone,float mix,float feedback,double bpm,double bar){
        if(bank_[0].empty()||(!on&&!tail_))return x;
        auto length=std::size_t(std::clamp(std::round(sr_*60/bpm*reverseBeats(division,bar)),1.,double(bank_[0].size())));
        if(length!=length_){length_=length;clear();}
        if(on)tail_=length_*8;else if(tail_>0)--tail_;
        auto y=valid_?bank_[1-write_][length_-1-index_]:Stereo{};
        float f=std::clamp(feedback,0.f,on?1.f:.8f);
        auto saturate=[f](float v){if(f<=.5f)return v;const float knee=1-.8f*(f-.5f)*2;float a=std::abs(v);return a<=knee?v:std::copysign(knee+(a-knee)/(1+2*(a-knee)),v);};
        bank_[write_][index_]=clean((on?panStereo(x,-.5f):Stereo{})+Stereo{saturate(y.r),saturate(y.l)}*f);
        if(++index_==length_){index_=0;write_=1-write_;valid_=true;}
        float a=tone>=1?1.f:float(1-std::exp(-6.28318530718*(120+16000*tone*tone)/sr_));
        tone_.l+=a*(y.l-tone_.l);tone_.r+=a*(y.r-tone_.r);tone_=flushTiny(tone_);
        auto out=x*(on?1-mix:1)+tone_*(mix*std::min(1.f,float(tail_)/float(length_)));
        if(!on&&!tail_)clear();
        return out;
    }
};

// Compact feedback reverberator: stereo-offset combs, damped feedback.
// This is a native alpha algorithm, not an emulation of a specific device.
class Verb {
    struct Comb {std::vector<Stereo> ring;std::size_t i=0;Stereo damp{};};
    std::array<Comb,4> c_; std::size_t tail_=0; double sr_=44100;
public:
    void prepare(double sr){
        sr_=sr;const double ms[]={.0297,.0371,.0411,.0437};
        for(std::size_t j=0;j<c_.size();++j){c_[j].ring.assign(std::size_t(sr*ms[j])+1,{});c_[j].i=0;c_[j].damp={};}
        tail_=0;
    }
    Stereo process(Stereo x,bool on,float tone,float decay,float mix,float pan){
        if(c_[0].ring.empty()||(!on&&!tail_))return x;
        if(on)tail_=std::size_t(sr_*12);else --tail_;
        Stereo sum{};float damp=.04f+.85f*tone;
        float f=.25f+.72f*decay;
        for(auto& c:c_){
            auto y=c.ring[c.i];c.damp=flushTiny(lerp(c.damp,y,damp));
            c.ring[c.i]=clean((on?x:Stereo{})*.5f+Stereo{c.damp.r,c.damp.l}*f);
            if(++c.i==c.ring.size())c.i=0;
            sum=sum+y*.25f;
        }
        return x*(on?1-mix:1)+panStereo(sum,pan)*(mix*std::min(1.f,float(tail_)/float(sr_*.05)));
    }
};
class Phaser {
    std::array<Stereo,4> state_{};Stereo feedback_{};double phase_=0,driftPhase_=0,sr_=44100;
public:
    void prepare(double sr){sr_=sr;phase_=driftPhase_=0;state_={};feedback_={};}
    Stereo process(Stereo x,float mix,float resonance,float pan,int rate,double bpm,double bar){
        const float drift=float(std::sin(6.28318530718*phase_));
        // Four first-order allpass sections, modulated coefficient.
        const float a=.15f+.65f*(drift+1)*.5f;
        Stereo y=x+feedback_*(resonance*.8f);
        for(auto& z:state_){auto out=z+y*(-a);z=flushTiny(y+out*a);y=out;}
        feedback_=clean(y);
        phase_+=bpm/(60*sr_*musicalBeats(rate,bar));phase_-=std::floor(phase_);
        const float driftPan=float(std::sin(6.28318530718*driftPhase_))*.5f;
        driftPhase_+=1/(sr_*8);driftPhase_-=std::floor(driftPhase_);
        const float p=std::abs(pan)<.001f?driftPan:pan;
        return lerp(x,panStereo(y,p),mix);
    }
};
// Exact existing chorus/flange speed mapping, shared with its UI readout.
inline double chorusRateHz(float time){
    const double t=time>.5f?(time-.5)*2:time*2;
    return .05+2.95*t;
}
class Chorus {
    std::vector<Stereo> ring_;std::size_t write_=0,filled_=0;
    double sr_=44100,phase_=0;
public:
    void prepare(double sr){sr_=sr;ring_.assign(std::size_t(sr*.045)+2,{});write_=filled_=0;phase_=0;}
    Stereo process(Stereo x,float time,float res,float mix,float pan){
        if(ring_.empty())return x;
        const bool flange=time>.5f;
        const double hz=chorusRateHz(time);
        const double delay=sr_*(flange?.001+.003*(1+std::sin(6.28318530718*phase_))*.5:.010+.012*(1+std::sin(6.28318530718*phase_))*.5);
        const auto d=std::size_t(delay);const float frac=float(delay-d);
        auto tap=[&](std::size_t n){return filled_>=n?ring_[(write_+ring_.size()-n)%ring_.size()]:Stereo{};};
        auto y=lerp(tap(d),tap(d+1),frac);
        ring_[write_]=clean(x+y*(res*.8f));if(++write_==ring_.size())write_=0;
        filled_=std::min(filled_+1,ring_.size());
        phase_+=hz/sr_;phase_-=std::floor(phase_);
        return lerp(x,panStereo(y,pan),mix);
    }
};
// Stable topology-preserving state-variable filter. Frequency is normalized
// logarithmically; neutral ends bypass, resonance is bounded.
class Filter {
    Stereo s1_{},s2_{};double sr_=44100;float last_=-1,lastRes_=-1,g_=0,k_=1,h_=1;
public:
    void prepare(double sr){sr_=sr;s1_=s2_={};last_=lastRes_=-1;}
    Stereo process(Stereo x,float freq,float res,bool high){
        if((high&&freq<=0)||(!high&&freq>=1)){s1_=s2_={};return x;}
        if(freq!=last_||res!=lastRes_){
            double hz=20*std::pow(std::min(20000.,sr_*.45)/20,freq);
            g_=float(std::tan(3.141592653589793*hz/sr_));k_=2-1.8f*res;h_=1/(1+g_*(g_+k_));
            last_=freq;lastRes_=res;
        }
        auto one=[&](float x,float& s1,float& s2){float hp=(x-(k_+g_)*s1-s2)*h_;float bp=g_*hp+s1;float lp=g_*bp+s2;s1=flushTiny(g_*hp+bp);s2=flushTiny(g_*bp+lp);return high?hp:lp;};
        return {one(x.l,s1_.l,s2_.l),one(x.r,s1_.r,s2_.r)};
    }
};
struct FxControls {
    bool pre=false, tremolo=false, tubeBit=false, echo=false, reverseEcho=false, verb=false, phaser=false, chorus=false;
    int reverseDivision=2,phaseDivision=13;
    float reverseTone=1,reverseMix=.35f,reverseFeedback=.35f;
    float verbTone=.5f,verbDecay=.5f,verbMix=.35f,verbPan=0;
    float phaseRes=.5f,phaseMix=.5f,phasePan=0;
    float chorusTime=.25f,chorusRes=.3f,chorusMix=.5f,chorusPan=0;
    float hpf=0,hpfRes=0,lpf=1,lpfRes=0;
    float pitch=1; // 0..1 = minus twelve semitones through unshifted
    int echoDivision=10;
    float echoTone=1,echoMix=.35f,echoFeedback=.35f;
    float rateBeats=1,depth=1,mix=1,shape=1,gain=0,bit=0,tone=.5f,pan=0,tremPan=0;
};
class Rack {
    double phase_=0,sr_=44100;
    Stereo tone_{};
    Echo echo_; ReverseEcho reverse_; Verb verb_; Phaser phaser_; Chorus chorus_; Filter hp_,lp_;
    bool pre_=false;
    static float unit(float x){return std::isfinite(x)?std::clamp(x,0.f,1.f):0.f;}
public:
    void prepare(double sr){sr_=sr;phase_=0;tone_={};echo_.prepare(sr);reverse_.prepare(sr);verb_.prepare(sr);phaser_.prepare(sr);chorus_.prepare(sr);hp_.prepare(sr);lp_.prepare(sr);pre_=false;}
    Stereo process(Stereo x,const FxControls& c,double bpm,double bar=4){
        if(pre_!=c.pre){echo_.clear();reverse_.clear();pre_=c.pre;}
        x=echo_.process(x,c.echo,c.echoDivision,unit(c.echoTone),unit(c.echoMix),unit(c.echoFeedback),bpm,bar);
        x=verb_.process(x,c.verb,unit(c.verbTone),unit(c.verbDecay),unit(c.verbMix),std::clamp(c.verbPan,-1.f,1.f));
        if(c.tremolo){
            const auto s=float(std::cos(6.283185307179586*phase_));
            const float w=(1-unit(c.shape))*s+unit(c.shape)*(s>=0?1.f:-1.f);
            x=x*(1-unit(c.mix)*unit(c.depth)*(1-(w+1)*.5f));
            double beats=std::isfinite(c.rateBeats)?std::clamp(double(c.rateBeats),1./48,1.):1.;
            phase_+=bpm/(60*sr_*beats);if(phase_>=1)phase_-=1;
            const auto p=std::clamp(c.tremPan,-1.f,1.f);
            x.l*=std::min(1.f,1-p);x.r*=std::min(1.f,1+p);
        }
        if(c.phaser)x=phaser_.process(x,unit(c.phaseMix),unit(c.phaseRes),std::clamp(c.phasePan,-1.f,1.f),c.phaseDivision,bpm,bar);
        x=reverse_.process(x,c.reverseEcho,c.reverseDivision,unit(c.reverseTone),unit(c.reverseMix),unit(c.reverseFeedback),bpm,bar);
        if(c.tubeBit){
            const float drive=1+15*unit(c.gain);
            const float bits=std::round(16-14*unit(c.bit));
            const float steps=std::pow(2.f,bits-1);
            const float norm=c.gain>0?std::tanh(drive):1;
            auto stage=[&](float v){
                if(c.gain>0) v=std::tanh(v*drive)/norm;
                if(c.bit>0) v=std::round(v*steps)/steps;
                return v;
            };
            x={stage(x.l),stage(x.r)};
            const float a=.025f+.975f*unit(c.tone);
            tone_.l+=a*(x.l-tone_.l);tone_.r+=a*(x.r-tone_.r);tone_=flushTiny(tone_);
            x=tone_;
            float p=std::isfinite(c.pan)?std::clamp(c.pan,-1.f,1.f):0;
            x.l*=std::min(1.f,1-p);x.r*=std::min(1.f,1+p);
        }else tone_=x;
        if(c.chorus)x=chorus_.process(x,unit(c.chorusTime),unit(c.chorusRes),unit(c.chorusMix),std::clamp(c.chorusPan,-1.f,1.f));
        x=hp_.process(x,unit(c.hpf),unit(c.hpfRes),true);
        x=lp_.process(x,unit(c.lpf),unit(c.lpfRes),false);
        return x;
    }
};
enum class Mode { Empty, Recording, Playing, Overdub, Stopped };
enum class Edit { None, Double, First, Second, Overdub };
struct Controls {
    float input=1,record=1,output=1,loop=1,loopPan=0;
    bool inputMute=false,recordMute=false,outputMute=false,autoPan=false,monitor=true,loopMute=false;
};
struct Status {
    Mode mode; std::size_t frames; double position; int pad; bool busy,canUndo,canRedo;
    Stereo inputPeak,outputPeak; double bpm, bars; bool scratching, autoSync, hostValid; double reelAngle; Stereo recordPeak;
};
// Audio-thread owned after prepare. Commands occur between process calls.
// No locks, dynamic allocation, or file IO after prepare.
// Two fixed buffers: current audio and one undo/redo state. A bounded
// background copy on the audio thread prepares destructive editing.
class Looper {
    struct Bank { std::vector<Stereo> audio; std::size_t len=0; };
    std::array<Bank,2> b_;
    int current_=0, pad_=-1;
    bool undo_=false, redo_=false, reverse_=false, stopArmed_=false;
    bool clearedHistory_=false, clearedTempoSynced_=false;
    double clearedLoopBeats_=0;
    Mode mode_=Mode::Empty;
    Edit edit_=Edit::None;
    std::size_t copied_=0, target_=0, offset_=0;
    double sr_=44100, pos_=0, speed_=1, bpm_=120, beatsPerBar_=4;
    std::uint64_t clock_=0, lastStop_=0;
    bool scratching_=false,autoSync_=false,hostValid_=false,pitchLock_=true,tempoSynced_=false;
    double grainPhase_=0;
    double scratchRate_=0,reelAngle_=0,beat_=0,anchorBeat_=0,loopBeats_=0;
    // A host supplies absolute quarter-note position at each block start.
    // Prototype AUTO is varispeed; it is deliberately not pitch-preserving.
    void align(){
        if(!autoSync_||!hostValid_||loopBeats_<=0||!cur().len||pad_>=0||scratching_||reverse_||mode_==Mode::Overdub)return;
        double phase=std::fmod((beat_-anchorBeat_)*speed_,loopBeats_)/loopBeats_;
        if(phase<0)phase+=1;
        pos_=phase*double(cur().len);
    }
    void measureLoop(){tempoSynced_=false;grainPhase_=0;loopBeats_=double(cur().len)/sr_*bpm_/60;anchorBeat_=beat_;}
    Stereo inPeak_{},outPeak_{},recPeak_{},lastLoop_{},fadeFrom_{};
    unsigned fade_=0, fadeLength_=0;
    Controls c_{};
    FxControls fx_{}; Rack rack_{};
    Bank& cur(){return b_[current_];}
    const Bank& cur() const{return b_[current_];}
    Bank& alt(){return b_[1-current_];}
    static constexpr double tau=6.283185307179586;
    std::size_t start() const {return pad_<0?0:cur().len*std::size_t(pad_)/4;}
    std::size_t end() const {return pad_<0?cur().len:cur().len*std::size_t(pad_+1)/4;}
    void transition(){grainPhase_=0;fadeFrom_=lastLoop_;fade_=fadeLength_;}
    void history(){undo_=true;redo_=false;clearedHistory_=false;}
    void cancelCopy(){if(edit_!=Edit::None){edit_=Edit::None;undo_=redo_=false;}}
    void finishRecord(){
        if(mode_==Mode::Recording){
            history();pos_=0;mode_=cur().len?Mode::Playing:Mode::Empty;measureLoop();transition();
        }
    }
    void finishOverdub(){if(mode_==Mode::Overdub) mode_=Mode::Playing;}
    void restore(bool isRedo){
        stopArmed_=false;
        if(edit_!=Edit::None || mode_==Mode::Recording || mode_==Mode::Overdub) return;
        if(isRedo?!redo_:!undo_) return;
        const bool wasPlaying=mode_==Mode::Playing;
        auto oldLen=cur().len;
        current_=1-current_;undo_=isRedo;redo_=!isRedo;
        if(oldLen)loopBeats_*=double(cur().len)/double(oldLen);
        else if(cur().len){
            if(clearedHistory_){loopBeats_=clearedLoopBeats_;tempoSynced_=clearedTempoSynced_;anchorBeat_=beat_;}
            else measureLoop();
        }
        pad_=-1; pos_=0;
        mode_=cur().len?(wasPlaying?Mode::Playing:Mode::Stopped):Mode::Empty;
        transition();
    }
    void beginEdit(Edit e){
        if(scratching_ || edit_!=Edit::None || !cur().len || mode_==Mode::Recording || mode_==Mode::Overdub || pad_>=0) return;
        const auto n=cur().len;
        if(e==Edit::Double && n>capacity()/2) return;
        if((e==Edit::First||e==Edit::Second)&&n<2) return;
        if(e==Edit::Overdub&&(mode_!=Mode::Playing||speed_!=1||reverse_))return;
        target_=e==Edit::Double?n*2:e==Edit::First?n/2:e==Edit::Second?n-n/2:n;
        offset_=e==Edit::Second?n/2:0;copied_=0;edit_=e;undo_=redo_=false;stopArmed_=clearedHistory_=false;
    }
    void copyStep(std::size_t budget){
        if(edit_==Edit::None)return;
        auto& a=cur();auto& d=alt();
        const auto count=std::min(budget,target_-copied_);
        for(std::size_t i=0;i<count;++i){
            auto j=copied_+i; auto index=offset_+j;
            if(index>=a.len)index-=a.len; // only double can wrap
            d.audio[j]=a.audio[index];
        }
        copied_+=count;
        if(copied_!=target_)return;
        d.len=target_;
        const auto e=edit_;edit_=Edit::None;history();
        if(e==Edit::Overdub){mode_=Mode::Overdub;return;}
        current_=1-current_;
        if(e==Edit::Double)loopBeats_*=2;
        else if(e==Edit::First||e==Edit::Second)loopBeats_*=double(cur().len)/double(b_[1-current_].len);
        if(e==Edit::Second)pos_-=double(offset_);
        pos_=std::clamp(pos_,0.,double(cur().len-1));
        transition();
    }
    Stereo readAt(double p){
        const auto lo=start(),hi=end();
        if(hi<=lo)return {};
        const double n=double(hi-lo);
        if(p<double(lo)||p>=double(hi)){p=double(lo)+std::fmod(p-double(lo),n);if(p<double(lo))p+=n;}
        auto i=std::size_t(p);if(i>=hi)i=lo;
        auto j=i+1==hi?lo:i+1;
        auto f=float(p-double(i));
        return cur().audio[i]*(1-f)+cur().audio[j]*f;
    }
    double normalStep() const {
        double step=speed_;
        if((tempoSynced_||(autoSync_&&hostValid_))&&loopBeats_>0&&pad_<0&&!reverse_&&mode_!=Mode::Overdub)
            step=double(cur().len)/loopBeats_*bpm_/(60*sr_)*speed_;
        return step;
    }
    Stereo read(){
        // Two overlapping 40 ms grains maintain source pitch independently of
        // the transport cursor. Prototype stretch: no lookahead, no allocation.
        // Bypass for scratching, reverse, pads and overdub (true varispeed).
        const double step=normalStep();
        if(scratching_||reverse_||pad_>=0||mode_==Mode::Overdub||edit_==Edit::Overdub)return readAt(pos_);
        double pitch=fx_.pitch==1?1.:std::exp2(double(fx_.pitch)-1.);
        double wanted=(pitchLock_&&(tempoSynced_||autoSync_)&&speed_==1?1.:step)*pitch;
        double delta=wanted-step;
        if(std::abs(delta)<1e-5)return readAt(pos_);
        const double grain=std::max(16.,std::min(sr_*.04,double(cur().len)*.5));
        double a=grainPhase_, b=a+.5;if(b>=1)b-=1;
        float wa=float(1-std::abs(2*a-1));
        Stereo y=readAt(pos_+delta*a*grain)*wa+readAt(pos_+delta*b*grain)*(1-wa);
        grainPhase_+=1/grain;if(grainPhase_>=1)grainPhase_-=1;
        return y;
    }
    void advance(){
        const auto lo=double(start()),hi=double(end()),n=hi-lo;
        if(n<=0)return;
        double step=normalStep();
        if(scratching_)step=scratchRate_;
        else if(reverse_)step=-step;
        pos_+=step;
        reelAngle_=std::fmod(reelAngle_+step/(sr_*1.8),1.);
        if(reelAngle_<0)reelAngle_+=1;
        if(pos_>=hi||pos_<lo){
            pos_=lo+std::fmod(pos_-lo,n);
            if(pos_<lo)pos_+=n;
            transition();
        }
    }
    Stereo blend(Stereo x){
        if(fade_){float t=float(fadeLength_-fade_+1)/float(fadeLength_);x=fadeFrom_*(1-t)+x*t;--fade_;}
        lastLoop_=x;return x;
    }
    static void peak(Stereo& p,Stereo x,float decay){
        p.l=std::max(std::abs(x.l),p.l*decay);p.r=std::max(std::abs(x.r),p.r*decay);
    }
public:
    // 30 seconds default: ~20.2 MiB for both stereo float buffers at 44.1 kHz.
    void prepare(double sampleRate=44100,double seconds=30,double fadeMs=3){
        sr_=std::clamp(std::isfinite(sampleRate)?sampleRate:44100.,8000.,192000.);
        auto cap=std::size_t(sr_*std::clamp(std::isfinite(seconds)?seconds:30.,.001,60.));
        for(auto& bank:b_){bank.audio.assign(cap,{});bank.len=0;}
        fadeLength_=unsigned(sr_*std::clamp(fadeMs,0.,20.)/1000);
        current_=0;mode_=Mode::Empty;pad_=-1;undo_=redo_=reverse_=stopArmed_=clearedHistory_=clearedTempoSynced_=false;clearedLoopBeats_=0;edit_=Edit::None;
        rack_.prepare(sr_);pitchLock_=true;tempoSynced_=false;grainPhase_=0;clock_=0;scratching_=autoSync_=hostValid_=false;scratchRate_=reelAngle_=beat_=anchorBeat_=loopBeats_=0;pos_=0;speed_=1;fade_=0;lastLoop_=fadeFrom_=inPeak_=outPeak_=recPeak_={};
    }
    std::size_t capacity() const {return cur().audio.size();}
    void controls(Controls c){ c_=c; }
    void effects(FxControls fx){fx_=fx;}
    void tempo(double bpm,double beatsPerBar=4){
        if(std::isfinite(bpm)&&bpm>=20&&bpm<=400)bpm_=bpm;
        if(std::isfinite(beatsPerBar)&&beatsPerBar>0&&beatsPerBar<=32)beatsPerBar_=beatsPerBar;
    }
    void autoSync(bool enabled){if(enabled==autoSync_)return;autoSync_=enabled;if(enabled){align();transition();}}
    void hostBeat(double bpm,double absoluteBeat,bool valid=true,double bar=4){
        tempo(bpm,bar);
        hostValid_=valid&&std::isfinite(absoluteBeat);
        if(hostValid_){beat_=absoluteBeat;if(mode_==Mode::Playing)align();}
    }
    // Explicit post-capture alignment in development varispeed mode only.
    // Do not connect to the final pitch-locked SYNC button until stretch exists.
    void syncPrototype(double beats){
        if(!cur().len||!std::isfinite(beats)||beats<=0)return;
        loopBeats_=beats;anchorBeat_=beat_;autoSync_=true;align();transition();
    }
    void pitchLock(bool enabled){if(pitchLock_!=enabled){pitchLock_=enabled;transition();}}
    void syncToTempo(){
        if(!cur().len||mode_==Mode::Recording||mode_==Mode::Overdub||edit_!=Edit::None)return;
        loopBeats_=std::max(.25,std::round(double(cur().len)/sr_*bpm_/60*4)/4.);
        anchorBeat_=beat_;tempoSynced_=true;transition();
    }
    bool scratchBegin(){
        if(mode_!=Mode::Playing||edit_!=Edit::None||pad_>=0||!cur().len)return false;
        scratching_=true;scratchRate_=0;transition();return true;
    }
    void scratchMove(double rate){
        if(scratching_&&std::isfinite(rate))scratchRate_=std::clamp(rate,-8.,8.);
    }
    void scratchEnd(){
        if(!scratching_)return;
        scratching_=false;scratchRate_=0;align();transition();
    }
    void transport(){
        stopArmed_=false;
        if(!capacity()||edit_!=Edit::None)return;
        scratchEnd();if(pad_>=0){pad_=-1;pos_=0;mode_=Mode::Playing;transition();return;}
        switch(mode_){
        case Mode::Empty:
            alt().len=0;cur().len=0;undo_=redo_=clearedHistory_=false;pos_=0;mode_=Mode::Recording;break;
        case Mode::Recording:finishRecord();break;
        case Mode::Stopped: play();break;
        case Mode::Playing:beginEdit(Edit::Overdub);break;
        case Mode::Overdub:finishOverdub();break;
        }
    }
    void recordAction(){
        if(edit_!=Edit::None||mode_==Mode::Overdub)return;
        if(mode_==Mode::Recording){finishRecord();return;}
        // Separate REC starts a new take only when empty; CLEAR explicitly erases an existing loop.
        if(!cur().len){mode_=Mode::Empty;transport();}
    }
    void overdubAction(){
        if(mode_==Mode::Overdub){finishOverdub();return;}
        if(mode_==Mode::Playing&&(!tempoSynced_||std::abs(normalStep()-1)<1e-6))beginEdit(Edit::Overdub);
    }
    void play(){
        if(mode_==Mode::Recording)finishRecord();
        if(!cur().len||edit_!=Edit::None)return;
        pad_=-1;pos_=0;mode_=Mode::Playing;stopArmed_=false;align();transition();
    }
    void cancelStopTap(){stopArmed_=false;}
    void stop(){
        cancelStopTap();scratchEnd();cancelCopy();
        if(mode_==Mode::Recording)finishRecord();
        finishOverdub();
        pad_=-1;pos_=0;mode_=cur().len?Mode::Stopped:Mode::Empty;transition();
    }
    void stopTap(){
        if(stopArmed_&&mode_==Mode::Stopped&&cur().len&&clock_-lastStop_<=std::uint64_t(sr_*.30)){clear();}
        else{stop();lastStop_=clock_;stopArmed_=cur().len!=0;}
    }
    void clear(){
        stop();if(!cur().len)return;
        clearedLoopBeats_=loopBeats_;clearedTempoSynced_=tempoSynced_;
        alt().len=0;current_=1-current_;history();clearedHistory_=true;mode_=Mode::Empty;transition();
    }
    void doubleLength(){beginEdit(Edit::Double);}
    void keepFirst(){beginEdit(Edit::First);}
    void keepSecond(){beginEdit(Edit::Second);}
    void undo(){restore(false);}
    void redo(){restore(true);}
    void speed(double v){if(mode_!=Mode::Overdub && edit_!=Edit::Overdub && v!=speed_ && (v==.5||v==1||v==2)){speed_=v;transition();}}
    void reverse(bool v){if(mode_!=Mode::Overdub&&edit_!=Edit::Overdub&&reverse_!=v){reverse_=v;transition();}}
    void padDown(int p){
        if(p<0||p>3||cur().len<4||edit_!=Edit::None||mode_==Mode::Recording||mode_==Mode::Overdub)return;
        scratchEnd();pad_=p;pos_=reverse_?double(end()-1):double(start());mode_=Mode::Playing;stopArmed_=false;transition();
    }
    void padUp(int p){if(p==pad_&&p>=0){stop();stopArmed_=false;}}
    // Supports planar stereo input/output aliasing, as on MPC.
    void process(const float* l,const float* r,float* ol,float* or_,std::size_t n){
        if(!capacity()) {for(std::size_t i=0;i<n;++i){ol[i]=0;or_[i]=0;}return;}
        const float decay=float(std::exp(-1/(sr_*.25)));
        for(std::size_t i=0;i<n;++i){
            // Up to 16 stereo copies per audio frame, independent of loop length.
            copyStep(16);
            auto gain=[](float x){return std::isfinite(x)?std::clamp(x,0.f,2.f):0.f;};
            Stereo input=clean({l?l[i]:0,r?r[i]:0})*(c_.inputMute?0:gain(c_.input));
            peak(inPeak_,input,decay);
            if(fx_.pre)input=rack_.process(input,fx_,bpm_,beatsPerBar_);
            Stereo rec=clean(input*(c_.recordMute?0:gain(c_.record)));
            peak(recPeak_,rec,decay);
            Stereo loop{};
            bool readLoop=false;
            if(mode_==Mode::Recording){
                reelAngle_=std::fmod(reelAngle_+1/(sr_*1.8),1.);
                cur().audio[cur().len++]=rec;
                if(cur().len==capacity())finishRecord();
            } else if(mode_==Mode::Playing||mode_==Mode::Overdub){
                readLoop=true;loop=read();
                if(mode_==Mode::Overdub){
                    auto idx=std::size_t(pos_);
                    cur().audio[idx]=clean(cur().audio[idx]+rec);
                    loop=cur().audio[idx];
                }
                float p=std::clamp(c_.loopPan,-1.f,1.f);
                if(c_.autoPan&&cur().len)p=float(std::sin(tau*2*pos_/double(cur().len)));
                loop.l*=std::min(1.f,1-p);loop.r*=std::min(1.f,1+p);
                loop=loop*(c_.loopMute?0:gain(c_.loop));
            }
            loop=blend(loop);
            if(readLoop)advance();
            auto sum=loop+(c_.monitor?input:Stereo{});
            if(!fx_.pre)sum=rack_.process(sum,fx_,bpm_,beatsPerBar_);
            auto output=clean(sum*(c_.outputMute?0:gain(c_.output)));
            peak(outPeak_,output,decay);
            ol[i]=output.l;or_[i]=output.r;++clock_;beat_+=bpm_/(60*sr_);
        }
    }
    template<std::size_t N> std::array<float,N> waveform() const {
        std::array<float,N> out{};const auto& bank=cur();
        if(!bank.len)return out;
        for(std::size_t i=0;i<N;++i){
            auto lo=i*bank.len/N,hi=std::max(lo+1,(i+1)*bank.len/N);
            hi=std::min(hi,bank.len);
            if(lo>=hi)continue;
            auto step=std::max<std::size_t>(1,(hi-lo+31)/32);
            for(auto j=lo;j<hi;j+=step)out[i]=std::max(out[i],std::max(std::abs(bank.audio[j].l),std::abs(bank.audio[j].r)));
        }
        return out;
    }
    Status status() const {
        return {mode_,cur().len,pos_,pad_,edit_!=Edit::None,undo_,redo_,inPeak_,outPeak_,bpm_,double(cur().len)/sr_*bpm_/60/beatsPerBar_,scratching_,autoSync_,hostValid_,reelAngle_,recPeak_};
    }
};
} // namespace livevil
