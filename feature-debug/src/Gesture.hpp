#pragma once
#include <cstdint>
namespace livevil {
// Audio-thread state machine. Time is sample clock (not wall clock).
class HoldLatch {
    bool held_=false,latched_=false,armed_=false,suppress_=false;
    std::uint64_t first_=0;
public:
    void unlatch(){latched_=false;armed_=false;}
    bool active() const{return latched_||(held_&&!suppress_);}
    bool latched() const{return latched_;}
    bool update(bool down,std::uint64_t now,std::uint64_t window){
        if(down&&!held_){
            if(latched_){latched_=false;suppress_=true;armed_=false;}
            else if(armed_&&now-first_<=window){latched_=true;armed_=false;}
            else {first_=now;armed_=true;suppress_=false;}
        }
        if(!down&&held_){suppress_=false;if(now-first_>window)armed_=false;}
        if(armed_&&now-first_>window)armed_=false;
        held_=down;
        return latched_||(held_&&!suppress_);
    }
};
}
