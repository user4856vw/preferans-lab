#include "engine.hpp"
#include <algorithm>
#include <numeric>
#include <iostream>
#include <stdexcept>
#include <map>
using namespace pref;
void check(bool v,const char* msg){if(!v)throw std::runtime_error(msg);}
int main(){
    std::mt19937_64 rng(20261130);std::array<int,deck> cards;std::iota(cards.begin(),cards.end(),0);
    int comparisons=0;
    for(int size=1;size<=5;++size)for(int mode=0;mode<6;++mode)for(int trial=0;trial<40;++trial){
        std::shuffle(cards.begin(),cards.end(),rng);Position p;p.leader=trial%3;p.declarer=(trial/3)%3;p.trump=mode<4?mode:no_trump;p.misere=mode==5;
        for(int i=0;i<3*size;++i)p.hand[i%3]|=bit(cards[i]);
        for(int step=0;step<3;++step){
            int a=exhaustive(p),b=optimized(p);if(a!=b){std::cerr<<"mismatch size="<<size<<" mode="<<mode<<" trial="<<trial<<" table="<<p.table.size()<<" expected="<<a<<" actual="<<b<<'\n';for(auto h:p.hand)std::cerr<<" hand="<<h;std::cerr<<" leader="<<p.leader<<" dec="<<p.declarer<<"\n";return 1;}++comparisons;
            auto m=legal(p);if(!m)break;auto c=std::countr_zero(m);p=play(p,c).first;
        }
    }
    Position p{{bit(0),bit(8),bit(1)},0,0,1,false,{}};p=play(p,0).first;check(legal(p)==bit(8),"mandatory trump");
    InformationSet x;x.own=bit(0);x.unseen=bit(1)|bit(2);x.remaining={1,1,1};std::map<Mask,int> freq;
    for(int i=0;i<4000;++i)++freq[sample(x,rng).hand[1]];
    check(freq.size()==2&&freq[bit(1)]>1800&&freq[bit(1)]<2200,"uniform sample sanity");
    x.forbidden[1]=bit(1);check(sample(x,rng).hand[1]==bit(2),"exclusion");
    x.forbidden[2]=bit(1);bool rejected=false;try{sample(x,rng);}catch(const std::invalid_argument&){rejected=true;}check(rejected,"impossible information set");
    std::cout<<comparisons<<" differential comparisons passed; uniform sampling and exclusions passed\n";
}
