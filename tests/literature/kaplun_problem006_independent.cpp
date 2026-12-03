// Standalone AK-P-006 full-information reference, no production headers,
// rank compression, alpha-beta, endgame tables or shared move generator.
// Memoization only at complete trick boundaries, keyed by literal hands.
#include <array>
#include <algorithm>
#include <bit>
#include <cstdint>
#include <iostream>
#include <string>
#include <unordered_map>
#include <stdexcept>
using U=std::uint32_t;
using H=std::array<U,3>;
constexpr int declarer=2, trump=1;
constexpr U bit(int c){return U(1)<<c;}
constexpr U suitmask(int s){return U(255)<<(8*s);}
struct Key{H h;int l;bool operator==(const Key&)const=default;};
struct Hash{std::size_t operator()(const Key& k)const{
    std::uint64_t x=k.l;
    for(U v:k.h){x^=v+0x9e3779b97f4a7c15ULL+(x<<6)+(x>>2);}
    return x;
}};
std::unordered_map<Key,int,Hash> memo;
int parse(const char* c){return int(std::string("SHDC").find(c[0])*8+std::string("AKQJT987").find(c[1]));}
U hand(std::initializer_list<const char*> v){U r=0;for(auto s:v){U b=bit(parse(s));if(r&b)throw std::runtime_error("duplicate");r|=b;}return r;}
std::string name(int c){return {"SHDC"[c/8],"AKQJT987"[c%8]};}
struct State{H h;int leader;int n=0;std::array<int,3> table{};};
int actor(const State& p){return (p.leader+p.n)%3;}
U legal(const State& p){
    U h=p.h[actor(p)];if(p.n==0)return h;
    U f=h&suitmask(p.table[0]/8);if(f)return f;
    f=h&suitmask(trump);return f?f:h;
}
int priority(int c,int lead){
    if(c/8==trump)return 16+7-c%8;
    if(c/8==lead)return 8+7-c%8;
    return 0;
}
std::pair<State,int> play(State p,int c){
    if(!(legal(p)&bit(c)))throw std::runtime_error("illegal");
    p.h[actor(p)]^=bit(c);p.table[p.n++]=c;
    if(p.n<3)return {p,0};
    int win=0;for(int i=1;i<3;++i)if(priority(p.table[i],p.table[0]/8)>priority(p.table[win],p.table[0]/8))win=i;
    p.leader=(p.leader+win)%3;p.n=0;return {p,p.leader==declarer};
}
int solve(const State& p){
    if(!(p.h[0]|p.h[1]|p.h[2])&&p.n==0)return 0;
    Key k{p.h,p.leader};
    if(p.n==0){auto i=memo.find(k);if(i!=memo.end())return i->second;}
    int best=actor(p)==declarer?-1:11;
    for(U b=legal(p);b;b&=b-1){auto [q,g]=play(p,std::countr_zero(b));int v=g+solve(q);best=actor(p)==declarer?std::max(best,v):std::min(best,v);}
    if(p.n==0)memo.emplace(k,best);
    return best;
}
int main(int argc,char** argv){
    State p{{hand({"SK","S9","CA","CQ","CT","C9","D7","HA","HQ","H7"}),
            hand({"SQ","ST","S8","S7","CK","CJ","DK","DQ","DJ","H9"}),
            hand({"SA","SJ","DA","DT","D9","D8","HK","HJ","HT","H8"})},1};
    U d=hand({"C7","C8"});
    for(auto h:p.h)if(std::popcount(h)!=10||(h&d))return 1;
    if((p.h[0]&p.h[1])||(p.h[0]&p.h[2])||(p.h[1]&p.h[2])||(p.h[0]|p.h[1]|p.h[2]|d)!=~U(0))return 1;
    if(argc==2&&std::string(argv[1])=="branches"){
        auto output=[](const State& q,std::initializer_list<int> prefix,int taken){
            std::cout<<"{\"prefix\":[";bool first=true;
            for(int c:prefix){if(!first)std::cout<<",";first=false;std::cout<<"\""<<name(c)<<"\"";}
            std::cout<<"],\"taken\":"<<taken<<",\"moves\":[";first=true;
            for(U b=legal(q);b;b&=b-1){int c=std::countr_zero(b);auto [r,g]=play(q,c);if(!first)std::cout<<",";first=false;std::cout<<"[\""<<name(c)<<"\","<<g+solve(r)<<"]";}
            std::cout<<"]}"<<std::endl;
        };
        solve(p);
        for(U a=legal(p);a;a&=a-1){
            int x=std::countr_zero(a);auto [q,g1]=play(p,x);output(q,{x},g1);
            for(U b=legal(q);b;b&=b-1){
                int y=std::countr_zero(b);auto [r,g2]=play(q,y);output(r,{x,y},g1+g2);
                if(x==parse("H9"))for(U c=legal(r);c;c&=c-1){
                    int z=std::countr_zero(c);auto [s,g3]=play(r,z);output(s,{x,y,z},g1+g2+g3);
                }
            }
        }
        return 0;
    }
    int taken=0,ply=0,total=solve(p);
    while(legal(p)){
        int best=solve(p),choice=-1;bool first=true;
        if(taken+best!=total)return 2;
        std::cout<<"{\"ply\":"<<++ply<<",\"moves\":[";
        for(U b=legal(p);b;b&=b-1){
            int c=std::countr_zero(b);auto [q,g]=play(p,c);int v=g+solve(q);
            if(!first)std::cout<<",";first=false;
            std::cout<<"[\""<<name(c)<<"\","<<v<<"]";
            if(v==best&&choice<0)choice=c;
        }
        std::cout<<"],\"choice\":\""<<name(choice)<<"\"}"<<std::endl;
        auto [q,g]=play(p,choice);taken+=g;p=q;
    }
    std::cout<<"{\"result\":"<<total<<",\"taken\":"<<taken<<",\"memo_states\":"<<memo.size()<<"}"<<std::endl;
    return !(ply==30&&total==taken);
}
