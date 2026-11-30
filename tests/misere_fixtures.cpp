#include "engine.hpp"
#include "misere_selection.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
using namespace pref;
void check(bool x,const char* why){if(!x)throw std::runtime_error(why);}
Mask hand(const char* cards){
    std::istringstream in(cards);std::string c;Mask h=0;
    while(in>>c){check(c.size()==2,"card notation");auto r=std::string("AKQJT987").find(c[0]),s=std::string("SHDC").find(c[1]);check(r<8&&s<4,"card id");auto m=bit(8*s+r);check(!(h&m),"duplicate");h|=m;}
    return h;
}
Position position(const char*a,const char*b,const char*c,int leader){
    Position p;p.hand={hand(a),hand(b),hand(c)};p.leader=leader;p.misere=true;validate(p);return p;
}
// Independent small-position oracle: direct array/list recursion, separate
// legal-card and winner implementation; no call into production play/solver.
int oracle(std::array<Mask,3> h,int leader,std::vector<int> table,int declarer){
    if(!(h[0]|h[1]|h[2]))return 0;
    int who=(leader+table.size())%3;Mask legal=h[who],follow=0;
    if(!table.empty()){for(int c=0;c<32;++c)if(c/8==table[0]/8&&(legal&bit(c)))follow|=bit(c);if(follow)legal=follow;}
    int best=who==declarer?11:-1;
    for(int c=0;c<32;++c)if(legal&bit(c)){
        auto hh=h;auto t=table;hh[who]^=bit(c);t.push_back(c);int l=leader,won=0;
        if(t.size()==3){int w=0;for(int i=1;i<3;++i)if(t[i]/8==t[0]/8&&t[i]<t[w])w=i;l=(leader+w)%3;won=l==declarer;t.clear();}
        int value=won+oracle(hh,l,t,declarer);
        best=who==declarer?std::min(best,value):std::max(best,value);
    }
    return best;
}
int card_value(const Position&p,int card){for(auto m:evaluate(p))if(m.card==card)return m.tricks;throw std::runtime_error("absent move");}
void small(const Position&p,int expected){
    check(oracle(p.hand,p.leader,p.table,p.declarer)==expected,"independent oracle mismatch");
    check(optimized(p)==expected&&exhaustive(p)==expected,"solver result mismatch");
    std::array<int,4> permutation{0,1,2,3};
    do{
        for(int rotation=0;rotation<3;++rotation){
            Position q=p;q.hand={};q.leader=(p.leader+rotation)%3;q.declarer=(p.declarer+rotation)%3;
            auto map=[&](int c){return permutation[c/8]*8+c%8;};
            for(int i=0;i<3;++i)for(Mask m=p.hand[i];m;m&=m-1)q.hand[(i+rotation)%3]|=bit(map(std::countr_zero(m)));
            for(unsigned i=0;i<p.table.size();++i)q.table[i]=map(p.table[i]);
            check(optimized(q)==expected,"seat/suit symmetry");
        }
    }while(std::next_permutation(permutation.begin(),permutation.end()));
}
int main(){
    // Published positions, card facts only; source in docs/misere-populations.md.
    auto exit=position("7C 8D 8H","JH TH 9H","7D AH 7H",2);
    small(exit,2);check(card_value(exit,8)==2&&card_value(exit,15)==0&&card_value(exit,23)==1,"exit removal");
    auto train=position("9C 9H 8H 7H","QC TC 7C TH","AC JC 8C JH",2);
    small(train,3);check(card_value(train,11)==3&&card_value(train,24)==0&&card_value(train,27)==0&&card_value(train,30)==1,"forced train");
    auto kov=position("TS 9S 8S 7S 8C 9D 8D 7D 9H 8H","AS KS QC JC TC AD AH KH QH TH","QS JS 9C 7C KD QD JD TD JH 7H",2);
    check(optimized(kov)==1&&card_value(kov,17)>=1,"Kovalevskaya solver snapshot and documented catch");
    auto lasker=position("9S 8S 7S JC 9C 8C 7C 9D 8D 8H","QS KC QC KD QD JD TD JH TH 9H","AS KS JS TS AC TC AD 7D AH 7H",2);
    check(optimized(lasker)==2&&card_value(lasker,0)>=1,"Lasker solver snapshot and documented catch");
    // Original two-world counterexample. Both layouts are individually safe,
    // but no common opening is safe in both. All 20 allocations are then
    // enumerated, with independently derived exact counts, not Monte Carlo.
    auto a=position("9S QH 7D","AH QC TC","8H 9D 9C",0);
    auto b=position("9S QH 7D","9D TC 9C","AH 8H QC",0);
    small(a,0);small(b,0);
    check(card_value(a,10)==0&&card_value(a,23)==2&&card_value(b,10)==3&&card_value(b,23)==0,"incompatible safe leads");
    Mask unknown=a.hand[1]|a.hand[2];check(unknown==(b.hand[1]|b.hand[2]),"public universe");
    int worlds=0,feasible=0;std::array<int,3> zero{},sum{},votes{};
    for(Mask m=unknown;;m=(m-1)&unknown){
        if(std::popcount(m)==3){
            Position p=a;p.hand[1]=m;p.hand[2]=unknown&~m;++worlds;
            int value=oracle(p.hand,p.leader,p.table,p.declarer);
            check(optimized(p)==value,"world oracle");feasible+=value==0;
            auto es=evaluate(p);check(es.size()==3,"root legal cards");
            for(unsigned i=0;i<3;++i){auto q=play(p,es[i].card);check(es[i].tricks==q.second+oracle(q.first.hand,q.first.leader,q.first.table,q.first.declarer),"root move oracle");zero[i]+=es[i].tricks==0;sum[i]+=es[i].tricks;votes[i]+=es[i].tricks==value;}
        }
        if(!m)break;
    }
    check(worlds==20&&feasible==18,"world count");
    check(zero==std::array<int,3>{0,12,12}&&sum==std::array<int,3>{48,20,16}&&votes==std::array<int,3>{0,14,12},"inexact concealed-world values");
    // Partial trick, where following suit is compulsory and a low card can escape.
    auto partial=play(exit,8).first;check(oracle(partial.hand,partial.leader,partial.table,partial.declarer)==optimized(partial),"partial trick oracle");
    using namespace misere_selection;
    check(rank_gaps(hand("7S 8S 9S"),~hand("7S 8S 9S"))==0,"solid bottom sequence");
    check(rank_gaps(hand("7S 9S JS"),~hand("7S 9S JS"))==3,"gapped sequence");
    for(unsigned seed=1;seed<=64;++seed){
        std::mt19937_64 one(seed),sixteen(seed),sixtyfour(seed);
        auto h1=select_holding(1,one),h16=select_holding(16,sixteen),h64=select_holding(64,sixtyfour);
        check(rank_gaps(h64,~h64)<=rank_gaps(h16,~h16)&&rank_gaps(h16,~h16)<=rank_gaps(h1,~h1),"nested pool ranking");
        std::mt19937_64 rng(seed);
        auto d=selected_deal(16,seed%3,(seed/3)%3,rng);
        check(std::popcount(d.prebid)==10&&std::popcount(d.talon)==2&&std::popcount(d.discard)==2,"deal cardinality");
        check(!(d.prebid&d.talon)&&!(d.discard&~(d.prebid|d.talon)),"private selection legality");
        auto twelve=d.prebid|d.talon;auto keep=d.position.hand[d.position.declarer];
        check(keep==(twelve&~d.discard),"discard identity");
        for(Mask x=twelve;x;x&=x-1)for(Mask y=x&(x-1);y;y&=y-1){
            Mask other=bit(std::countr_zero(x))|bit(std::countr_zero(y));
            check(rank_gaps(keep,~twelve)<=rank_gaps(twelve&~other,~twelve),"discard optimization");
        }
        check((d.position.hand[0]|d.position.hand[1]|d.position.hand[2]|d.discard)==~Mask{0},"deck conservation");
    }
    std::cout<<"Misere tactical fixtures and visible-hand selection passed\n";
}
