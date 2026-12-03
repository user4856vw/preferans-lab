#include "engine.hpp"
#include <algorithm>
#include <bit>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
using namespace pref;
using Clock=std::chrono::steady_clock;
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
int card(std::string s){auto a=std::string("SHDC").find(s.at(0)),b=std::string("AKQJT987").find(s.at(1));check(s.size()==2&&a<4&&b<8,"invalid card");return int(a*8+b);}
Mask hand(std::initializer_list<const char*> a){Mask m=0;for(auto s:a){auto b=bit(card(s));check(!(m&b),"duplicate");m|=b;}return m;}
std::string name(int c){return { "SHDC"[c/8],"AKQJT987"[c%8] };}
const char* seat(int n){return n==0?"South":n==1?"West":"East";}
Position root(){
    Position p;p.leader=0;p.declarer=0;p.trump=3;
    // Kaplun problem 2, page 262. Post-discard position, clockwise S W E.
    p.hand={hand({"CK","CQ","C9","C8","C7","DA","DQ","D7","HA","HQ"}),
            hand({"SA","SK","SJ","ST","S9","DK","D8","HJ","H9","H7"}),
            hand({"SQ","CA","CJ","CT","DJ","DT","D9","HK","HT","H8"})};
    auto dead=hand({"S7","S8"});
    validate(p);
    for(auto h:p.hand)check(std::popcount(h)==10&&!(h&dead),"invalid hand");
    check((p.hand[0]|p.hand[1]|p.hand[2]|dead)==~Mask{0},"incomplete deck");
    return p;
}
void equal(const std::vector<Move>& a,const std::vector<Move>& b){
    check(a.size()==b.size(),"move count");
    for(unsigned i=0;i<a.size();++i)check(a[i].card==b[i].card&&a[i].tricks==b[i].tricks,"differential mismatch");
}
void print_moves(const std::vector<Move>& a){
    std::cout<<"[";bool first=true;
    for(auto m:a){if(!first)std::cout<<",";first=false;std::cout<<"[\""<<name(m.card)<<"\","<<m.tricks<<"]";}
    std::cout<<"]";
}
int main(int argc,char** argv){
    try{
        const auto initial=root();
        if(argc!=2)throw std::invalid_argument("line or bench");
        std::string mode=argv[1];
        std::cout<<std::setprecision(12);
        if(mode=="line"){
            Position p=initial;
            int total=-1,taken=0;unsigned positions=0,comparisons=0,brute=0;
            while(legal(p)){
                auto ref=evaluate_uncached(p);
                reset_solver_metrics(true);auto v=evaluate(p);equal(v,ref);
                auto met=solver_metrics();int actor=p.next();
                int best=actor==p.declarer?-1:11;
                for(auto m:v){
                    best=actor==p.declarer?std::max(best,m.tricks):std::min(best,m.tricks);
                    auto [q,g]=play(p,m.card);
                    if(std::popcount(p.hand[0])+std::popcount(p.hand[1])+std::popcount(p.hand[2])+p.table.size()<=12){
                        check(g+exhaustive(q)==m.tricks,"exhaustive disagreement");++brute;
                    }
                    ++comparisons;
                }
                check(!v.empty(),"empty legal set");
                if(total<0)total=best;
                check(taken+best==total,"minimax invariant");
                int choice=-1;
                for(auto m:v)if(m.tricks==best){choice=m.card;break;}
                std::cout<<"{\"ply\":"<<++positions<<",\"actor\":\""<<seat(actor)<<"\",\"leader\":\""<<seat(p.leader)
                    <<"\",\"taken\":"<<taken<<",\"moves\":";print_moves(v);
                std::cout<<",\"choice\":\""<<name(choice)<<"\",\"solves\":"<<met.solves<<",\"hits\":"<<met.hits<<"}"<<std::endl;
                auto [q,g]=play(p,choice);
                if(q.table.empty()){
                    std::cout<<"{\"trick\":"<<positions/3<<",\"winner\":\""<<seat(q.leader)<<"\"}"<<std::endl;
                }
                taken+=g;p=std::move(q);
            }
            check(positions==30&&taken==total,"terminal mismatch");
            std::cout<<"{\"result\":"<<total<<",\"positions\":"<<positions<<",\"comparisons\":"<<comparisons<<",\"exhaustive_comparisons\":"<<brute<<"}"<<std::endl;
        }else if(mode=="bench"){
            // Same vendor generation reset used in both revisions. Only evaluation
            // itself is timed; initialization/reset and output are excluded.
            auto ref=evaluate_uncached(initial);
            Position warm;warm.hand={bit(0),bit(1),bit(2)};warm.trump=initial.trump;
            unsigned n;char kind;
            while(std::cin>>kind>>n){
                check(n>0&&n<=10000&&(kind=='C'||kind=='W'),"invalid request");
                double cpu=0,wall=0;std::uint64_t solves=0,hits=0;
                if(kind=='W'){optimized_uncached(warm);reset_solver_metrics(true);equal(evaluate(initial),ref);}
                for(unsigned i=0;i<n;++i){
                    if(kind=='C'){optimized_uncached(warm);reset_solver_metrics(true);}
                    else reset_solver_metrics(false);
                    auto t=Clock::now();auto c=std::clock();
                    auto v=evaluate(initial);
                    cpu+=1000.*(std::clock()-c)/CLOCKS_PER_SEC;
                    wall+=std::chrono::duration<double,std::milli>(Clock::now()-t).count();
                    equal(v,ref);auto m=solver_metrics();solves+=m.solves;hits+=m.hits;
                }
                std::cout<<"{\"kind\":\""<<kind<<"\",\"n\":"<<n<<",\"cpu_ms\":"<<cpu<<",\"wall_ms\":"<<wall
                    <<",\"solves\":"<<solves<<",\"hits\":"<<hits<<",\"moves\":";print_moves(ref);std::cout<<"}"<<std::endl;
            }
        }else throw std::invalid_argument("mode");
    }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
}
