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
        auto r=raspas(deal);
        auto changed=r;int actor=r.p.next();std::swap(changed.p.hand[(actor+1)%3],changed.p.hand[(actor+2)%3]);changed.talon[1]=r.talon[0];
        check(raspas_bot(raspas_view(r))==raspas_bot(raspas_view(changed)));
        while(r.played<30){int card=raspas_bot(raspas_view(r));check(legal_raspas(r)&bit(card));play_raspas(r,card);if(r.played==3||r.played==6)check(r.p.leader==first);}
        check(r.tricks[0]+r.tricks[1]+r.tricks[2]==10);auto l=raspas_settlement(r);check(l.mountain==r.tricks);
    }
    auto a=settlement(0,rank(6,0),6,{6,2,2},true);check(a.pool[0]==2&&a.whists[1][0]==4&&a.whists[2][0]==4);
    auto b=settlement(0,rank(6,0),2,{5,3,2},true);check(b.mountain[0]==2&&b.whists[1][0]==12&&b.whists[2][0]==2);
    auto c=settlement(0,rank(7,4),2,{9,1,0},true);check(c.pool[0]==4&&c.mountain[1]==4);
    auto d=settlement(1,misere_bid,0,{4,2,4},true);check(d.mountain[1]==20);
    auto e=settlement(2,rank(10,4),0,{},false);check(e.pool[2]==10);
    auto R=Convention::Rostov,L=Convention::Leningrad;
    for(int l=6;l<=10;++l){
        int price=2*(l-5),bid=rank(l,0);
        auto r=settlement(0,bid,2,{l-1,11-l,0},true,R);
        auto p=settlement(0,bid,2,{l-1,11-l,0},true,L);
        check(r.mountain[0]==price&&p.mountain[0]==2*price);
        check(r.whists[1][0]==r.whists[2][0]&&2*r.whists[1][0]==price*(11-l)+20);
        check(p.whists[1][0]==p.whists[2][0]&&2*p.whists[1][0]==2*price*(11-l)+4*price);
    }
    check(settlement(0,misere_bid,0,{2,4,4},true,L).mountain[0]==40);
    check(settlement(0,rank(6,0),2,{8,1,1},true,R).mountain[1]==2);
    check(settlement(0,rank(6,0),2,{8,1,1},true,L).mountain[1]==4);
    Auction exit(0,10);check(!exit.allowed(0)&&exit.allowed(10)&&exit.allowed(misere_bid));
    Raspas rr;rr.convention=R;rr.tricks={3,3,4};auto rl=raspas_settlement(rr);
    check(rl.whists[0][2]==10&&rl.whists[1][2]==10&&rl.mountain==std::array<int,3>{});
    rr.tricks={2,3,5};rl=raspas_settlement(rr);check(rl.whists[0][1]==15&&rl.whists[0][2]==25);
    rr.convention=L;rr.tricks={0,5,5};rl=raspas_settlement(rr,1,{3,0,0});check(rl.mountain[0]==-3&&rl.pool[0]==1&&rl.mountain[1]==20);
    for(int seed=0;seed<30;++seed){auto d=table_deal(seed,seed%3);auto r=raspas(d,R);
        check(legal_raspas(r)==r.p.hand[d.leader]);
        while(r.played<30){play_raspas(r,raspas_bot(raspas_view(r)));if(r.played%3==0)check(r.p.leader==r.last_winner);}
    }
    std::mt19937_64 rng(20261201);
    for(int i=0;i<1000;++i){auto deal=table_deal(rng(),i%3);Auction a(deal.leader);int n=0;
        while(!a.finished){int b=bid_bot(a,deal.hands[a.turn]);check(a.allowed(b));a.say(b);check(++n<60);}
        if(a.owner>=0){auto d=discard_bot(deal.hands[a.owner]|deal.talon,a.high,rng());validate(contract(deal,a.owner,a.high,d));}}
    std::cout<<"competitive auction, discard, settlement and raspas fixtures passed\n";
}
