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
    Position p;p.leader=1;p.declarer=2;p.trump=no_trump;p.misere=true;
    // Kaplun problem 4, page 264. Diagram shows ten cards per player;
    // CA CK labelled talon are treated as dead in this fixed-cardplay test.
    p.hand={hand({"SA","SK","SQ","SJ","CQ","CJ","DK","D9","HK","H9"}),
            hand({"ST","S9","CT","C9","DA","DQ","D8","HA","HQ","H8"}),
            hand({"S8","S7","C8","C7","DJ","DT","D7","HJ","HT","H7"})};
    auto dead=hand({"CA","CK"});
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
                int best=actor==p.declarer?11:-1;
                for(auto m:v){
                    best=actor==p.declarer?std::min(best,m.tricks):std::max(best,m.tricks);
                    auto [q,g]=play(p,m.card);
                    if(std::popcount(p.hand[0])+std::popcount(p.hand[1])+std::popcount(p.hand[2])+p.table.size()<=12){
                        check(g+exhaustive(q)==m.tricks,"exhaustive disagreement");++brute;
                    }
                    ++comparisons;
                }
                check(!v.empty(),"empty legal set");
                if(total<0){total=best;check(v.size()==10&&total==0,"blind clean misere prediction failed");for(auto m:v)check(m.tricks==0,"opening catch");}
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
        }else if(mode=="critical"){
            // Fixed prefix from the earlier proposed line. The choices are
            // tested, not assumed optimal. Evaluate every East discard,
            // then every East discard after South SJ and West HQ.
            Position p=initial;int taken=0;
            auto advance=[&](Position q,const char* s,int& t){
                int c=card(s);check(legal(q)&bit(c),"illegal scripted move");
                auto [r,g]=play(q,c);t+=g;return r;
            };
            for(auto s:{"ST","S8","SA","SK","S9","S7","SQ","HA"})p=advance(p,s,taken);
            check(p.next()==2&&taken==0,"critical prefix");
            auto first=evaluate_uncached(p);equal(first,evaluate(p));
            std::cout<<"{\"stage\":1,\"prefix\":[\"ST\",\"S8\",\"SA\",\"SK\",\"S9\",\"S7\",\"SQ\",\"HA\"],\"moves\":";print_moves(first);std::cout<<"}"<<std::endl;
            for(auto m:first){
                int t=taken;auto [q,g]=play(p,m.card);t+=g;
                q=advance(q,"SJ",t);q=advance(q,"HQ",t);
                check(q.next()==2,"critical actor");
                auto second=evaluate_uncached(q);equal(second,evaluate(q));
                std::cout<<"{\"stage\":2,\"first_discard\":\""<<name(m.card)<<"\",\"taken\":"<<t<<",\"moves\":";print_moves(second);std::cout<<"}"<<std::endl;
            }
            // Replay every card in the previously presented example,
            // including correct leader order, and evaluate all alternatives.
            p=initial;taken=0;unsigned ply=0;
            for(auto s:{"ST","S8","SA","SK","S9","S7","SQ","HA","HJ","SJ","HQ","HT","HK","H8","H7","H9","DA","DJ","DK","DQ","DT","D9","D8","D7","CQ","CT","C8","CJ","C9","C7"}){
                int c=card(s);auto v=evaluate_uncached(p);equal(v,evaluate(p));
                auto it=std::find_if(v.begin(),v.end(),[&](auto m){return m.card==c;});check(it!=v.end(),"illegal prior line");
                int best=p.next()==2?11:-1;for(auto m:v)best=p.next()==2?std::min(best,m.tricks):std::max(best,m.tricks);
                std::cout<<"{\"stage\":3,\"ply\":"<<++ply<<",\"actor\":\""<<seat(p.next())<<"\",\"card\":\""<<s<<"\",\"value\":"<<it->tricks<<",\"best\":"<<best<<",\"moves\":";print_moves(v);std::cout<<"}"<<std::endl;
                p=advance(p,s,taken);
            }
            check(ply==30&&taken==0&&!legal(p),"prior line terminal");
            std::cout<<"{\"stage\":4,\"result\":"<<taken<<"}"<<std::endl;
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
