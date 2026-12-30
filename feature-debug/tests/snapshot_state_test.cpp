#include "../src/SnapshotState.hpp"
#include <thread>
#include <cassert>
#include <iostream>
using namespace livevil;
int main(){
    SnapshotState box;
    std::atomic<bool> done{false};
    std::thread writer([&]{
        for(unsigned j=1;j<=20000;++j){
            Performance::Presets p{};p.valid={true,true};
            float v=float(j%127)/127.f;
            p.values[0].fill(v);p.values[1].fill(1-v);
            box.write(SnapshotState::pack(p));
        }
        done.store(true);
    });
    unsigned reads=0;
    do{
        SnapshotState::Words words{};uint32_t gen=0;
        if(!box.tryRead(words,gen)||!gen)continue;
        Performance::Presets p{};assert(SnapshotState::unpack(words,p));
        assert(p.valid[0]&&p.valid[1]);
        for(float v:p.values[0])assert(v==p.values[0][0]);
        for(float v:p.values[1])assert(v==p.values[1][0]);
        assert(std::abs(p.values[0][0]+p.values[1][0]-1)<1e-6f);++reads;
    }while(!done.load()||!reads);
    writer.join();
    std::cout<<"PASS: lock-free atomic snapshot publication, "<<reads<<" consistent reads during 20,000 writes\n";
}
