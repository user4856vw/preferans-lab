#include "raspas_card_counting.hpp"
#include <iostream>
using namespace pref;
namespace rr=raspas_public;namespace c=competitive;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
rr::CardCounting brute(const rr::View& v){
    rr::CardCounting o;int actor=v.actor();Mask known=0;for(int card:v.talon)if(card>=0)known|=bit(card);
    Mask unseen=~(v.own|v.seen|known);
    std::array<Mask,4> hands{};hands[actor]=v.own;hands[3]=known;
    for(auto& seat:o.suits)for(auto& r:seat)r={9,0};
    auto go=[&](auto&& self,Mask rest)->void{
        if(!rest){
            for(int p=0;p<3;++p)if(std::popcount(hands[p])!=v.remaining[p])return;
            if(std::popcount(hands[3])!=2)return;
            ++o.support;
            for(int p=0;p<4;++p)for(Mask m=hands[p];m;m&=m-1)++o.ownership[p][std::countr_zero(m)];
            for(int p=0;p<3;++p)for(int suit=0;suit<4;++suit){
                unsigned n=std::popcount(hands[p]&(Mask(255)<<(8*suit)));
                auto& z=o.suits[p][suit];z.min=std::min(z.min,n);z.max=std::max(z.max,n);
            }
            return;
        }
        Mask bit=rest&(-rest);rest^=bit;
        for(int p=0;p<4;++p){
            if(p==actor)continue;
            if(p<3&&((v.voids[p]&bit)||std::popcount(hands[p])>=v.remaining[p]))continue;
            if(p==3&&std::popcount(hands[p])==2)continue;
            hands[p]|=bit;self(self,rest);hands[p]^=bit;
        }
    };
    go(go,unseen);return o;
}
int main(int argc,char** argv){try{
    unsigned deals=argc>1?std::stoul(argv[1]):300;
    std::mt19937_64 dr(0x390232ab),ar(0x9ba12567);
    std::array<unsigned,3> checked{},exact{},substitutions{};
    for(unsigned k=0;k<deals;++k){
        int cv=k%3;auto d=table_deal(dr(),(k/3)%3);auto r=c::raspas(d,static_cast<c::Convention>(cv));Mask seen=0;std::array<Mask,3> voids{};
        while(r.played<30){
            auto v=rr::public_view(r,seen,voids);rr::Sampler s(v);auto o=rr::count_cards(v);++checked[cv];
            check(o.support==s.count(),"support");
            for(int card=0;card<32;++card){
                std::uint64_t sum=0;for(int p=0;p<4;++p)sum+=o.ownership[p][card];
                check(sum==((v.seen&bit(card))?0:o.support),"card partition");
                for(int p=0;p<3;++p)if(v.voids[p]&bit(card))check(o.ownership[p][card]==0,"void");
            }
            for(int p=0;p<4;++p){
                std::uint64_t sum=0;for(auto n:o.ownership[p])sum+=n;
                check(sum==o.support*unsigned(p==3?2:v.remaining[p]),"capacity");
                if(p<3)for(int suit=0;suit<4;++suit){
                    auto z=o.suits[p][suit];std::uint64_t n=0;for(int j=0;j<8;++j)n+=o.ownership[p][suit*8+j];
                    check(z.min<=z.max&&z.max<=unsigned(v.remaining[p])&&z.min*o.support<=n&&n<=z.max*o.support,"range");
                    unsigned actual=std::popcount(r.p.hand[p]&(Mask(255)<<(8*suit)));
                    check(actual>=z.min&&actual<=z.max,"actual range");
                }
            }
            auto w=s.at(s.count()-1);auto alt=rr::public_view(w,seen,voids);
            check(alt==v&&rr::count_cards(alt)==o,"hidden-world invariance");++substitutions[cv];
            if(r.played>=23){check(brute(v)==o,"independent brute allocation counts/ranges");++exact[cv];}
            Mask m=c::legal_raspas(r);unsigned n=std::uniform_int_distribution<unsigned>(0,std::popcount(m)-1)(ar);while(n--)m&=m-1;
            int x=std::countr_zero(m),actor=r.p.next(),led=c::led_suit(r);
            c::play_raspas(r,x);seen|=bit(x);if(led>=0&&x/8!=led)voids[actor]|=Mask(255)<<(8*led);
        }
    }
    for(int i=0;i<3;++i)std::cout<<"convention="<<i<<" positions="<<checked[i]<<" exact_brute="<<exact[i]<<" substitutions="<<substitutions[i]<<"\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
