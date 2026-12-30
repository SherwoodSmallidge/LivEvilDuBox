#pragma once
#include "Performance.hpp"
#include <atomic>
#include <cstring>
namespace livevil {
// One writer per mailbox (host -> audio, or audio -> host). Every word is
// atomic; an odd/even sequence protects readers from partial bank updates.
// No allocation, locking, or spinning on the audio thread.
class SnapshotState {
public:
    using Presets=Performance::Presets;
    static constexpr unsigned width=std::tuple_size<Performance::Snapshot>::value;
    static constexpr unsigned wordCount=1+2*width;
    using Words=std::array<std::uint32_t,wordCount>;
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free,"Snapshot atomics must be lock-free");
    static_assert(sizeof(float)==4,"Project format requires 32-bit float");
    static Words pack(const Presets& p){
        Words w{};w[0]=(p.valid[0]?1u:0u)|(p.valid[1]?2u:0u);
        for(unsigned slot=0;slot<2;++slot)if(p.valid[slot])for(unsigned i=0;i<width;++i){
            float f=p.values[slot][i];if(!std::isfinite(f))f=0;f=std::clamp(f,0.f,1.f);
            std::memcpy(&w[1+slot*width+i],&f,4);
        }
        return w;
    }
    static bool unpack(const Words& w,Presets& p){
        if(w[0]&~3u)return false;
        Presets tmp{};
        for(unsigned slot=0;slot<2;++slot){
            tmp.valid[slot]=(w[0]&(1u<<slot))!=0;
            for(unsigned i=0;i<width;++i){
                float f;std::memcpy(&f,&w[1+slot*width+i],4);
                if(!std::isfinite(f)||f<0.f||f>1.f)return false;
                if(tmp.valid[slot])tmp.values[slot][i]=f;
            }
        }
        p=tmp;return true;
    }
    SnapshotState(){for(auto& v:words_)v.store(0);}
    std::uint32_t write(const Words& w){
        seq_.fetch_add(1);
        for(unsigned i=0;i<wordCount;++i)words_[i].store(w[i]);
        return seq_.fetch_add(1)+1;
    }
    bool tryRead(Words& w,std::uint32_t& generation)const{
        auto first=seq_.load();
        if(first&1u)return false;
        for(unsigned i=0;i<wordCount;++i)w[i]=words_[i].load();
        auto last=seq_.load();
        if(first!=last)return false;
        generation=last;return true;
    }
    // UI/control thread only; the audio thread uses the bounded tryRead().
    Words read(std::uint32_t& generation)const{
        Words w{};while(!tryRead(w,generation)){}return w;
    }
    std::uint32_t generation()const{return seq_.load();}
private:
    std::atomic<std::uint32_t> seq_{0};
    std::array<std::atomic<std::uint32_t>,wordCount> words_;
};
}
