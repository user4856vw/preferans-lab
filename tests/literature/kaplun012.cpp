#include "competitive.hpp"
#include "packed_endgame.hpp"
#include "training.hpp"
#include <iostream>
#include <sstream>
#include <numeric>
#include <set>
#include <algorithm>
using namespace pref;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(std::string s){check(s.size()==2,"bad card");auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"bad card");return int(a*8+b);}
std::vector<int> seq(const char* s){std::istringstream in(s);std::vector<int> v;for(std::string c;in>>c;)v.push_back(card(c));return v;}
Mask hand(const char* s){Mask h=0;for(int c:seq(s)){check(!(h&bit(c)),"duplicate");h|=bit(c);}return h;}
Position root(){Position p;p.trump=2;p.declarer=0;p.leader=0;
    p.hand={hand("SA C9 CT CQ CK D8 DJ DQ DK DT"),hand("S7 SQ SK C8 CJ CA H7 H9 HJ D9"),hand("S8 S9 SJ C7 D7 H8 HT HQ HA DA")};
    validate(p);check(~(p.hand[0]|p.hand[1]|p.hand[2])==hand("ST HK"),"discard");return p;}
const auto prefix=seq("DT D9 DA C7 CK CA SK S8 SA DK H7 D7 DQ");
using Values=std::array<int,6>;
Values values(const Position& p,bool differential=false){
    const auto a=evaluate(p);check(a.size()==6,"six discards");Values v{};const auto cards=seq("SQ S7 HJ H9 CJ C8");
    auto b=differential?evaluate_uncached(p):a;
    for(unsigned i=0;i<6;++i){check(a[i].card==cards[i]&&b[i].card==a[i].card&&b[i].tricks==a[i].tricks,"candidate order or differential");
        v[i]=2+a[i].tricks;}
    return v;
}
int main(int argc,char** argv){try{
    load_endgames_from_environment();auto p=root();auto r=table_replay(p,0,prefix);
    check(r.p.next()==1&&r.tricks==std::array<int,3>{2,1,1}&&r.p.table==seq("DQ"),"critical prefix");
    check(legal(r.p)==hand("SQ S7 HJ H9 CJ C8"),"legal discards");
    check(values(r.p,true)==Values{7,7,7,7,8,8},"actual discard values");
    auto recorded=prefix;for(int c:seq("C8 H8 CQ CJ HT"))recorded.push_back(c);
    auto last=table_replay(p,0,recorded);check(last.tricks==std::array<int,3>{4,1,1}&&last.p.next()==0,"six recorded tricks");
    check(optimized(last.p)==4,"agreed remaining tricks");
    auto x=table_information(r,hand("ST HK"),false);PreparedSampler sampler(x);
    check(x.observer==1&&x.remaining==std::array<int,3>{5,6,6},"information boundary");
    check(x.forbidden[1]==hand("DA DK DQ DJ DT D9 D8 D7")&&!x.forbidden[0]&&!x.forbidden[2],"public void");
    check(sampler.world_count()==36036,"closed support");
    auto witness=p;
    witness.hand[0]=hand("SA ST S9 CK CT C9 DK DQ DT D8");
    witness.hand[2]=hand("S8 C7 DA DJ D7 HA HK HQ HT H8");
    validate(witness);auto w=table_replay(witness,0,prefix);
    check(w.tricks==r.tricks&&w.p.hand[1]==r.p.hand[1]&&w.p.table==r.p.table,"witness legal public history");
    auto y=table_information(w,~(witness.hand[0]|witness.hand[1]|witness.hand[2]),false);
    check(y.own==x.own&&y.unseen==x.unseen&&y.forbidden==x.forbidden&&y.remaining==x.remaining,"witness indistinguishable");
    check(values(w.p,true)==Values{7,5,6,6,7,5},"counterexample values");
    // Score the extra defensive trick if it accrues to second hand;
    // actual final result 8/1/1 vs a legal value-7 continuation 7/2/1.
    // These are ledger comparisons, not a reconstruction of pool closure.
    for(auto c:{competitive::Convention::Sochi,competitive::Convention::Rostov,competitive::Convention::Leningrad}){
        auto a=competitive::settlement(0,competitive::rank(7,2),6,{8,1,1},true,c);
        auto b=competitive::settlement(0,competitive::rank(7,2),6,{7,2,1},true,c);
        check(a.pool==b.pool&&a.mountain==b.mountain,"equal contract-made ledger");
        check(b.whists[1][0]-a.whists[1][0]==(competitive::leningrad(c)?8:4),"extra whist receipt");
    }
    std::cout<<"AK012 actual values, historical prefix, indistinguishable counterexample and 36036-world support passed\n";
    if(argc>1){
        std::array<std::array<unsigned,11>,6> hist{};
        std::array<unsigned,6> votes{};
        unsigned hc[3]={},hn[3]={},made_hc[3]={},made_hn[3]={},made=0;
        unsigned fixed[6][6][3]={};unsigned strict_club=0,made_strict_club=0,all_made=0;
        bool witness_printed=false,made_printed=false;
        auto classify=[](int a,int b){return a<b?0:a==b?1:2;};
        auto show=[&](const char* label,const Position& p,const Values& v){std::cout<<label<<" masks="<<p.hand[0]<<","<<p.hand[1]<<","<<p.hand[2]<<" values=";for(int x:v)std::cout<<x<<",";std::cout<<"\n";};
        std::set<std::array<Mask,3>> support;
        for(std::uint64_t i=0;i<sampler.world_count();++i){
            auto p=sampler.at(i);check(support.insert(p.hand).second,"duplicate");
            auto v=values(p);int h=std::min(v[2],v[3]),c=std::min(v[4],v[5]),s=std::min(v[0],v[1]),n=std::min(h,s),best=std::min(c,n);
            ++hc[classify(h,c)];++hn[classify(n,c)];strict_club+=c<n;
            if(best>=7){++all_made;++made_hc[classify(h,c)];++made_hn[classify(n,c)];made_strict_club+=c<n;
                if(c<h&&!made_printed){show("made_heart_counterexample",p,v);made_printed=true;}}
            if(c<n&&!witness_printed){show("strict_club_counterexample",p,v);witness_printed=true;}
            for(unsigned j=0;j<6;++j){++hist[j][v[j]];votes[j]+=v[j]==best;
                for(unsigned k=0;k<6;++k)++fixed[j][k][classify(v[j],v[k])];}
        }
        check(support.size()==36036&&support.count(r.p.hand)==1&&support.count(w.p.hand)==1,"support membership");
        unsigned independent=0;
        for(Mask a=x.unseen;;a=(a-1)&x.unseen){if(std::popcount(a)==5){Mask rest=x.unseen^a;
            for(Mask b=rest;;b=(b-1)&rest){if(std::popcount(b)==6){check(support.count({a,x.own,b})==1,"independent allocation absent");++independent;}if(!b)break;}}
            if(!a)break;}
        check(independent==36036,"independent support count");
        auto print3=[](const char* label,const unsigned* a){std::cout<<label<<" better/tie/worse="<<a[0]<<"/"<<a[1]<<"/"<<a[2]<<"\n";};
        print3("best heart vs best club",hc);print3("best nonclub vs best club",hn);
        std::cout<<"all moves contract made worlds="<<all_made<<" strict club best="<<strict_club<<" strict club best within made="<<made_strict_club<<"\n";
        print3("made-only best heart vs club",made_hc);print3("made-only best nonclub vs club",made_hn);
        auto cards=seq("SQ S7 HJ H9 CJ C8");
        for(unsigned j=0;j<6;++j){unsigned sum=0;for(unsigned t=0;t<=10;++t)sum+=t*hist[j][t];
            std::cout<<"card="<<cards[j]<<" mean="<<double(sum)/36036<<" votes="<<votes[j]<<" hist=";
            for(unsigned t=0;t<=10;++t)if(hist[j][t])std::cout<<t<<":"<<hist[j][t]<<";";std::cout<<"\n";
            for(unsigned k=0;k<6;++k)if(j!=k){std::cout<<"pair="<<cards[j]<<"/"<<cards[k]<<" ";print3("",fixed[j][k]);}}
        // 128 common seeds across mobile budgets; no hidden deal information.
        std::mt19937_64 rng(2026120112);std::array<std::uint64_t,128> seeds{};for(auto& s:seeds)s=rng();
        for(unsigned budget:{8u,32u,128u}){std::array<unsigned,4> count{};unsigned ties=0;
            for(auto seed:seeds){auto a=world_estimates(x,budget,seed,2,true);int c=select_move(x,a.estimates,DecisionPolicy::Vote,2);++count[c/8];unsigned top=0,n=0;for(auto m:a.estimates)top=std::max(top,m.votes);for(auto m:a.estimates)n+=m.votes==top;ties+=n>1;}
            std::cout<<"budget="<<budget<<" spade="<<count[0]<<" heart="<<count[1]<<" club="<<count[3]<<" ties="<<ties<<" / "<<seeds.size()<<"\n";}
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
