#include "engine.hpp"
#include "packed_endgame.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
using namespace pref;
using Clock=std::chrono::steady_clock;
void check(bool b,const std::string& msg){if(!b)throw std::runtime_error(msg);}
std::vector<std::string> split(const std::string& s,char sep){
    std::vector<std::string> a;std::string t;std::istringstream in(s);
    while(std::getline(in,t,sep))a.push_back(t);
    if(!s.empty()&&s.back()==sep)a.emplace_back();
    return a;
}
int card(const std::string& s){
    check(s.size()==2,"bad card token");auto a=std::string("SHDC").find(s[0]),b=std::string("AKQJT987").find(s[1]);
    check(a<4&&b<8,"bad card: "+s);return int(8*a+b);
}
std::string name(int c){return {"SHDC"[c/8],"AKQJT987"[c%8]};}
Mask hand(const std::string& s){
    std::istringstream in(s);std::string t;Mask h=0;
    while(in>>t){auto b=bit(card(t));check(!(h&b),"duplicate card");h|=b;}return h;
}
using Values=std::map<std::string,int>;
Values parse(const std::string& s){
    Values v;std::istringstream in(s);std::string t;
    while(in>>t){auto a=split(t,':');check(a.size()==2,"bad expected pair");check(v.emplace(a[0],std::stoi(a[1])).second,"duplicate expected key");}
    return v;
}
Values values(const std::vector<Move>& a,int taken){
    Values v;for(auto m:a)check(v.emplace(name(m.card),taken+m.tricks).second,"duplicate move");return v;
}
void print(const Values& v){for(auto [k,x]:v)std::cout<<" "<<k<<":"<<x;}
void compare(const Values& a,const Values& b,const std::string& id){
    if(a==b)return;
    std::cerr<<id<<" expected";for(auto [k,x]:b)std::cerr<<" "<<k<<":"<<x;
    std::cerr<<" got";for(auto [k,x]:a)std::cerr<<" "<<k<<":"<<x;std::cerr<<"\n";
    throw std::runtime_error("value mismatch: "+id);
}
void cold(const Position& p){
    // Changing physical trump context invalidates reuse; root cache is reset too.
    // The tiny unrelated complete trick is valid even when p is mid-trick.
    Position q;q.hand={bit(0),bit(8),bit(16)};q.trump=p.trump==4?0:4;
    optimized_uncached(q);reset_solver_metrics(true);
}
void run(const std::string& id,const Position& p,int taken,const Values& expected,int reps){
    validate(p);
    auto ref=values(evaluate_uncached(p),taken);
    compare(ref,expected,id+" reference");
    cold(p);auto out=values(evaluate(p),taken);compare(out,ref,id+" integrated");
    // Previously validated short endgame, independently exhaustive.
    if(id=="001")for(auto m:evaluate(p)){auto [q,g]=play(p,m.card);check(exhaustive(q)+g==m.tricks,id+" exhaustive");}
    std::cout<<id<<" moves="<<out.size();print(out);
    if(reps){
        std::vector<double> times;
        for(int i=0;i<reps;++i){cold(p);auto start=Clock::now();auto v=evaluate(p);
            times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
            compare(values(v,taken),ref,id+" timed");}
        std::sort(times.begin(),times.end());
        std::cout<<" median_ms="<<times[times.size()/2]<<" max_ms="<<times.back()<<" repetitions="<<reps;
    }
    std::cout<<"\n";
}
void discards(const std::string& id,Position p,const Values& expected){
    Mask h=p.hand[p.declarer];std::array<int,11> hist{};unsigned n=0;
    for(Mask a=h;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1){
        p.hand[p.declarer]=h&~(bit(std::countr_zero(a))|bit(std::countr_zero(b)));
        validate(p);int ref=optimized_uncached(p);cold(p);int v=optimized(p);
        check(v==ref&&v>=0&&v<=10,id+" discard mismatch");
        ++hist[v];++n;
        std::cout<<id<<" discard="<<name(std::countr_zero(a))<<","<<name(std::countr_zero(b))<<" tricks="<<v<<"\n";
    }
    check(n==66,id+" discard count");Values v;for(unsigned i=0;i<hist.size();++i)if(hist[i])v[std::to_string(i)]=hist[i];
    compare(v,expected,id+" discard histogram");std::cout<<id<<" discard_hist";print(v);std::cout<<"\n";
}
int main(int argc,char** argv){try{
    check(argc==3||argc==4,"usage: literature-corpus positions.psv reference.psv [repetitions]");
    int reps=argc==4?std::stoi(argv[3]):0;check(reps>=0&&reps<=1001,"bad repetitions");
    load_endgames_from_environment();
    std::ifstream f(argv[1]),r(argv[2]);check(f.good()&&r.good(),"cannot open fixture files");
    std::map<std::string,Values> expected;std::string line;
    while(std::getline(r,line)){auto a=split(line,'|');check(a.size()==2,"bad reference line");check(expected.emplace(a[0],parse(a[1])).second,"duplicate reference id");}
    std::set<std::string> done;unsigned roots=0,discard_cases=0;
    auto expect=[&](const std::string& id)->const Values&{check(done.insert(id).second,"duplicate case "+id);return expected.at(id);};
    while(std::getline(f,line)){
        auto a=split(line,'|');check(a.size()==8,"bad position line");
        Position p;p.declarer=std::stoi(a[2]);p.leader=std::stoi(a[3]);
        check(p.declarer>=0&&p.declarer<3&&p.leader>=0&&p.leader<3,"bad seat");
        Mask all=0;for(int i=0;i<3;++i){p.hand[i]=hand(a[i+4]);check(!(all&p.hand[i]),"overlap "+a[0]);all|=p.hand[i];}
        if(a[1]=="*"){
            check(a[7].empty(),"prefix on multi-contract fixture");
            for(int m=0;m<5;++m){p.trump=m;std::string id=a[0]+"SHDCN"[m];run(id,p,0,expect(id),reps);++roots;}
            continue;
        }
        p.misere=a[1]=="M";auto t=std::string("SHDCN").find(a[1]);check(p.misere||t<5,"unknown contract");
        p.trump=p.misere?4:int(t);
        if(std::popcount(p.hand[p.declarer])==12){
            check(a[7].empty()&&std::popcount(all)==32,"invalid 12-card fixture");discards(a[0],p,expect(a[0]));++discard_cases;continue;
        }
        validate(p);int taken=0;std::istringstream in(a[7]);std::string c;
        while(in>>c){auto [q,g]=play(p,card(c));p=q;taken+=g;}
        run(a[0],p,taken,expect(a[0]),reps);++roots;
    }
    check(done.size()==expected.size(),"missing cases");
    check(roots==69&&discard_cases==4,"corpus count changed");
    std::cout<<"PASS roots="<<roots<<" discard_problems="<<discard_cases<<" discard_allocations="<<66*discard_cases<<"\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
