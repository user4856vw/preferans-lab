#include "competitive.hpp"
#include <iostream>
using namespace pref;using namespace pref::competitive;
void check(bool b){if(!b)throw std::runtime_error("competitive regression");}
int main(){
    for(int l=6;l<=10;++l)for(int m=0;m<5;++m){int b=rank(l,m);check(level(b)==l&&mode(b)==m);}
    for(int first=0;first<3;++first){
        Auction a(first);a.say(-1);a.say(-1);a.say(-1);check(a.finished&&a.owner==-1);
        Auction b(first);b.say(0);b.say(1);b.say(-1);check(b.turn==first&&b.allowed(1));b.say(1);b.say(-1);check(b.finished&&b.owner==first&&b.high==1);
        check(!b.contract_allowed(0)&&b.contract_allowed(1)&&!b.contract_allowed(misere_bid));
        Auction c(first);c.say(misere_bid);c.say(16);c.say(-1);check(c.turn==first&&!c.allowed(16)&&!c.allowed(17));c.say(-1);check(c.finished&&c.owner==(first+1)%3);
        Auction d(first);d.say(0);d.say(-1);d.say(-1);check(d.finished&&d.owner==first);
        auto deal=table_deal(42,first);auto dead=discard_bot(deal.hands[1]|deal.talon,0,42);
        auto p=contract(deal,1,0,dead);check(p.declarer==1&&std::popcount(p.hand[1])==10&&!(dead&p.hand[1]));
        auto r=raspas(deal);while(r.played<30){int card=raspas_bot(r);check(legal_raspas(r)&bit(card));play_raspas(r,card);if(r.played==3||r.played==6)check(r.p.leader==first);}
        check(r.tricks[0]+r.tricks[1]+r.tricks[2]==10);auto l=raspas_settlement(r);check(l.mountain==r.tricks);
    }
    auto a=settlement(0,rank(6,0),6,{6,2,2},true);check(a.pool[0]==2&&a.whists[1][0]==4&&a.whists[2][0]==4);
    auto b=settlement(0,rank(6,0),2,{5,3,2},true);check(b.mountain[0]==2&&b.whists[1][0]==12&&b.whists[2][0]==2);
    auto c=settlement(0,rank(7,4),2,{9,1,0},true);check(c.pool[0]==4&&c.mountain[1]==4);
    auto d=settlement(1,misere_bid,0,{4,2,4},true);check(d.mountain[1]==20);
    auto e=settlement(2,rank(10,4),0,{},false);check(e.pool[2]==10);
    std::mt19937_64 rng(20261201);
    for(int i=0;i<1000;++i){auto deal=table_deal(rng(),i%3);Auction a(deal.leader);int n=0;
        while(!a.finished){int b=bid_bot(a,deal.hands[a.turn]);check(a.allowed(b));a.say(b);check(++n<60);}
        if(a.owner>=0){auto d=discard_bot(deal.hands[a.owner]|deal.talon,a.high,rng());validate(contract(deal,a.owner,a.high,d));}}
    std::cout<<"competitive auction, discard, settlement and raspas fixtures passed\n";
}
