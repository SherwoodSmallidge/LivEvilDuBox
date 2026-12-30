#pragma once
#include "Performance.hpp"
#include <atomic>
#include <mutex>

namespace livevil {
// Same-process, six-instance link bus. No instance pointers, audio buffers,
// locks, allocations or host calls in publish/drain. Each source/destination
// pair is a single-producer/single-consumer bounded mailbox. Slot generation
// protects a newly loaded instance from events meant for a destroyed one.
// Creation/destruction are non-realtime SDK lifecycle operations.
class LinkBus {
public:
    static constexpr unsigned peers=6,capacity=512;
    struct Handle {unsigned slot=peers;std::uint32_t generation=0;explicit operator bool() const{return slot<peers&&generation!=0;}};
    struct Message {Event event{Control::Count,0};std::uint32_t sequence=0,source=0,dest=0;unsigned releaseMask=0;};
private:
    struct alignas(64) Mailbox{
        std::array<Message,capacity> items{};
        std::atomic<std::uint32_t> write{0},read{0},overflows{0};
        bool push(Message m){
            auto w=write.load(std::memory_order_relaxed),r=read.load(std::memory_order_acquire);
            if(w-r>=capacity){overflows.fetch_add(1,std::memory_order_release);return false;}
            items[w%capacity]=m;write.store(w+1,std::memory_order_release);return true;
        }
        bool peek(Message& m){
            auto r=read.load(std::memory_order_relaxed);
            if(r==write.load(std::memory_order_acquire))return false;
            m=items[r%capacity];return true;
        }
        void pop(){read.store(read.load(std::memory_order_relaxed)+1,std::memory_order_release);}
        void discard(){read.store(write.load(std::memory_order_acquire),std::memory_order_release);}
    };
    std::array<std::array<Mailbox,peers>,peers> queues_{};
    std::array<std::atomic<std::uint32_t>,peers> generations_{};
    std::atomic<unsigned> links_{0};
    std::atomic<std::uint32_t> sequence_{0};
    std::uint32_t nextGeneration_=0;
    std::mutex lifecycle_;
    static constexpr unsigned mask(Link l){return l==Link::None?0u:1u<<(unsigned(l)-1);}
    void publish(Handle h,Event e,unsigned release){
        if(!h)return;
        for(unsigned d=0;d<peers;++d){
            auto gen=generations_[d].load(std::memory_order_acquire);
            if(!gen||d==h.slot)continue;
            queues_[h.slot][d].push({e,sequence_.fetch_add(1,std::memory_order_relaxed),h.generation,gen,release});
        }
    }
public:
    LinkBus()=default;
    LinkBus(const LinkBus&)=delete;LinkBus& operator=(const LinkBus&)=delete;
    Handle attach(bool* first=nullptr){
        std::lock_guard<std::mutex> guard(lifecycle_);
        bool empty=true;for(auto& g:generations_)if(g.load())empty=false;
        if(first)*first=empty;
        for(unsigned i=0;i<peers;++i)if(!generations_[i].load()){
            if(empty)links_.store(0,std::memory_order_release);
            if(++nextGeneration_==0)++nextGeneration_;
            // Only this destination owns its read cursors after attachment.
            for(unsigned s=0;s<peers;++s)queues_[s][i].discard();
            generations_[i].store(nextGeneration_,std::memory_order_release);
            return {i,nextGeneration_};
        }
        return {};
    }
    void detach(Handle h){
        if(!h)return;
        std::lock_guard<std::mutex> guard(lifecycle_);
        if(generations_[h.slot].load()!=h.generation)return;
        // Other instances release any linked gates from a disappearing peer.
        publish(h,{Control::Count,0},links_.load());
        generations_[h.slot].store(0,std::memory_order_release);
        bool empty=true;for(auto& g:generations_)if(g.load())empty=false;
        if(empty)links_.store(0,std::memory_order_release);
    }
    unsigned activeCount()const{unsigned n=0;for(auto& g:generations_)if(g.load(std::memory_order_relaxed))++n;return n;}
    unsigned links()const{return links_.load(std::memory_order_acquire);}
    bool linked(Link l)const{return (links()&mask(l))!=0;}
    void setLink(Handle h,Link l,bool enabled){
        if(!h||!mask(l))return;
        auto before=enabled?links_.fetch_or(mask(l),std::memory_order_acq_rel):links_.fetch_and(~mask(l),std::memory_order_acq_rel);
        if(!enabled&&(before&mask(l)))publish(h,{Control::Count,0},mask(l));
    }
    void send(Handle h,Event e){if(h&&linked(linkFor(e.id)))publish(h,e,0);}
    // Destination-owned overflow cursors. On overflow, drop that backlog and
    // release momentary gates instead of leaving a held note/scratch stuck.
    struct Reader{std::array<std::uint32_t,peers> overflow{};};
    template<class Fn> void drain(Handle h,Reader& reader,Fn fn){
        if(!h)return;
        for(unsigned s=0;s<peers;++s){
            auto& q=queues_[s][h.slot];auto n=q.overflows.load(std::memory_order_acquire);
            if(n!=reader.overflow[s]){reader.overflow[s]=n;q.discard();fn(Message{{Control::Count,0},0,0,h.generation,7});}
        }
        // Bounded work per block; merge currently published heads by sequence.
        for(unsigned count=0;count<peers*capacity;++count){
            unsigned best=peers;Message event{};
            for(unsigned s=0;s<peers;++s){Message m{};
                if(s==h.slot||!queues_[s][h.slot].peek(m))continue;
                if(best==peers||std::int32_t(m.sequence-event.sequence)<0){best=s;event=m;}
            }
            if(best==peers)break;
            queues_[best][h.slot].pop();
            if(event.dest==h.generation&&(event.releaseMask||generations_[best].load(std::memory_order_acquire)==event.source))fn(event);
        }
    }
};
inline LinkBus& processLinkBus(){static LinkBus bus;return bus;}
}
