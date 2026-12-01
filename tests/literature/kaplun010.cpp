#include "table_game.hpp"
#include "training.hpp"
#include "packed_endgame.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <map>
#include <set>
#include <iostream>
#include <sstream>
using namespace pref;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(std::string s){check(s.size()==2,"bad card");auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);check(a<4&&b<8,"bad card");return int(a*8+b);}
std::vector<int> seq(const char* s){std::istringstream in(s);std::vector<int> v;for(std::string c;in>>c;)v.push_back(card(c));return v;}
Mask hand(const char* s){Mask h=0;for(int c:seq(s)){check(!(h&bit(c)),"duplicate");h|=bit(c);}return h;}
Position root(){Position p;p.trump=3;p.declarer=2;p.leader=0;
    p.hand={hand("S8 S9 SQ C9 CJ CK DJ DQ DA H7"),hand("ST SJ C7 D8 D9 DT HQ HK HA D7"),hand("SK SA CT CQ CA H8 H9 HT HJ C8")};
    validate(p);check(~(p.hand[0]|p.hand[1]|p.hand[2])==hand("DK S7"),"discard");return p;}
using Shape=std::array<int,4>;
Shape shape(Mask h){Shape s{};for(int i=0;i<4;++i)s[i]=std::popcount(h&(Mask{255}<<(8*i)));return s;}
int main(int argc,char** argv){try{
    load_endgames_from_environment();
    const auto p=root();auto prefix=seq("DA D7 C8 HJ H7 HQ C7 CA C9 HT CJ HK CK");
    auto r=table_replay(p,0,prefix);check(r.p.next()==1&&r.tricks==std::array<int,3>{1,1,2}&&r.p.table==seq("CK"),"critical prefix");
    check(legal(r.p)==hand("SJ ST HA DT D9 D8"),"six legal discards");
    auto recorded=prefix;for(int c:seq("D9 CT"))recorded.push_back(c);auto end=table_replay(p,0,recorded);
    check(end.tricks==std::array<int,3>{2,1,2}&&end.p.next()==0,"five recorded tricks");
    auto moves=evaluate(r.p),ref=evaluate_uncached(r.p);check(moves.size()==6&&ref.size()==6,"candidate count");
    for(unsigned i=0;i<moves.size();++i){auto m=moves[i];check(m.card==ref[i].card&&m.tricks==ref[i].tricks,"solver mismatch");check(2+m.tricks==(m.card==card("HA")?7:5),"discard minimax value");}
    unsigned continuations=0;
    // Both declarer trump choices, both diamond leads and every legal
    // second-hand follow. Test exploitation conditional on the later
    // heart lead; never assert that four tricks can be forced at trick five.
    for(int discard:seq("SJ ST DT D9 D8")){
        auto q=play(r.p,discard).first;
        for(int trump:seq("CQ CT")){
            auto a=play(q,trump).first;
            for(int diamond:seq("DQ DJ")){
                auto b=play(a,diamond).first;
                for(Mask m=legal(b);m;m&=m-1){
                    auto c=play(b,std::countr_zero(m)).first;check(std::has_single_bit(legal(c)),"last trump");
                    auto [d,g]=play(c,std::countr_zero(legal(c)));check(g==1&&d.next()==2&&d.table.empty(),"sixth trick ruff");
                    auto v=evaluate(d);check(v.size()==4,"four leads");
                    for(auto x:v)check(3+x.tricks==((discard/8==0&&x.card/8==1)?4:5),"conditional opportunity");
                    ++continuations;
                }
            }
        }
    }
    check(continuations==48,"continuation count");
    auto x=table_information(r,hand("DK S7"),false);PreparedSampler sampler(x);
    check(x.observer==1&&x.remaining==std::array<int,3>{5,6,6},"information boundary");
    check(x.forbidden[0]==hand("HA HK HQ HJ HT H9 H8 H7")&&x.forbidden[2]==hand("DA DK DQ DJ DT D9 D8 D7")&&!x.forbidden[1],"hard void evidence");
    check(sampler.world_count()==2170,"support count");
    // Separate independent enumeration of first and third hands; restore
    // their played cards and check the shape, not a guessed auction prior.
    std::set<std::array<Mask,3>> expected,actual;
    std::map<Shape,unsigned> shapes;
    const auto played=hand("C8 HJ CA HT");
    for(Mask a=x.unseen;;a=(a-1)&x.unseen){
        if(std::popcount(a)==5&&!(a&x.forbidden[0])){
            Mask rest=x.unseen^a;
            for(Mask b=rest;;b=(b-1)&rest){
                if(std::popcount(b)==6&&!(b&x.forbidden[2])){
                    expected.insert({a,x.own,b});++shapes[shape(b|played)];
                }
                if(!b)break;
            }
        }
        if(!a)break;
    }
    for(unsigned i=0;i<sampler.world_count();++i)check(actual.insert(sampler.at(i).hand).second,"duplicate world");
    check(actual==expected&&actual.count(r.p.hand)==1,"support mismatch");
    check(shapes.size()==9&&shapes[Shape{2,4,0,4}]==315&&shapes[Shape{3,4,0,3}]==840,"shape support");
    std::cout<<"AK010 six discards, "<<continuations<<" conditional diamond branches, 2170 closed worlds, 315 actual-shape worlds passed\n";
    if(argc>1){
        // Exact unconditional and shape-conditioned sensitivity: both
        // evaluated over the same universe, no hard filtering in production.
        std::array<std::array<unsigned,11>,32> hist{},cond{};
        for(unsigned i=0;i<sampler.world_count();++i){
            auto w=sampler.at(i);bool match=shape(w.hand[2]|played)==Shape{2,4,0,4};
            for(auto m:evaluate(w)){++hist[m.card][2+m.tricks];if(match)++cond[m.card][2+m.tricks];}
        }
        auto z=world_estimates(x,2170,2026120110,2,true);check(z.exact&&z.worlds==2170,"exact estimator metadata");
        for(auto m:z.estimates){
            check(m.histogram==hist[m.card],"production histogram");
            auto print=[&](const auto& h,unsigned n){unsigned sum=0;for(unsigned i=0;i<h.size();++i)sum+=i*h[i];std::cout<<" mean="<<double(sum)/n<<" down="<<std::accumulate(h.begin(),h.begin()+6,0u)<<" / "<<n<<" hist=";for(unsigned i=0;i<h.size();++i)if(h[i])std::cout<<i<<":"<<h[i]<<";";};
            std::cout<<"card="<<m.card<<" uniform votes="<<m.votes;print(hist[m.card],2170);std::cout<<" conditioned";print(cond[m.card],315);std::cout<<"\n";
        }
        std::mt19937_64 rng(2026120110);std::vector<std::uint64_t> seeds(128);for(auto& s:seeds)s=rng();
        for(unsigned budget:{8u,32u,128u}){unsigned spades=0,ties=0;
            for(auto seed:seeds){auto w=world_estimates(x,budget,seed,2,true);int c=select_move(x,w.estimates,DecisionPolicy::Vote,2);spades+=c/8==0;
                unsigned best=0,n=0;for(auto m:w.estimates)best=std::max(best,m.votes);for(auto m:w.estimates)n+=m.votes==best;ties+=n>1;}
            std::cout<<"budget="<<budget<<" seeds="<<seeds.size()<<" spade_vote="<<spades<<" top_ties="<<ties<<"\n";
        }
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
