#include "competitive.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <map>
#include <numeric>
#include <random>
#include <set>
#include <stdexcept>
#include <vector>
using namespace pref;
namespace c=pref::competitive;
using Clock=std::chrono::steady_clock;
void check(bool x,const char* s){if(!x)throw std::runtime_error(s);}
constexpr Mask twelve=bit(1)|bit(2)|bit(3)|bit(8)|bit(10)|bit(12)|bit(16)|bit(18)|bit(20)|bit(24)|bit(26)|bit(28);
constexpr Mask sm(int s){return Mask{255}<<(8*s);}
const char* modes[]={"S","H","D","C","NT","M"};
std::string name(int id){return {"SHDC"[id/8],"AKQJT987"[id%8]};}
void show(Mask m){std::cout<<"[";bool first=true;for(;m;m&=m-1){if(!first)std::cout<<",";first=false;std::cout<<"\""<<name(std::countr_zero(m))<<"\"";}std::cout<<"]";}
struct Witness{int value=-1;Mask discard=0,west=0;};
Position pos(int mode,Mask discard,Mask west){
    Position p;p.hand={twelve&~discard,west,~(twelve|west)};p.trump=std::min(mode,no_trump);p.misere=mode==5;
    return p;
}
// Suit permutation and deletion of dead ranks preserve the exact trick game.
// Each key represents all allocations of the 20 missing cards, not just
// the sampled allocation. No reduction based on predicted playing strength.
std::array<unsigned,4> key(int mode,Mask discard){
    std::array<unsigned,4> k{};
    for(int s=0;s<4;++s){
        unsigned x=1;for(int r=0;r<8;++r){Mask b=bit(8*s+r);if(!(discard&b))x=(x<<1)|bool(twelve&b);}
        k[s]=x;
    }
    if(mode<4){std::swap(k[0],k[mode]);std::sort(k.begin()+1,k.end());}
    else std::sort(k.begin(),k.end());
    return k;
}
std::vector<Mask> reps(int mode){
    std::map<std::array<unsigned,4>,Mask> seen;
    for(Mask a=twelve;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1){
        Mask d=bit(std::countr_zero(a))|bit(std::countr_zero(b));seen.try_emplace(key(mode,d),d);
    }
    std::vector<Mask> r;for(auto [k,d]:seen)r.push_back(d);return r;
}
// Sound sufficient certificate that the defenders can force a misere trick
// in the first two tricks. It does NOT assert the converse. South must
// follow suit; the defender leader and partner can both play below every
// South card in a suit (or the partner may be void).
bool force_next(Mask south,Mask leader,Mask partner){
    for(int s=0;s<4;++s){
        Mask h=south&sm(s);if(!h)continue;
        int low=std::bit_width(h)-1;
        Mask below=sm(s)&(~Mask{0}<<low)&~bit(low);
        if((leader&below)&&(!(partner&sm(s))||(partner&below)))return true;
    }
    return false;
}
bool force_two(Mask south,Mask west,Mask east){
    for(Mask leads=south;leads;leads&=leads-1){
        int l=std::countr_zero(leads);Mask lm=bit(l),s=sm(l/8);
        Mask w=west&s,e=east&s;
        if(!w)w=west;if(!e)e=east;
        bool refuted=false;
        for(Mask wm=w;wm&&!refuted;wm&=wm-1){
            int a=std::countr_zero(wm);Mask ab=bit(a);
            for(Mask em=e;em&&!refuted;em&=em-1){
                int b=std::countr_zero(em);Mask bb=bit(b);
                int high=l,winner=0;
                if((ab&s)&&a<high){high=a;winner=1;}
                if((bb&s)&&b<high)winner=2;
                if(!winner){refuted=true;break;}
                Mask ww=west&~ab,ee=east&~bb,ss=south&~lm;
                refuted=winner==1?force_next(ss,ww,ee):force_next(ss,ee,ww);
            }
        }
        if(!refuted)return false;
    }
    return true;
}
void witness(int mode,const Witness& w){
    if(w.value<0)return;
    auto p=pos(mode,w.discard,w.west);validate(p);
    auto moves=evaluate_uncached(p);int v=mode==5?11:-1;
    for(auto m:moves)v=mode==5?std::min(v,m.tricks):std::max(v,m.tricks);
    check(v==w.value&&optimized(p)==v,"witness disagreement");
    std::cout<<"WITNESS {\"mode\":\""<<modes[mode]<<"\",\"tricks\":"<<v<<",\"discard\":";show(w.discard);
    std::cout<<",\"south\":";show(p.hand[0]);std::cout<<",\"west\":";show(p.hand[1]);std::cout<<",\"east\":";show(p.hand[2]);std::cout<<",\"opening\":[";
    bool first=true;for(auto m:moves){if(!first)std::cout<<",";first=false;std::cout<<"[\""<<name(m.card)<<"\","<<m.tricks<<"]";}
    std::cout<<"]}"<<std::endl;
}
// Illustrative marginal linear conversion; not a full-pulya closing engine.
// Pool points count twice under the assumed Leningrad conversion.
// Scores are in thirds of a whist, avoiding floating-point rounding.
int score3(const c::Ledger& l,int conv){
    int mult=conv==2?2:1;
    return 10*(mult*(2*l.pool[0]-l.pool[1]-l.pool[2])+l.mountain[1]+l.mountain[2]-2*l.mountain[0])
        +3*(l.whists[0][1]+l.whists[0][2]-l.whists[1][0]-l.whists[2][0]);
}
void ledger(const c::Ledger& l){
    std::cout<<"{\"pool\":["<<l.pool[0]<<","<<l.pool[1]<<","<<l.pool[2]<<"],\"mountain\":["<<l.mountain[0]<<","<<l.mountain[1]<<","<<l.mountain[2]<<"],\"whists\":[";
    for(int i=0;i<3;++i){if(i)std::cout<<",";std::cout<<"["<<l.whists[i][0]<<","<<l.whists[i][1]<<","<<l.whists[i][2]<<"]";}std::cout<<"]}";
}
int main(){
    check(std::popcount(twelve)==12,"pre-discard hand");
    std::vector<int> unknown;for(int i=0;i<32;++i)if(!(twelve&bit(i)))unknown.push_back(i);
    std::vector<Mask> worlds;
    for(unsigned m=0;m<(1u<<20);++m)if(std::popcount(m)==10){
        Mask w=0;for(unsigned z=m;z;z&=z-1)w|=bit(unknown[std::countr_zero(z)]);worlds.push_back(w);
    }
    check(worlds.size()==184756,"allocation count");
    std::mt19937_64 rng(2026120303);std::shuffle(worlds.begin(),worlds.end(),rng);
    std::array<Witness,6> best;std::array<bool,6> proved{};
    // First, constructive ordinary-contract search. Stop each denomination
    // when it reaches the analytical upper bound of nine guaranteed tricks.
    // 256 fixed-seed allocations per structural discard representative.
    for(int mode=0;mode<5;++mode){
        auto ds=reps(mode);unsigned tested=0;
        for(unsigned j=0;j<256&&best[mode].value<9;++j)for(Mask d:ds){
            auto p=pos(mode,d,worlds[j]);int v=optimized(p);++tested;
            check(v<=9,"nine-trick upper bound contradicted");
            if(v>best[mode].value)best[mode]={v,d,worlds[j]};
            if(v==9)break;
        }
        proved[mode]=best[mode].value==9;
        std::cout<<"SEARCH {\"mode\":\""<<modes[mode]<<"\",\"discard_classes\":"<<ds.size()<<",\"exact_solves_requested\":"<<tested<<",\"best\":"<<best[mode].value<<",\"bound\":9,\"proved\":"<<(proved[mode]?"true":"false")<<"}"<<std::endl;
        witness(mode,best[mode]);
    }
    // Misere: enumerate every allocation for each structural discard class
    // with the sound two-trick certificate. Exact-solve survivors only,
    // with a hard global budget. If exhausted, never claim impossibility.
    auto ds=reps(5);std::uint64_t scanned=0,refuted=0,survivors=0,solved=0,unresolved=0;
    constexpr unsigned max_exact=12000;
    for(Mask d:ds){
        for(Mask w:worlds){
            ++scanned;auto p=pos(5,d,w);
            if(force_two(p.hand[0],p.hand[1],p.hand[2])){++refuted;continue;}
            ++survivors;
            if(solved>=max_exact){++unresolved;continue;}
            int v=optimized(p);++solved;
            if(best[5].value<0||v<best[5].value)best[5]={v,d,w};
            if(v==0)break;
        }
        if(best[5].value==0)break;
    }
    proved[5]=best[5].value==0||(scanned==ds.size()*worlds.size()&&unresolved==0);
    std::cout<<"MISERE {\"discard_classes\":"<<ds.size()<<",\"scanned\":"<<scanned<<",\"two_trick_refutations\":"<<refuted<<",\"survivors\":"<<survivors<<",\"exact_solves_requested\":"<<solved<<",\"unresolved\":"<<unresolved<<",\"best_survivor\":"<<best[5].value<<",\"zero_possibility_decided\":"<<(proved[5]?"true":"false")<<"}"<<std::endl;
    witness(5,best[5]);
    // Ledger bounds by convention, contract and fixed whisting mask.
    // For ordinary games, a witness guarantees t >= v; the worst score
    // over all t >= v and all defensive splits is a valid lower bound.
    // A trick-minimizing defence can hold any layout to <=9 (or the proved
    // denomination bound); maximizing across all such splits gives a
    // conservative upper bound on the best guaranteed marginal score.
    // Both-pass awards excluded, as those bypass the cardplay problem.
    for(int conv=0;conv<3;++conv)for(int mode=0;mode<6;++mode){
        int lo=mode==5?0:6,hi=mode==5?0:10;
        for(int level=lo;level<=hi;++level){
            int bid=c::rank(level,mode);
            for(unsigned mask:mode==5?std::vector<unsigned>{0}:std::vector<unsigned>{2,4,6}){
                int upper=-1000000,lower=1000000;bool got=false;
                c::Ledger upperLedger,lowerLedger;int upperT=-1,upperW=-1,lowerT=-1,lowerW=-1;
                for(int t=0;t<=10;++t)for(int w=0;w<=10-t;++w){
                    auto l=c::settlement(0,bid,mask,{t,w,10-t-w},true,static_cast<c::Convention>(conv));
                    int score=score3(l,conv);
                    bool upperAllowed=mode==5?(!proved[5]||best[5].value==0||t>=1):(t<=9);
                    // In misere the constructive witness is a bound on the
                    // maximum number of tricks under hostile defence.
                    bool lowerAllowed=best[mode].value>=0&&(mode==5?t<=best[mode].value:t>=best[mode].value);
                    if(upperAllowed&&score>upper){upper=score;upperLedger=l;upperT=t;upperW=w;}
                    if(lowerAllowed&&score<lower){lower=score;lowerLedger=l;lowerT=t;lowerW=w;got=true;}
                }
                std::cout<<"SCORE {\"convention\":"<<conv<<",\"mode\":\""<<modes[mode]<<"\",\"level\":"<<level<<",\"whist_mask\":"<<mask
                    <<",\"upper_thirds\":"<<upper<<",\"upper_t\":"<<upperT<<",\"upper_west\":"<<upperW<<",\"upper_ledger\":";ledger(upperLedger);
                std::cout<<",\"lower_thirds\":";
                if(got){std::cout<<lower<<",\"lower_t\":"<<lowerT<<",\"lower_west\":"<<lowerW<<",\"lower_ledger\":";ledger(lowerLedger);}
                else std::cout<<"null";
                std::cout<<"}"<<std::endl;
            }
        }
    }
}
