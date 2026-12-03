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
    Position p;p.leader=0;p.declarer=1;p.trump=3;
    // Kaplun problem 10, p.270. Post-discard, clockwise S W E.
    p.hand={hand({"ST","S9","S8","S7","CJ","C7","DA","DQ","HK","HJ"}),
            hand({"SK","SJ","CA","CK","CT","C9","C8","DK","DJ","H9"}),
            hand({"SA","SQ","CQ","DT","D9","D8","D7","HA","HQ","HT"})};
    auto dead=hand({"H7","H8"});
    validate(p);
    for(auto h:p.hand)check(std::popcount(h)==10&&!(h&dead),"invalid hand");
    check(!(p.hand[0]&p.hand[1])&&!(p.hand[0]&p.hand[2])&&!(p.hand[1]&p.hand[2]),"overlapping hands");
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
        }else if(mode=="branches"){
            // Enumerate all legal first tricks. Then every second lead
            // after every opening, for every response.
            for(auto a:evaluate_uncached(initial)){
                auto [p,g1]=play(initial,a.card);
                auto b=evaluate_uncached(p);equal(b,evaluate(p));
                std::cout<<"{\"prefix\":[\""<<name(a.card)<<"\"],\"taken\":"<<g1<<",\"moves\":";print_moves(b);std::cout<<"}"<<std::endl;
                for(auto m:b){
                    auto [q,g2]=play(p,m.card);auto c=evaluate_uncached(q);equal(c,evaluate(q));
                    std::cout<<"{\"prefix\":[\""<<name(a.card)<<"\",\""<<name(m.card)<<"\"],\"taken\":"<<g1+g2<<",\"moves\":";print_moves(c);std::cout<<"}"<<std::endl;
                    for(auto n:c){
                        auto [r,g3]=play(q,n.card);auto d=evaluate_uncached(r);equal(d,evaluate(r));
                        std::cout<<"{\"prefix\":[\""<<name(a.card)<<"\",\""<<name(m.card)<<"\",\""<<name(n.card)<<"\"],\"taken\":"<<g1+g2+g3<<",\"moves\":";print_moves(d);std::cout<<"}"<<std::endl;
                    }
                }
            }
        }else if(mode=="audit"){
            // Earlier proposed continuation, in actual play order.
            // Nonoptimal moves or an incorrect preliminary prediction are
            // evidence, not reasons to fail a solver correctness check.
            Position p=initial;int taken=0;unsigned ply=0;
            for(auto s:{"ST","SK","SA","SQ","S9","SJ","HQ","HK","H9","S8","CA","CQ","DK","DT","DA","S7","CK","HA","DJ","D9","DQ","HJ","CT","HT","C9","D8","CJ","C7","C8","D7"}){
                auto a=evaluate_uncached(p);equal(a,evaluate(p));
                int c=card(s),best=p.next()==p.declarer?-1:11;
                for(auto m:a)best=p.next()==p.declarer?std::max(best,m.tricks):std::min(best,m.tricks);
                auto it=std::find_if(a.begin(),a.end(),[&](auto m){return m.card==c;});
                if(it==a.end()){
                    std::cout<<"{\"illegal_prior_move\":\""<<s<<"\",\"ply\":"<<ply+1<<",\"actor\":\""<<seat(p.next())<<"\",\"moves\":";print_moves(a);std::cout<<"}"<<std::endl;
                    return 0;
                }
                std::cout<<"{\"ply\":"<<++ply<<",\"actor\":\""<<seat(p.next())<<"\",\"taken\":"<<taken<<",\"card\":\""<<s<<"\",\"value\":"<<it->tricks<<",\"best\":"<<best<<",\"moves\":";print_moves(a);std::cout<<"}"<<std::endl;
                auto [q,g]=play(p,c);taken+=g;p=std::move(q);
            }
            check(ply==30&&!legal(p),"prior line terminal");
            std::cout<<"{\"result\":"<<taken<<"}"<<std::endl;
        }else throw std::invalid_argument("mode");
    }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
}
