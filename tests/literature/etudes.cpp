#include "engine.hpp"
#include "packed_endgame.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
using namespace pref;
using Clock=std::chrono::steady_clock;
struct Fixture {
    int id,trump,dec,leader;bool misere;
    std::array<const char*,3> hands;
    std::vector<int> expected;
};
// Seat order W,E,S except 002: W,N,E (clockwise).
// Expected values are future declarer tricks in ascending card-ID order.
// Transcribed from the individual photographs on preferans.de.
const Fixture fixtures[]={
    {1,1,2,0,false,{"ST S8 D9 C8 C7 HK HJ","SA S7 DA D8 D7 HA H9","SK SQ DK DQ CA HQ HT"},{1,1,1,2,1,0,0}},
    {2,4,1,0,true,{"SJ S7 DA DQ DJ DT CK C7 HA HJ","S8 D9 D8 D7 C9 C8 HT H9 H8 H7","SA ST S9 DK CA CQ CJ CT HK HQ"},{0,0,0,0,2,2,2,2,2,0}},
    {3,3,2,2,false,{"SA SK SJ ST S9 DK D8 HJ H9 H7","SQ DJ DT D9 CA CJ CT HK HT H8","DA DQ D7 CK CQ C9 C8 C7 HA HQ"},{6,6,6,5,6,7,7,6,6,6}},
    {4,4,1,0,true,{"ST S9 DA DQ D8 CT C9 HA HQ H8","S8 S7 DJ DT D7 C8 C7 HJ HT H7","SA SK SQ SJ DK D9 CQ CJ HK H9"},{0,0,0,0,0,0,0,0,0,0}}
};
int card(std::string s){
    auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);
    if(s.size()!=2||a>=4||b>=8)throw std::runtime_error("invalid fixture card");
    return int(8*a+b);
}
std::string name(int c){return {"SHDC"[c/8],"AKQJT987"[c%8]};}
Position make(const Fixture& f){
    Position p;p.trump=f.trump;p.misere=f.misere;p.declarer=f.dec;p.leader=f.leader;
    for(int i=0;i<3;++i){std::istringstream in(f.hands[i]);std::string c;
        while(in>>c){auto b=bit(card(c));if(p.hand[i]&b)throw std::runtime_error("duplicate fixture card");p.hand[i]|=b;}}
    validate(p);return p;
}
void verify(const Fixture& f,const std::vector<Move>& a,const std::vector<Move>& b){
    if(a.size()!=f.expected.size()||a.size()!=b.size())throw std::runtime_error("move count mismatch");
    for(unsigned j=0;j<a.size();++j)if(a[j].card!=b[j].card||a[j].tricks!=b[j].tricks||a[j].tricks!=f.expected[j])
        throw std::runtime_error("etude "+std::to_string(f.id)+" move "+name(a[j].card)+" evaluation mismatch");
}
int main(int argc,char** argv){try{
    load_endgames_from_environment();
    for(const auto& f:fixtures){
        auto p=make(f);auto ref=evaluate_uncached(p);auto a=evaluate(p);verify(f,a,ref);
        if(f.id==1)for(auto m:ref){auto [q,g]=play(p,m.card);if(exhaustive(q)+g!=m.tricks)throw std::runtime_error("independent exhaustive mismatch");}
        std::cout<<"etude="<<f.id<<" independent_exhaustive="<<(f.id==1?"yes":"no");
        for(auto m:a)std::cout<<" "<<name(m.card)<<"="<<m.tricks;
        std::cout<<"\n";
        if(argc>1){
            std::vector<double> times;
            for(int i=0;i<101;++i){
                // Reset previous context using the same full position with
                // a different objective; no warm root-cache hits in timing.
                auto reset=p;reset.misere=!p.misere;reset.trump=reset.misere?4:0;
                optimized_uncached(reset);reset_solver_metrics(true);
                auto start=Clock::now();auto v=evaluate(p);
                times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
                verify(f,v,ref);
            }
            std::sort(times.begin(),times.end());
            std::cout<<"etude="<<f.id<<" n=101 median_ms="<<times[50]<<" p95_ms="<<times[95]<<" max_ms="<<times.back()<<"\n";
        }
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
