#pragma once
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cerrno>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <vector>
#if defined(__linux__) && !defined(__ANDROID__)
#include <sched.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <sys/prctl.h>
#include <signal.h>
#include <unistd.h>
#include <memory>
#endif
namespace pref {
// Zero internally means auto; the CLI accepts only "auto" or positive integers.
inline unsigned parse_workers(std::string_view s){
    if(s=="auto")return 0;
    unsigned n=0;auto [p,e]=std::from_chars(s.data(),s.data()+s.size(),n);
    if(e!=std::errc{}||p!=s.data()+s.size()||!n)throw std::invalid_argument("--workers expects auto or a positive integer");
    return n;
}
inline unsigned available_workers(){
#if defined(__linux__) && !defined(__ANDROID__)
    unsigned cpu=std::max(1u,std::thread::hardware_concurrency());
    cpu_set_t set;CPU_ZERO(&set);
    if(sched_getaffinity(0,sizeof(set),&set)==0)cpu=std::max(1,CPU_COUNT(&set));
    // cgroup v2: respect visible CPU quotas and memory limits at every ancestor.
    // The usual unified mount may be namespaced; root is always considered.
    std::string group,line;std::ifstream cg("/proc/self/cgroup");
    while(std::getline(cg,line))if(line.starts_with("0::"))group=line.substr(3);
    std::uint64_t headroom=std::numeric_limits<std::uint64_t>::max();
    std::ifstream mem("/proc/meminfo");std::string key,unit;std::uint64_t kb;
    while(mem>>key>>kb>>unit){if(key=="MemAvailable:"){headroom=kb*1024;break;}}
    auto limit_at=[&](const std::string& path){
        std::ifstream quota(path+"/cpu.max");std::string q;std::uint64_t period;
        if(quota>>q>>period&&q!="max"&&period){
            try{auto v=std::stoull(q);cpu=std::min<std::uint64_t>(cpu,std::max<std::uint64_t>(1,v/period));}catch(const std::exception&){}
        }
        std::ifstream maxfile(path+"/memory.max"),usedfile(path+"/memory.current");
        std::string m;std::uint64_t used;
        if(maxfile>>m&&usedfile>>used&&m!="max"){
            try{auto cap=std::stoull(m);headroom=std::min<std::uint64_t>(headroom,cap>used?cap-used:0);}catch(const std::exception&){}
        }
    };
    limit_at("/sys/fs/cgroup");
    if(!group.empty()&&group.front()=='/'&&group.find("..")==std::string::npos){
        while(group.size()>1){limit_at("/sys/fs/cgroup"+group);group.resize(group.find_last_of('/')); }
    }
    // Resource guard, not a game heuristic: current compact vendor hash uses
    // ~44 MiB per process, plus static move tables, root cache and overhead.
    // Reserve 128 MiB per worker, leaving 128 MiB of measured headroom.
    constexpr std::uint64_t reserve=128ull*1024*1024;
    if(headroom!=std::numeric_limits<std::uint64_t>::max())
        cpu=std::min<std::uint64_t>(cpu,std::max<std::uint64_t>(1,headroom>reserve?(headroom-reserve)/reserve:0));
    return std::max(1u,cpu);
#else
    return 1;
#endif
}
inline unsigned resolve_workers(unsigned requested,unsigned deals){
    if(!deals)throw std::invalid_argument("no deals");
    unsigned n=std::min(deals,requested?requested:available_workers());
#if !defined(__linux__) || defined(__ANDROID__)
    if(n>1)throw std::invalid_argument("multiple workers require Linux headless");
#endif
    return n;
}
// Called ONLY from a single-threaded headless CLI when workers > 1.
// Inputs are prepared in the parent; each process owns its solver. Results
// indexed by original deal, and parent reduces them in ascending order.
template<class Result,class Work>
std::vector<Result> process_deals(unsigned deals,unsigned requested,Work work){
    static_assert(std::is_trivially_copyable_v<Result>);
    unsigned n=resolve_workers(requested,deals);
    if(n==1){std::vector<Result> out(deals);for(unsigned i=0;i<deals;++i)out[i]=work(i);return out;}
#if defined(__linux__) && !defined(__ANDROID__)
    if(deals>std::numeric_limits<std::size_t>::max()/sizeof(Result))throw std::length_error("result buffer too large");
    std::size_t bytes=std::size_t(deals)*sizeof(Result);
    void* memory=mmap(nullptr,bytes,PROT_READ|PROT_WRITE,MAP_SHARED|MAP_ANONYMOUS,-1,0);
    if(memory==MAP_FAILED)throw std::runtime_error("cannot allocate shared results");
    auto* out=static_cast<Result*>(memory);
    struct Mapping{void* ptr;std::size_t bytes;~Mapping(){munmap(ptr,bytes);}} mapping{memory,bytes};
    for(unsigned i=0;i<deals;++i)std::construct_at(out+i);
    std::vector<pid_t> children;children.reserve(n);
    auto cleanup=[&](){for(auto pid:children)kill(pid,SIGTERM);for(auto pid:children){int status;while(waitpid(pid,&status,0)<0&&errno==EINTR){}}children.clear();};
    const pid_t parent=getpid();
    try{
        for(unsigned w=0;w<n;++w){
            pid_t pid=fork();
            if(pid<0)throw std::runtime_error("fork failed");
            if(pid==0){
                // If parent is interrupted or killed, don't leave orphan workers.
                if(prctl(PR_SET_PDEATHSIG,SIGTERM)<0||getppid()!=parent)_exit(2);
                try{for(std::uint64_t i=w;i<deals;i+=n)out[i]=work(static_cast<unsigned>(i));_exit(0);}
                catch(const std::exception& e){std::fprintf(stderr,"worker %u: %s\n",w,e.what());_exit(1);}
                catch(...){_exit(1);}
            }
            children.push_back(pid);
        }
        while(!children.empty()){
            int status=0;pid_t pid;
            do{pid=waitpid(-1,&status,0);}while(pid<0&&errno==EINTR);
            if(pid<0)throw std::runtime_error("waitpid failed");
            auto it=std::find(children.begin(),children.end(),pid);
            if(it==children.end())throw std::runtime_error("unexpected child");
            children.erase(it);
            if(!WIFEXITED(status)||WEXITSTATUS(status)!=0)throw std::runtime_error("benchmark worker failed; results discarded");
        }
        return std::vector<Result>(out,out+deals);
    }catch(...){cleanup();throw;}
#else
    throw std::logic_error("unreachable workers");
#endif
}
}
