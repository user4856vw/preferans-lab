#include "razboynik.hpp"
#include <iostream>
using namespace pref;
namespace r=razboynik;namespace c=competitive;
void check(bool x,const char* why){if(!x)throw std::runtime_error(why);}
template<class F> void reject(F f){bool bad=false;try{f();}catch(const std::invalid_argument&){bad=true;}check(bad,"invalid action accepted");}
int main(){try{
 unsigned games=0,negative=0,failed=0;
 for(auto fmt:{r::Format::ShortThree,r::Format::ShortTwo,r::Format::FullTwo})for(int first=0;first<r::rules(fmt).players;first++){
    r::Session s(fmt,first);unsigned n=0;
    int count=r::rules(fmt).all_suits?30:10;
    while(!s.finished()){
        int who=s.player(),slot=s.available().front();auto before=s.remaining();
        reject([&]{s.reserve((who+1)%r::rules(fmt).players,slot);});++negative;
        reject([&]{s.reserve(who,-1);});++negative;
        s.reserve(who,slot);check(s.remaining()==before,"reservation consumed slot");
        reject([&]{s.reserve(who,slot);});++negative;
        if(r::deferred(fmt,slot)){
            reject([&]{s.declare(who,c::rank(6,0));});++negative;
            s.declare(who,c::rank(c::level(slot),n%5));
        }
        reject([&]{s.declare(who,c::rank(6,0));});++negative;
        auto d=table_deal(0x371029ULL+n,s.leader());Mask twelve=d.hands[s.declarer()]|d.talon;
        Mask dead=bit(std::countr_zero(twelve));dead|=bit(std::countr_zero(twelve&~dead));
        auto p=c::contract(d,s.declarer(),s.declared(),dead);std::vector<int> hist;
        reject([&]{s.complete(d,dead,hist);});++negative;
        auto bid=s.declared(),dec=s.declarer();
        while(legal(p)){int x=std::countr_zero(legal(p));hist.push_back(x);p=play(p,x).first;}
        check(hist.size()==30,"history");
        auto malformed=hist;malformed[1]=malformed[0];
        reject([&]{s.complete(d,dead,malformed);});++negative;
        check(s.remaining()==before&&s.reserved()==slot,"failed action mutated state");
        s.complete(d,dead,hist);++games;++n;
        auto rec=s.records().back();int t=rec.tricks[dec];
        failed+=bid==c::misere_bid?t>0:t<c::level(bid);
        --before[who][slot];check(s.remaining()==before,"wrong slot debit");
        reject([&]{s.complete(d,dead,hist);});++negative;
    }
    check(n==unsigned(count*r::rules(fmt).players)&&s.available().empty(),"programme length");
    reject([&]{s.reserve(s.player(),0);});++negative;
    std::cout<<"format="<<int(fmt)<<" first="<<first<<" games="<<n<<'\n';
 }
 check(failed>0,"failed contract coverage");
 std::cout<<"games="<<games<<" invalid_actions_rejected="<<negative<<" failed_contracts_consumed="<<failed<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
