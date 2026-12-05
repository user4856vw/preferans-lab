// Research only: pre-auction pickup opportunity census, historical clean
// bonus sensitivity, and relaxed isolated-suit misere catching.
#include "hybrid_suit.hpp"
#include <iostream>
#include <iomanip>
#include <numeric>
#include <set>
#include <limits>
#include <cmath>
#include <chrono>
using namespace pref;
namespace c=pref::competitive;
namespace h=c::hybrid;
void verify(bool x,const char* s){if(!x)throw std::runtime_error(s);}
constexpr std::uint64_t population=184756;
std::uint64_t binom(unsigned n,unsigned k){if(k>n)return 0;std::uint64_t v=1;for(unsigned i=1;i<=k;++i)v=v*(n-i+1)/i;return v;}
unsigned mask(std::string_view s){unsigned m=0;for(char ch:s){auto i=std::string_view("AKQJT987").find(ch);verify(i<8,"rank");m|=1u<<i;}return m;}
Mask hand(std::array<std::string_view,4> suits){Mask m=0;for(unsigned i=0;i<4;++i)m|=Mask(mask(suits[i]))<<(8*i);verify(std::popcount(m)==10,"hand length");return m;}
c::Auction auction(int lead){c::Auction a(lead);while(a.turn!=0)a.say(c::pass);a.say(0);while(!a.finished)a.say(c::pass);return a;}
void pickup(){
    // Book p49 example 1 (S,H,D,C engine order), plus three fixed random
    // own hands, not filtered on outcome. All 231 unordered pairs each.
    std::array<Mask,4> hands{hand({"AJ","AK","KJT9","QT"}),0,0,0};
    std::mt19937_64 rng(202612050901ULL);
    for(int i=1;i<4;++i)hands[i]=pref::misere_selection::candidate(rng);
    h::SuitTables tables;
    for(unsigned id=0;id<hands.size();++id){
        Mask own=hands[id],unseen=~own;auto au=auction(id%3);
        std::array<double,3> sum{},lo{},hi{};lo.fill(1e9);hi.fill(-1e9);
        std::array<std::array<unsigned,11>,3> level_counts{};
        unsigned index=0,keys=0;
        for(Mask a=unseen;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1){
            Mask talon=bit(std::countr_zero(a))|bit(std::countr_zero(b)),twelve=own|talon;
            std::set<Mask> ds;
            for(Mask x=twelve;x;x&=x-1)for(Mask y=x&(x-1);y;y&=y-1)ds.insert(c::canonical_discard(twelve,bit(std::countr_zero(x))|bit(std::countr_zero(y))));
            std::array<c::ContractOrder,3> best{};
            std::array<std::int64_t,3> value;value.fill(std::numeric_limits<std::int64_t>::min());
            c::ContractOrderView v{twelve,au,c::Convention::Sochi};
            for(auto d:ds)for(int mode=0;mode<5;++mode){
                auto hist=h::histogram(tables,v,{c::rank(6,mode),d});
                verify(std::accumulate(hist.begin(),hist.end(),std::uint64_t(0))==population,"pickup histogram mass");++keys;
                for(int l=6;l<=10;++l)for(int co=0;co<3;++co){
                    int bid=c::rank(l,mode);auto val=h::surrogate_score(hist,bid,static_cast<c::Convention>(co));
                    if(val>value[co]){value[co]=val;best[co]={bid,d};}
                }
            }
            for(int co=0;co<3;++co){
                double ev=double(value[co])/(3*population);
                sum[co]+=ev;lo[co]=std::min(lo[co],ev);hi[co]=std::max(hi[co],ev);++level_counts[co][c::level(best[co].bid)];
                std::cout<<"PICKUP hand="<<id<<" index="<<index<<" co="<<co<<" own="<<own<<" talon="<<talon<<" bid="<<best[co].bid<<" discard="<<best[co].discard<<" proxy_ev="<<ev<<"\n";
            }
            // Two predeclared indices per hand; independent DD evaluation
            // against frozen rev3. No claim that proxy alone is fit to bid.
            if(index==37||index==193){
                v.convention=static_cast<c::Convention>(id%3);
                auto ref=c::search_order_revision3(v,{32,512,.05,4,128,512,2048},202612050902ULL+id*231+index);
                auto p=c::paired_scores(v,best[id%3],ref.chosen,512,202612050903ULL+id*231+index);
                std::cout<<"PICKUP_DD hand="<<id<<" index="<<index<<" co="<<id%3<<" proxy="<<best[id%3].bid<<" rev3="<<ref.chosen.bid<<" mean3="<<p.mean<<" down="<<p.negative<<" min3="<<p.minimum<<" n="<<p.n<<"\n";
            }
            ++index;
        }
        verify(index==231,"pickup count");
        for(int co=0;co<3;++co){
            std::cout<<"PICKUP_SUMMARY hand="<<id<<" co="<<co<<" lead="<<id%3<<" pairs="<<index<<" keys="<<keys<<" mean_proxy="<<sum[co]/index<<" min="<<lo[co]<<" max="<<hi[co];
            for(int l=6;l<=10;++l)std::cout<<" level"<<l<<"="<<level_counts[co][l];std::cout<<"\n";
        }
    }
}
// Exact minimax of an explicitly relaxed game. Defender coalition can
// choose which defender leads before each suit trick, and may remove
// one defender card before a trick (an idealized off-suit discard).
// Declarer follows and tries to avoid every trick. No actual whole-hand
// entries or shedding feasibility are inferred. If a declarer wins, catch.
struct Catch {
    std::map<std::tuple<unsigned,unsigned,unsigned,int>,bool> memo;
    bool solve(std::array<unsigned,3> m,int shed){
        if(!m[0]||!(m[1]|m[2]))return false;
        auto key=std::tuple{m[0],m[1],m[2],shed};auto it=memo.find(key);if(it!=memo.end())return it->second;
        bool v=false;
        for(int lead=1;lead<=2&&!v;++lead)if(m[lead])v=round(m,lead,0,8,-1,shed);
        if(shed&&!v)for(int a=1;a<=2&&!v;++a)for(unsigned k=m[a];k&&!v;k&=k-1){auto n=m;n[a]^=k&-k;v=solve(n,0);}
        memo.emplace(key,v);return v;
    }
    bool round(std::array<unsigned,3> m,int lead,int step,int top,int win,int shed){
        if(step==3)return win==0||solve(m,shed);
        int a=(lead+step)%3;if(!m[a])return round(m,lead,step+1,top,win,shed);
        for(unsigned k=m[a];k;k&=k-1){
            int r=std::countr_zero(k);auto n=m;n[a]^=1u<<r;
            bool v=round(n,lead,step+1,std::min(top,r),r<top?a:win,shed);
            if(a==0&&!v)return false;if(a!=0&&v)return true;
        }
        return a==0;
    }
};
void misere(){
    // Tables 7/8 pp52-56. "-" represented by -1, not zero.
    // 15 distinct holdings; table 8 contains 11. All disjoint dead masks,
    // including alternative discard identities, reported separately.
    struct Row{const char* own;std::array<double,3> no,one;};
    const Row rows[]={
      {"8",{.3,1.08,2.8},{4.9,11.9,24.5}},
      {"9",{53,54,56.2},{56.8,62.7,64.3}},
      {"89",{11.9,25,47},{40.9,66.8,88.8}},
      {"7T",{3,9,21},{24.7,46,73.6}},
      {"7J",{20,50,67},{55.8,84.3,100}},
      {"7TJ",{45.8,45.8,47.4},{66.7,45.8,47.4}},
      {"79Q",{21.8,27.2,21},{21.8,39.6,21}},
      {"79QK",{18.6,21,0},{31,21,0}},
      {"79JA",{8.6,0,0},{-1,-1,-1}},
      {"7TJQ",{43.6,47.4,47.4},{73,73.7,47.4}},
      {"79KA",{58.2,21,0},{-1,-1,-1}},
      {"7TJQK",{47.4,47.4,0},{73.7,47.4,0}},
      {"79QKA",{21,0,0},{-1,-1,-1}},
      {"7TJQKA",{47.4,0,0},{-1,-1,-1}},
      {"7Q",{79.4,86,100},{98.4,100,100}}};
    Catch model;unsigned configs=0;
    for(auto row:rows){unsigned own=mask(row.own),free=255u^own;
        for(unsigned d=0;d<=2;++d){
            double lo[2]={101,101},hi[2]={-1,-1},nearest[2]={101,101};unsigned n=0;
            for(unsigned dead=free;;dead=(dead-1)&free){
                if(std::popcount(dead)==d){
                    unsigned u=free^dead,k=std::popcount(u);std::uint64_t mass=0,catchmass[2]={};
                    for(unsigned a=u;;a=(a-1)&u){
                        auto w=binom(20-k,10-std::popcount(a));mass+=w;
                        bool no=model.solve({own,a,u^a},0),one=model.solve({own,a,u^a},1);
                        verify(!no||one,"shedding monotonicity");
                        catchmass[0]+=no*w;catchmass[1]+=one*w;if(!a)break;
                    }
                    verify(mass==population,"misere mass");++n;++configs;
                    std::cout<<"MISERE own="<<row.own<<" dead="<<dead<<" d="<<d;
                    for(int s=0;s<2;++s){
                        double p=100.0*catchmass[s]/mass,printed=s?row.one[d]:row.no[d];
                        lo[s]=std::min(lo[s],p);hi[s]=std::max(hi[s],p);if(printed>=0)nearest[s]=std::min(nearest[s],std::abs(p-printed));
                        std::cout<<" p"<<s<<"="<<p;
                    }std::cout<<"\n";
                }
                if(!dead)break;
            }
            if(n)std::cout<<"MISERE_SUMMARY own="<<row.own<<" d="<<d<<" masks="<<n<<" book0="<<row.no[d]<<" min0="<<lo[0]<<" max0="<<hi[0]<<" nearest0="<<nearest[0]<<" book1="<<row.one[d]<<" min1="<<lo[1]<<" max1="<<hi[1]<<" nearest1="<<nearest[1]<<"\n";
        }
    }
    std::cout<<"MISERE_TOTAL masks="<<configs<<" memo="<<model.memo.size()<<"\n";
}
void clean(){
    unsigned n=0;
    for(unsigned streak=0;streak<3;++streak)for(int x=0;x<=10;++x)for(int y=0;y<=10-x;++y){
        c::Raspas r;r.convention=c::Convention::Leningrad;r.tricks={x,y,10-x-y};
        int price=2*(streak+1);auto current=c::raspas_settlement(r,streak,{100,100,100});
        c::Ledger historical;
        for(int i=0;i<3;++i)historical.mountain[i]=r.tricks[i]?price*r.tricks[i]:-2*price;
        int delta[3]={};for(int i=0;i<3;++i){
            int a=(i+1)%3,b=(i+2)%3;
            delta[i]=10*((historical.mountain[a]-current.mountain[a])+(historical.mountain[b]-current.mountain[b])-2*(historical.mountain[i]-current.mountain[i]));
        }
        verify(delta[0]+delta[1]+delta[2]==0,"clean bonus not zero sum");++n;
        std::cout<<"CLEAN streak="<<streak<<" tricks="<<x<<","<<y<<","<<10-x-y<<" delta3="<<delta[0]<<","<<delta[1]<<","<<delta[2]<<"\n";
    }std::cout<<"CLEAN_TOTAL cases="<<n<<"\n";
}
int main(int argc,char** argv){
    verify(argc==2,"mode");std::cout<<std::fixed<<std::setprecision(8);
    std::string mode=argv[1];if(mode=="pickup")pickup();else if(mode=="misere"){misere();clean();}else throw std::invalid_argument("mode");
    std::cout<<"ERIK_EXTENDED_PASS\n";
}
