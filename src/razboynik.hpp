#pragma once
#include "competitive.hpp"
namespace pref::razboynik {
namespace c=competitive;
// Programme is independent of scoring and of the number of physical hands.
// Published club variants, NOT yet Kaplun-specific.
enum class Format {ShortThree=0,ShortTwo=1,FullTwo=2};
struct Rules {
    int players, miseres; bool all_suits, deferred_suit;
};
inline Rules rules(Format f){
    switch(f){
        case Format::ShortThree:return {3,1,false,true};
        case Format::ShortTwo:return {2,1,false,true};
        case Format::FullTwo:return {2,5,true,false};
    }
    throw std::invalid_argument("invalid format");
}
using Programme=std::array<unsigned,26>;
inline Programme initial(Format f){
    auto r=rules(f);Programme a{};
    for(int l=6;l<=10;l++){
        if(l==6||r.all_suits)for(int m=0;m<5;m++)a[c::rank(l,m)]=1;
        else a[c::rank(l,4)]=1; // level-only slot, not a no-trump contract
    }
    a[c::misere_bid]=r.miseres;return a;
}
inline bool deferred(Format f,int slot){
    if(slot<0||slot>25||slot==c::misere_bid)return false;
    return rules(f).deferred_suit&&c::level(slot)>6;
}
inline bool matches(Format f,int slot,int bid){
    if(slot<0||slot>25||bid<0||bid>25||!initial(f)[slot])return false;
    return deferred(f,slot)?bid!=c::misere_bid&&c::level(slot)==c::level(bid):slot==bid;
}
struct Record {int player,slot,bid;std::array<int,3> tricks;};
class Session {
    Format f_;int first_;
    std::array<Programme,3> left_{};
    std::vector<Record> records_;
    int slot_=-1,bid_=-1;
    static void require(bool b,const char* s){if(!b)throw std::invalid_argument(s);}
public:
    explicit Session(Format f,int first=0):f_(f),first_(first){
        require(first>=0&&first<rules(f).players,"invalid initial player");
        for(int p=0;p<rules(f).players;p++)left_[p]=initial(f);
    }
    Format format()const{return f_;}
    int player()const{return (first_+int(records_.size()%rules(f_).players))%rules(f_).players;}
    // For two people physical seat 0 is dummy, seat 1 declares, seat 2 defends.
    // Identity of person at seat 1 alternates; dummy never owns programme entries.
    int declarer()const{return rules(f_).players==2?1:player();}
    int leader()const{return rules(f_).players==2?0:player();}
    const auto& remaining()const{return left_;}
    const auto& records()const{return records_;}
    int reserved()const{return slot_;}
    int declared()const{return bid_;}
    bool finished()const{for(auto& a:left_)for(auto n:a)if(n)return false;return true;}
    std::vector<int> available()const{
        std::vector<int> a;
        if(!finished()&&slot_<0)for(int i=0;i<26;i++)if(left_[player()][i])a.push_back(i);
        return a;
    }
    void reserve(int who,int slot){
        require(!finished()&&slot_<0&&who==player()&&slot>=0&&slot<=25&&left_[who][slot],"unavailable programme order");
        slot_=slot;bid_=deferred(f_,slot)?-1:slot;
    }
    void declare(int who,int bid){
        require(slot_>=0&&bid_<0&&who==player()&&matches(f_,slot_,bid),"invalid final order");
        bid_=bid;
    }
    // Consume exactly once after legal replay. A defeated game also consumes
    // its slot. No arbitrary trick totals and no financial settlement.
    void complete(const TableDeal& deal,Mask discard,const std::vector<int>& history){
        require(!finished()&&slot_>=0&&bid_>=0&&deal.leader==leader()&&history.size()==30,"incomplete ordered game");
        Mask all=deal.talon;require(std::popcount(all)==2,"invalid talon");
        for(Mask h:deal.hands){require(std::popcount(h)==10&&!(h&all),"invalid deal");all|=h;}
        require(all==~Mask{0},"incomplete deck");
        auto p=c::contract(deal,declarer(),bid_,discard);
        auto r=table_replay(p,deal.talon,history);
        require(!(r.p.hand[0]|r.p.hand[1]|r.p.hand[2])&&r.tricks[0]+r.tricks[1]+r.tricks[2]==10,"invalid terminal");
        int who=player();records_.push_back({who,slot_,bid_,r.tricks});
        --left_[who][slot_];slot_=bid_=-1;
    }
};
}
