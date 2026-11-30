#include "endgame.hpp"
#include <bit>
#include <ostream>
#include <stdexcept>
namespace pref {
namespace {
EndgameKey key_for(const std::int32_t codes[4],int leader,int mode){
    EndgameKey k;for(int s=0;s<4;++s)k.codes[s]=codes[s];
    std::sort(k.codes.begin()+(mode==0?1:0),k.codes.end());
    k.context=3*mode+leader;return k;
}
void put32(std::ostream& o,std::uint32_t v){for(int i=0;i<4;++i)o.put(static_cast<char>((v>>(8*i))&255));}
}
EndgameTable::EndgameTable(int depth):depth_(depth){
    if(depth<1||depth>4)throw std::invalid_argument("endgame depth 1–4");
    // All rank-owner words with exactly depth cards per seat. For each
    // suit length composition, split the word and retain canonical suit
    // order. Empty suits are included. Relative rank gaps are irrelevant.
    std::vector<int> owners;
    for(int s=0;s<3;++s)for(int i=0;i<depth;++i)owners.push_back(s);
    const int total=3*depth;
    for(int a=0;a<=std::min(8,total);++a)for(int b=0;b<=std::min(8,total-a);++b)
    for(int c=0;c<=std::min(8,total-a-b);++c){
        int d=total-a-b-c;if(d>8)continue;
        int lengths[4]={a,b,c,d};
        do{
            std::int32_t codes[4]{};Position p;int idx=0;
            for(int s=0;s<4;++s){
                for(int r=0;r<lengths[s];++r){int owner=owners[idx++];codes[s]|=owner<<(2*r);p.hand[owner]|=bit(8*s+r);}
                codes[s]|=3<<(2*lengths[s]);
            }
            if(codes[1]>codes[2]||codes[2]>codes[3])continue;
            // Mode 0: first suit is trump; modes 1,2: all suits interchangeable.
            for(int mode=0;mode<3;++mode){
                if(mode&&codes[0]>codes[1])continue;
                p.trump=mode?no_trump:0;p.misere=mode==2;
                for(int leader=0;leader<3;++leader){p.leader=leader;
                    auto k=key_for(codes,leader,mode);
                    int v=optimized_uncached(p);
                    entries_.push_back({k,static_cast<std::uint8_t>(v)});
                }
            }
        }while(std::next_permutation(owners.begin(),owners.end()));
    }
    std::sort(entries_.begin(),entries_.end(),[](const auto& a,const auto& b){return a.key<b.key;});
    for(std::size_t i=1;i<entries_.size();++i)if(entries_[i-1].key==entries_[i].key)throw std::logic_error("duplicate endgame key");
}
int EndgameTable::lookup(const std::int32_t codes[4],int leader,int mode)const{
    auto k=key_for(codes,leader,mode);
    auto it=std::lower_bound(entries_.begin(),entries_.end(),k,[](const auto& e,const auto& key){return e.key<key;});
    if(it!=entries_.end()&&it->key==k){++hits_;return it->tricks;}
    ++misses_;return -1;
}
void EndgameTable::write(std::ostream& o)const{
    // Explicit, portable format; no compiler-dependent struct padding.
    o.write("PREFEG01",8);put32(o,depth_);put32(o,entries_.size());
    for(const auto& e:entries_){for(auto code:e.key.codes)put32(o,code);o.put(static_cast<char>(e.key.context));o.put(static_cast<char>(e.tricks));}
    if(!o)throw std::runtime_error("endgame output failed");
}
}
