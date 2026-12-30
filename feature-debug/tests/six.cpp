#include "mpc_vst2_abi.h"
#include <dlfcn.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>

static VstIntPtr host(AEffect*,VstInt32 op,VstInt32,VstIntPtr,void*,float){
    return op==audioMasterVersion?2400:0;
}
int main(int argc,char** argv){
    assert(argc==2);
    auto lib=dlopen(argv[1],RTLD_NOW);
    assert(lib);
    auto entry=(AEffect*(*)(audioMasterCallback))dlsym(lib,"VSTPluginMain");
    assert(entry);
    AEffect* instances[6]{};
    for(auto& p:instances){
        p=entry(host);assert(p);
        p->dispatcher(p,effOpen,0,0,nullptr,0);
        p->dispatcher(p,effSetSampleRate,0,0,nullptr,44100);
        p->dispatcher(p,effSetBlockSize,0,128,nullptr,0);
        p->dispatcher(p,effMainsChanged,0,1,nullptr,0);
        p->dispatcher(p,effStartProcess,0,0,nullptr,0);
    }
    auto run=[&](int blocks,bool input,int playing){
        for(int b=0;b<blocks;++b)for(int i=0;i<6;++i){
            float l[128],r[128],ol[128]{},orr[128]{};
            float v=.025f*(i+1);
            std::fill_n(l,128,input?v:0.f);std::fill_n(r,128,input?-v:0.f);
            float* in[]={l,r};float* out[]={ol,orr};
            auto p=instances[i];p->processReplacing(p,in,out,128);
            for(int j=0;j<128;++j){
                assert(std::isfinite(ol[j])&&std::isfinite(orr[j]));
                if(b>=4 && playing>=0){
                    float expected=(playing&(1<<i))?v:0;
                    if(std::abs(ol[j]-expected)>1.e-5f||std::abs(orr[j]+expected)>1.e-5f){
                        std::cerr<<"Mismatch "<<i<<" block "<<b<<" expected "<<expected<<" actual "<<ol[j]<<" "<<orr[j]<<"\n";
                        std::abort();
                    }
                }
            }
        }
    };
    run(6,false,0);
    for(auto p:instances)p->setParameter(p,8,1);
    run(128,true,-1);
    for(auto p:instances)p->setParameter(p,8,0);
    run(500,false,63);
    instances[0]->setParameter(instances[0],9,1);
    run(32,false,62);
    instances[0]->setParameter(instances[0],8,1);
    run(32,false,63);
    for(auto p:instances){
        p->dispatcher(p,effStopProcess,0,0,nullptr,0);
        p->dispatcher(p,effMainsChanged,0,0,nullptr,0);
        p->dispatcher(p,effClose,0,0,nullptr,0);
    }
    dlclose(lib);
    std::cout<<"PASS six native plugins, separate stereo loops, stop/restart one, unload\n";
}
