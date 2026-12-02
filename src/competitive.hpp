#pragma once
#include "table_game.hpp"
#include "misere_selection.hpp"
#include <array>
#include <algorithm>
namespace pref::competitive {
// Bid order: 6S,6C,6D,6H,6NT ... 8NT, misere, 9S ... 10NT.
constexpr int pass=-1,misere_bid=15,last_bid=25;
constexpr int suit_order[5]={0,3,2,1,4};
inline int mode(int bid){if(bid==misere_bid)return 5;return suit_order[(bid-(bid>misere_bid))%5];}
inline int level(int bid){return bid==misere_bid?0:6+(bid-(bid>misere_bid))/5;}
inline int rank(int l,int m){
    if(m==5)return misere_bid;
    if(l<6||l>10||m<0||m>4)throw std::invalid_argument("invalid contract");
    int i=0;while(suit_order[i]!=m)++i;return 5*(l-6)+i+(l>=9);
}
enum class Convention {Sochi=0,Rostov=1,Leningrad=2};
inline bool rostov(Convention c){return c==Convention::Rostov;}
inline bool leningrad(Convention c){return c==Convention::Leningrad;}
struct Auction {
    int first,turn,high=-1,owner=-1,min_bid=0;unsigned passed=0,spoken=0,misere_called=0;bool finished=false;
    explicit Auction(int leader,int minimum=0):first(leader),turn(leader),min_bid(minimum){if(leader<0||leader>=3||minimum<0||minimum>10)throw std::invalid_argument("invalid first hand");}
    bool allowed(int b)const{
        if(finished||b<pass||b>last_bid)return false;
        if(b==pass)return true;
        if(misere_called&(1u<<turn))return false;
        if(b==misere_bid)return !(spoken&(1u<<turn))&&high<misere_bid;
        if(b==high)return owner>=0&&owner!=turn&&(turn-first+3)%3<(owner-first+3)%3&&high!=misere_bid;
        // Ordinary auction proceeds one rung at a time; nine overcalls misere.
        return b==(high<0?min_bid:high+1+(high==misere_bid-1));
    }
    void say(int b){
        if(!allowed(b))throw std::invalid_argument("illegal auction bid");
        spoken|=1u<<turn;
        if(b==pass)passed|=1u<<turn;else{high=b;owner=turn;if(b==misere_bid)misere_called|=1u<<turn;}
        unsigned active=3-std::popcount(passed);
        if(active==0||(active==1&&owner>=0&&!(passed&(1u<<owner)))){finished=true;return;}
        do{turn=(turn+1)%3;}while(passed&(1u<<turn));
    }
    bool contract_allowed(int b)const{return finished&&owner>=0&&b>=high&&b<=last_bid&&((b==misere_bid)==(high==misere_bid));}
};
inline Auction replay_auction(int leader,const std::vector<int>& history){Auction a(leader);for(int b:history)a.say(b);return a;}
// Transparent provisional bidding heuristic: rank-weighted strength, bonus
// for a long trump suit. It is not a calibrated probability or optimal bidder.
// No talon or opponent cards enter this interface.
inline int strength(Mask h,int trump){
    int q=0;constexpr int honor[8]={4,3,2,1,0,0,0,0};
    for(Mask m=h;m;m&=m-1)q+=honor[std::countr_zero(m)%8];
    if(trump!=4)q+=2*std::max(0,std::popcount(h&(Mask{255}<<(8*trump)))-2);
    return q;
}
inline int bid_bot(const Auction& a,Mask own){
    if(a.allowed(misere_bid)&&misere_selection::rank_gaps(own,~own)<=11)return misere_bid;
    int best=-1;
    for(int b=0;b<=last_bid;++b)if(b!=misere_bid&&strength(own,mode(b))>=19+4*(level(b)-6))best=b;
    if(best<0)return pass;
    if(a.allowed(a.high)&&a.high>=0&&a.high<=best)return a.high;
    for(int b=0;b<=best;++b)if(b!=misere_bid&&a.allowed(b))return b;
    return pass;
}
inline Mask discard_bot(Mask twelve,int b,std::uint64_t seed){
    std::mt19937_64 rng(seed);
    if(b==misere_bid)return misere_selection::select_discard(twelve,rng);
    Mask best=0;int q=-1;
    for(Mask a=twelve;a;a&=a-1)for(Mask c=a&(a-1);c;c&=c-1){
        Mask d=bit(std::countr_zero(a))|bit(std::countr_zero(c));int v=strength(twelve&~d,mode(b));
        if(v>q){q=v;best=d;}
    }return best;
}
inline Position contract(const TableDeal& d,int declarer,int b,Mask dead){
    if(declarer<0||declarer>2||b<0||b>25||std::popcount(dead)!=2||(dead&~(d.hands[declarer]|d.talon)))throw std::invalid_argument("invalid competitive contract");
    Position p;p.hand=d.hands;p.hand[declarer]=(p.hand[declarer]|d.talon)&~dead;p.declarer=declarer;p.leader=d.leader;p.trump=std::min(mode(b),no_trump);p.misere=b==misere_bid;validate(p);return p;
}
inline int norm(int l){return l==6?4:l==7?2:1;}
inline bool whist_bot(Mask own,int b){return strength(own,mode(b))>= (level(b)==6?11:level(b)==7?8:5);}
struct Ledger {std::array<int,3> pool{},mountain{};std::array<std::array<int,3>,3> whists{};};
// Sochi-style responsible, non-gentlemanly whist, no pool closure here.
inline Ledger settlement(int dec,int b,unsigned whist,const std::array<int,3>& tricks,bool played,Convention convention=Convention::Sochi){
    Ledger r;int t=tricks[dec];
    if(b==misere_bid){if(t==0)r.pool[dec]=10;else r.mountain[dec]=(leningrad(convention)?20:10)*t;return r;}
    int l=level(b),price=2*(l-5),stake=price*(leningrad(convention)?2:1);
    int liability=convention==Convention::Sochi?stake:stake/2;
    int consolation=rostov(convention)?10:stake;
    if(!played){r.pool[dec]=price;return r;}
    int shortfall=std::max(0,l-t);
    if(!shortfall)r.pool[dec]=price;else r.mountain[dec]=stake*shortfall;
    int count=std::popcount(whist),def=10-t;
    for(int i=0;i<3;++i)if(i!=dec){
        r.whists[i][dec]=consolation*shortfall;
        if(whist&(1u<<i))r.whists[i][dec]+=stake*(count==1?def:tricks[i]);
    }
    if(convention!=Convention::Sochi&&shortfall&&count==1){
        // Gentleman whist: split the entire defensive entry, including consolation.
        int a=(dec+1)%3,b=(dec+2)%3;int total=r.whists[a][dec]+r.whists[b][dec];
        r.whists[a][dec]=r.whists[b][dec]=total/2;
    }
    // On six/seven, two whisters have separate obligations. One partner's
    // surplus cannot cancel the other's undertrick liability.
    if(count==2&&l<=7){
        for(int i=0;i<3;++i)if(i!=dec)r.mountain[i]+=liability*std::max(0,norm(l)/2-tricks[i]);
    }else if(count&&def<norm(l)){
        if(count==1)r.mountain[std::countr_zero(whist)]+=liability*(norm(l)-def);
        else if(count==2)r.mountain[(dec+2)%3]+=liability*(norm(l)-def);
    }
    return r;
}
// All-pass is a distinct three-way objective, not misere against two partners.
struct Raspas {Position p;std::array<int,3> tricks{};std::vector<int> last;int last_leader=-1,last_winner=-1;unsigned played=0;int first=0;Convention convention=Convention::Sochi;std::array<int,2> talon{};};
inline Raspas raspas(const TableDeal& d,Convention convention=Convention::Sochi){
    Raspas r;r.convention=convention;r.p.hand=d.hands;r.p.leader=r.first=d.leader;r.talon={d.own_order.at(10),d.own_order.at(11)};return r;
}
inline int led_suit(const Raspas& r){unsigned t=r.played/3;return t<2&&!rostov(r.convention)?r.talon[t]/8:r.p.table.empty()?-1:r.p.table[0]/8;}
// Actor-local policy input. No full deal, opponent hands, or unrevealed talon.
// Own cards, cards already played in this trick, and the public required suit
// are sufficient for the unchanged greedy policy.
struct RaspasTurn {
    Mask own=0;
    std::array<int,2> table{-1,-1};
    unsigned size=0;
    int led=-1;
    bool operator==(const RaspasTurn&)const=default;
};
inline RaspasTurn raspas_turn(Mask own,const std::vector<int>& table,int led){
    if(table.size()>2||led<-1||led>=4)throw std::invalid_argument("invalid raspas policy turn");
    RaspasTurn t;t.own=own;t.size=unsigned(table.size());t.led=led;
    for(unsigned i=0;i<t.size;++i)t.table[i]=table[i];
    return t;
}
inline RaspasTurn actor_turn(const Raspas& r){
    return raspas_turn(r.p.hand[r.p.next()],r.p.table,led_suit(r));
}
inline Mask legal_raspas_turn(const RaspasTurn& t){
    Mask f=t.led<0?0:t.own&(Mask{255}<<(t.led*8));return f?f:t.own;
}
inline Mask legal_raspas(const Raspas& r){return legal_raspas_turn(actor_turn(r));}
inline void play_raspas(Raspas& r,int c){
    if(c<0||c>=32||!(legal_raspas(r)&bit(c)))throw std::invalid_argument("illegal raspas move");
    int led=led_suit(r);if(led<0)led=c/8;
    r.p.hand[r.p.next()]^=bit(c);r.p.table.push_back(c);++r.played;
    if(r.p.table.size()==3){
        int w=0;for(int i=1;i<3;++i)if(r.p.table[i]/8==led&&(r.p.table[w]/8!=led||r.p.table[i]<r.p.table[w]))w=i;
        // If nobody has the talon suit, first played suit determines winner.
        if(r.p.table[w]/8!=led){w=0;for(int i=1;i<3;++i)if(r.p.table[i]/8==r.p.table[0]/8&&r.p.table[i]<r.p.table[w])w=i;}
        r.last_leader=r.p.leader;r.last_winner=(r.p.leader+w)%3;r.last=r.p.table;++r.tricks[r.last_winner];r.p.table.clear();
        r.p.leader=r.played<9&&!rostov(r.convention)?r.first:r.last_winner;
    }
}
inline int raspas_greedy(const RaspasTurn& t){
    Mask m=legal_raspas_turn(t);int led=t.led,winner=-1;
    for(unsigned i=0;i<t.size;++i){int c=t.table[i];if(c/8==led&&(winner<0||c<winner))winner=c;}
    int best=-1,score=-1000;
    for(;m;m&=m-1){int c=std::countr_zero(m);bool loses=led>=0&&(c/8!=led||(winner>=0&&c>winner));int q=loses?100+(7-c%8):c%8;
        if(q>score){score=q;best=c;}}
    return best;
}
// Compatibility adapter for game controllers and historical tests.
// The decision algorithm itself can only accept an actor-local RaspasTurn.
inline int raspas_bot(const Raspas& r){return raspas_greedy(actor_turn(r));}
inline Ledger raspas_settlement(const Raspas& r,unsigned streak=0,const std::array<int,3>& mountain={}){
    Ledger l;
    if(rostov(r.convention)){
        int best=*std::min_element(r.tricks.begin(),r.tricks.end());
        int winners=std::count(r.tricks.begin(),r.tricks.end(),best);
        for(int i=0;i<3;++i)if(r.tricks[i]==best){
            if(!best)l.pool[i]=1;
            for(int j=0;j<3;++j)if(r.tricks[j]>best)l.whists[i][j]=5*r.tricks[j]/winners;
        }
    }else{
        int price=leningrad(r.convention)?2*(1+std::min(streak,2u)):1;
        for(int i=0;i<3;++i){
            l.mountain[i]=price*r.tricks[i];
            if(!r.tricks[i]){
                if(leningrad(r.convention)){
                    int credit=std::min(price,mountain[i]);l.mountain[i]=-credit;l.pool[i]=price-credit;
                }else l.pool[i]=1;
            }
        }
    }
    return l;
}
}
