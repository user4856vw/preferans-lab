#include "training.hpp"
#include "packed_endgame.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
using namespace pref;
using Clock=std::chrono::steady_clock;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(const char* x){return int(8*std::string("SHDC").find(x[0])+std::string("AKQJT987").find(x[1]));}
std::string name(int c){return {"SHDC"[c/8],"AKQJT987"[c%8]};}
struct State {
    Position p;int taken=0;
    void go(const char* c){auto [q,g]=play(p,card(c));p=q;taken+=g;}
    void sequence(std::initializer_list<const char*> a){for(auto c:a)go(c);}
    void verify(std::initializer_list<int> values)const{
        auto a=evaluate(p),b=evaluate_uncached(p);check(a.size()==values.size()&&a.size()==b.size(),"move count");
        unsigned i=0;for(int v:values){check(a[i].card==b[i].card&&a[i].tricks==b[i].tricks,"differential mismatch");
            check(taken+a[i].tricks==v,"gambit expectation mismatch");++i;}
    }
};
State root(){
    State s;s.p.trump=2;s.p.declarer=2;s.p.leader=1;
    for(auto c:{"SA","SQ","DJ","D9","CA","CJ","C8","HA","H9","H7"})s.p.hand[0]|=bit(card(c));
    for(auto c:{"SJ","S9","S8","S7","DK","D7","CT","C7","HQ","H8"})s.p.hand[1]|=bit(card(c));
    for(auto c:{"DA","DQ","DT","D8","CK","CQ","C9","HK","HJ","HT"})s.p.hand[2]|=bit(card(c));
    validate(s.p);return s;
}
int main(int argc,char** argv){try{
    load_endgames_from_environment();
    auto s=root();s.go("S7");s.verify({5,5,6,5});
    auto bad=s;bad.sequence({"D8","SQ","CK","C8","C7","C9","CA","CT","SA","S8","DQ","DA"});
    bad.verify({5,6}); // West must unblock DJ instead of D9.
    auto good=s;good.sequence({"DT","SQ","CK","C8","C7","C9","CA","CT","SA","S8","DQ"});
    good.verify({4,4,4,6,4,5});
    // Actually play the successful line and check the final score.
    good.sequence({"DA","DJ","DK","CQ","CJ","D7","SJ","D8","D9","HA","HQ","HK","H9","H8","HJ","HT","H7","S9"});
    check(good.taken==6&&!legal(good.p),"winning line");
    std::cout<<"Gambit: unique DT ruff, DJ unblock and full six-trick line verified\n";
    if(argc==1)return 0;
    std::vector<double> times;
    for(int i=0;i<101;++i){
        auto reset=s.p;reset.trump=4;
        // A non-trump context reset must be valid; use complete starting deal.
        reset=root().p;reset.trump=4;optimized_uncached(reset);reset_solver_metrics(true);
        auto t=Clock::now();auto v=evaluate(s.p);times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-t).count());
        check(v.size()==4&&v[2].tricks==6,"timed result");
    }
    std::sort(times.begin(),times.end());std::cout<<"median_ms="<<times[50]<<" p95_ms="<<times[95]<<" max_ms="<<times.back()<<"\n";
    InformationSet x;x.trump=2;x.leader=1;x.observer=x.declarer=2;x.remaining={10,9,10};
    x.own=s.p.hand[2];x.table=s.p.table;x.unseen=~(x.own|bit(card("SK"))|bit(card("ST"))|bit(card("S7")));
    check(PreparedSampler(x).world_count()==92378,"wrong feasible support");
    for(unsigned n:{8,32,128,512}){
        for(unsigned i=0;i<4;++i){
            auto t=Clock::now();auto v=training_estimates(x,n,2026120100+i,0);
            std::cout<<"samples="<<n<<" seed="<<2026120100+i<<" vote="<<name(select_move(x,v,DecisionPolicy::Vote,0))
              <<" elapsed_ms="<<std::chrono::duration<double,std::milli>(Clock::now()-t).count();
            for(auto a:v){unsigned made=0;for(int k=6;k<=10;++k)made+=a.histogram[k];std::cout<<" "<<name(a.card)<<":votes="<<a.votes<<",mean="<<a.mean<<",make="<<made;}
            std::cout<<"\n";
        }
    }
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
