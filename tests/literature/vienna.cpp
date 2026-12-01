#include "packed_endgame.hpp"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
using namespace pref;
using Clock=std::chrono::steady_clock;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
int card(std::string s){return int(8*std::string("SHDC").find(s[0])+std::string("AKQJT987").find(s[1]));}
Position root(){
    // West, East, South, clockwise; West declarer, East leads.
    Position p;p.trump=0;p.declarer=0;p.leader=1;
    for(auto c:{"SQ","ST","HA","DK","DQ","CK","CQ"})p.hand[0]|=bit(card(c));
    for(auto c:{"SK","SJ","H8","H7","D9","D8","C9"})p.hand[1]|=bit(card(c));
    for(auto c:{"SA","S9","DA","D7","CA","C8","C7"})p.hand[2]|=bit(card(c));
    validate(p);return p;
}
void verify(const std::vector<Move>& moves){
    // Values independently calculated by exhaustive search, not inputs to solver.
    const std::array<int,7> expected={1,2,0,0,1,1,1};
    const std::array<const char*,7> cards={"SK","SJ","H8","H7","D9","D8","C9"};
    check(moves.size()==7,"wrong number of legal leads");
    for(unsigned j=0;j<moves.size();++j)check(moves[j].card==card(cards[j])&&moves[j].tricks==expected[j],"Vienna lead mismatch");
}
int value(const Position& p,const char* c){for(auto m:evaluate(p))if(m.card==card(c))return m.tricks;throw std::runtime_error("illegal line card");}
void line(){
    auto p=root();int taken=0;
    for(auto c:{"H8","SA","HA","DA","DK","D9","S9","SQ","SK","SJ","D7","ST","H7","C8","DQ","D8","C7","CK","C9","CA","CQ"}){
        if(p.table.size()==1&&p.leader==1&&p.table[0]==card("H8"))check(value(p,"S9")==1,"low ruff must fail");
        check(value(p,c)==0,"winning continuation lost");
        auto [q,g]=play(p,card(c));p=q;taken+=g;
    }
    check(!legal(p)&&taken==0,"wrong final outcome");
}
int main(int argc,char** argv){try{
    auto p=root();auto r=evaluate_uncached(p);verify(r);
    for(auto m:r){auto [q,g]=play(p,m.card);check(exhaustive(q)+g==m.tricks,"independent exhaustive mismatch");}
    line();std::cout<<"Vienna: all 7 leads and 21-move winning line verified\n";
    if(argc==1)return 0;
    std::shared_ptr<PackedEndgame> db[2];
    for(int i=0;i<2;++i){std::ifstream f(std::string(argv[1])+"/endgame"+std::to_string(i+3)+".bin",std::ios::binary);check(bool(f),"missing table");db[i]=std::make_shared<PackedEndgame>(f);}
    constexpr int repetitions=101;
    std::array<std::vector<double>,4> timings;
    // Rotate treatment order; force different previous solver context before
    // every timed root, thereby invalidating internal TT on first child.
    for(int n=0;n<repetitions;++n)for(int j=0;j<4;++j){
        int mode=(n+j)%4;clear_packed_endgames();
        if(mode>=2)install_packed_endgame(db[0]);if(mode==3)install_packed_endgame(db[1]);
        auto reset=p;reset.trump=4;optimized_uncached(reset);reset_solver_metrics(true);
        auto t=Clock::now();auto v=mode==0?evaluate_uncached(p):evaluate(p);
        timings[mode].push_back(std::chrono::duration<double,std::micro>(Clock::now()-t).count());
        verify(v);
    }
    const char* names[]={"recursive_reset","tt_root_cache","tt_plus_3","tt_plus_3_4"};
    for(int i=0;i<4;++i){auto& a=timings[i];std::sort(a.begin(),a.end());std::cout<<names[i]<<" n="<<a.size()<<" median_us="<<a[50]<<" p95_us="<<a[95]<<" max_us="<<a.back()<<"\n";}
    clear_packed_endgames();install_packed_endgame(db[0]);install_packed_endgame(db[1]);line();
    std::cout<<"recursive hits 3="<<db[0]->hits()<<" 4="<<db[1]->hits()<<"\n";
    check(db[0]->misses()==0&&db[1]->misses()==0&&db[1]->hits()>0,"tablebase validation failure");
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
