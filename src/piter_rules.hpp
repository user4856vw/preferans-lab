#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <stdexcept>
#include <vector>

// Standalone accounting and convention-state kernel. No concealed cards,
// auction controller, GUI, or tactical policy. All participant IDs are
// physical seats; in a four-person deal the dealer is not an active hand.
namespace pref::piter {
using I=std::int64_t;
using Points=std::array<I,4>;
using Whists=std::array<Points,4>;
constexpr I unit=12; // exact twelfths of a whist: thirds, quarters, halves
enum class Kind { Leningradka, Piter, HardPiter, Skak };
enum class Tie { Share, Clockwise };
enum class ZeroCredit { Pool, MountainThenPool };
enum class FailedWhists { SoleWhisterGentleman, AllGentleman, Individual };
enum class SpecialFailure { Replace, Maximum };
inline void require(bool b,const char* s){if(!b)throw std::invalid_argument(s);}
inline unsigned all(int n){return (1u<<n)-1;}
struct Rules {
    static constexpr int version=1;
    Kind kind=Kind::Piter;
    int participants=4,target=22,pool_bonus=300,mountain_bonus=200;
    bool exit_requires_whist=true,exit_requires_success=true;
    ZeroCredit zero=ZeroCredit::Pool;
    bool dealer_zero_credit=true,dealer_consolation=true;
    FailedWhists failed_whists=FailedWhists::SoleWhisterGentleman;
    SpecialFailure special_failure=SpecialFailure::Replace;
    Tie prize_tie=Tie::Share,crossing_tie=Tie::Share;
    void validate()const{
        require(kind==Kind::Leningradka||kind==Kind::Piter||kind==Kind::HardPiter||kind==Kind::Skak,"invalid convention");
        require(participants==3||participants==4,"invalid participant count");
        require(kind!=Kind::Skak||participants==4,"three-player Skak not specified");
        require(target>0&&target<=1000000&&pool_bonus>=0&&pool_bonus<=1000000&&mountain_bonus>=0&&mountain_bonus<=1000000,"invalid prize settings");
        require(zero==ZeroCredit::Pool||zero==ZeroCredit::MountainThenPool,"invalid zero credit");
        require(failed_whists==FailedWhists::SoleWhisterGentleman||failed_whists==FailedWhists::AllGentleman||failed_whists==FailedWhists::Individual,"invalid whist allocation");
        require(special_failure==SpecialFailure::Replace||special_failure==SpecialFailure::Maximum,"invalid special transition");
        require((prize_tie==Tie::Share||prize_tie==Tie::Clockwise)&&(crossing_tie==Tie::Share||crossing_tie==Tie::Clockwise),"invalid tie rule");
    }
};
inline int cap(const Rules& r){return r.kind==Kind::HardPiter?8:6;}
struct RaspasState {
    bool active=false,compulsory=false,special=false;
    int price=2; // price of NEXT passout
    int floor(const Rules& r)const{
        if(!active||r.kind==Kind::Leningradka)return 6;
        return r.kind==Kind::HardPiter&&price==8?8:7;
    }
    bool operator==(const RaspasState&)const=default;
};
enum class DealKind { Passout, Ordinary, Misere };
struct Deal {
    DealKind kind=DealKind::Passout;
    int declarer=-1,level=0;
    bool played=true,overcalled_misere=false;
    unsigned whisters=0; // physical participant bitmask
    std::array<int,4> tricks{};
};
struct Ledger {
    Points pool{},mountain{};
    Whists whists{}; // [creditor][debtor], exact twelfths
    bool operator==(const Ledger&)const=default;
};
inline bool inactive_dealer(const Rules& r,int p,int dealer){return r.participants==4&&p==dealer;}
inline void validate_deal(const Rules& r,const RaspasState& s,int dealer,const Deal& d){
    r.validate();
    require(dealer>=0&&dealer<r.participants,"invalid dealer");
    require(s.price==2||s.price==4||s.price==cap(r),"invalid passout price");
    require(!s.compulsory||(r.kind==Kind::Skak&&!s.active&&!s.special&&s.price==2),"invalid compulsory state");
    require(!s.special||(r.kind==Kind::Skak&&s.active),"invalid special failure state");
    require(s.active||s.price==2,"inactive passout progression");
    int n=r.participants,sum=0;
    for(int i=0;i<4;++i){
        require(d.tricks[i]>=0&&d.tricks[i]<=10&&(i<n||d.tricks[i]==0),"invalid trick count");sum+=d.tricks[i];
    }
    require(!(d.whisters&~all(n)),"invalid whister mask");
    if(d.kind==DealKind::Passout){
        require(d.played&&d.declarer==-1&&d.level==0&&!d.whisters&&!d.overcalled_misere&&sum==10,"invalid passout result");
        require(n!=4||d.tricks[dealer]<=2,"dealer can take at most two talon tricks");
        return;
    }
    require(!s.compulsory,"first Skak deal is compulsory passout");
    require(d.declarer>=0&&d.declarer<n&&!inactive_dealer(r,d.declarer,dealer),"invalid declarer");
    require(!(d.whisters&(1u<<d.declarer))&&(n!=4||!(d.whisters&(1u<<dealer))),"invalid whister seat");
    require(n!=4||d.tricks[dealer]==0,"dealer has no ordinary playing hand");
    if(d.kind==DealKind::Misere){
        require(d.played&&!d.whisters&&!d.overcalled_misere&&d.level==0&&sum==10,"invalid misere");
    }else{
        require(d.kind==DealKind::Ordinary&&d.level>=s.floor(r)&&d.level<=10,"contract below floor");
        require(!d.overcalled_misere||d.level>=9,"invalid misere overcall");
        require(d.played?(sum==10&&d.whisters!=0):(sum==0&&d.whisters==0),"invalid ordinary outcome");
    }
}
inline RaspasState transition(const Rules& r,const RaspasState& s,int dealer,const Deal& d){
    validate_deal(r,s,dealer,d);
    if(d.kind==DealKind::Passout)return {true,false,false,s.price==2?4:cap(r)};
    int under=d.kind==DealKind::Misere?d.tricks[d.declarer]:
        d.played?std::max(0,d.level-d.tricks[d.declarer]):0;
    if(r.kind==Kind::Skak&&under>0&&(d.kind==DealKind::Misere||d.overcalled_misere)){
        int next=2*std::min(under,3);
        if(r.special_failure==SpecialFailure::Maximum&&s.active)next=std::max(next,s.price);
        return {true,false,true,next};
    }
    if(!s.active)return s;
    if(d.kind==DealKind::Ordinary&&d.level>=s.floor(r)&&
        (!r.exit_requires_success||under==0)&&(!r.exit_requires_whist||d.played&&d.whisters))
        return {};
    return s;
}
inline Ledger deal_delta(const Rules& r,const RaspasState& s,int dealer,const Deal& d,const Points& mountain={}){
    validate_deal(r,s,dealer,d);Ledger l;
    int n=r.participants;
    for(int i=0;i<n;++i)require(mountain[i]>=0,"negative mountain");
    if(d.kind==DealKind::Passout){
        for(int i=0;i<n;++i){
            if(d.tricks[i])l.mountain[i]=s.price*d.tricks[i];
            else if(!inactive_dealer(r,i,dealer)||r.dealer_zero_credit){
                I reduce=r.zero==ZeroCredit::MountainThenPool?std::min<I>(s.price,mountain[i]/2):0;
                l.mountain[i]=-2*reduce;l.pool[i]=s.price-reduce;
            }
        }return l;
    }
    int dec=d.declarer,t=d.tricks[dec];
    if(d.kind==DealKind::Misere){
        if(t==0)l.pool[dec]=10;else l.mountain[dec]=20*t;
        return l;
    }
    int p=2*(d.level-5),stake=2*p;
    if(!d.played){l.pool[dec]=p;return l;}
    int under=std::max(0,d.level-t);
    if(under)l.mountain[dec]=stake*under;else l.pool[dec]=p;
    int count=std::popcount(d.whisters),def=10-t;
    int mult=under&&r.kind==Kind::Skak?2:1;
    std::vector<int> defenders;
    for(int k=1;k<n;++k){int i=(dec+k)%n;if(!inactive_dealer(r,i,dealer))defenders.push_back(i);}
    for(int i:defenders){
        I credit=stake*under;
        if(d.whisters&(1u<<i))credit+=stake*(count==1?def:d.tricks[i]);
        l.whists[i][dec]=unit*mult*credit;
    }
    if(under&&(r.failed_whists==FailedWhists::AllGentleman||
        (count==1&&r.failed_whists==FailedWhists::SoleWhisterGentleman))){
        I sum=l.whists[defenders[0]][dec]+l.whists[defenders[1]][dec];
        for(int i:defenders)l.whists[i][dec]=sum/2;
    }
    if(under&&n==4&&r.dealer_consolation)l.whists[dealer][dec]=unit*mult*stake*under;
    // Inferred ordinary liability rule, shared with the existing restricted
    // engine. Exceptional defence variants are not represented by Deal.
    int norm=d.level==6?4:d.level==7?2:1;
    if(count==2&&d.level<=7){
        for(int i:defenders)l.mountain[i]+=p*std::max(0,norm/2-d.tricks[i]);
    }else if(def<norm){
        int liable=count==1?std::countr_zero(d.whisters):defenders.back();
        l.mountain[liable]+=p*(norm-def);
    }
    return l;
}
inline void add(Ledger& a,const Ledger& b){
    for(int i=0;i<4;++i){
        a.pool[i]+=b.pool[i];a.mountain[i]+=b.mountain[i];
        for(int j=0;j<4;++j)a.whists[i][j]+=b.whists[i][j];
    }
}
inline unsigned extremum(const Points& a,int n,bool maximum){
    I best=a[0];unsigned out=1;
    for(int i=1;i<n;++i){
        if((maximum&&a[i]>best)||(!maximum&&a[i]<best)){best=a[i];out=1u<<i;}
        else if(a[i]==best)out|=1u<<i;
    }return out;
}
inline unsigned select_tie(unsigned mask,int n,Tie rule,int anchor){
    require((n==3||n==4)&&mask&&!(mask&~all(n))&&anchor>=0&&anchor<n,"invalid prize winners");
    require(rule==Tie::Share||rule==Tie::Clockwise,"invalid tie rule");
    if(rule==Tie::Share)return mask;
    for(int i=0;i<n;++i){int p=(anchor+i)%n;if(mask&(1u<<p))return 1u<<p;}
    throw std::logic_error("unreachable tie");
}
inline void prize(Whists& w,int n,unsigned winners,int bonus,Tie rule,int anchor){
    require(bonus>=0&&bonus<=1000000,"invalid bonus");
    winners=select_tie(winners,n,rule,anchor);
    I amount=unit*bonus/std::popcount(winners);
    for(int i=0;i<n;++i)if(winners&(1u<<i))
        for(int j=0;j<n;++j)if(!(winners&(1u<<j)))w[i][j]+=amount;
}
inline Points net_whists(const Whists& w,int n){
    require(n==3||n==4,"invalid participant count");
    Points out{};
    for(int i=0;i<n;++i)for(int j=0;j<n;++j)out[i]+=w[i][j]-w[j][i];
    return out;
}
inline Points final_scores(const Ledger& l,int n){
    require(n==3||n==4,"invalid participant count");
    I max_pool=*std::max_element(l.pool.begin(),l.pool.begin()+n);
    Points adjusted{};I sum=0;
    for(int i=0;i<n;++i){
        require(l.pool[i]>=0&&l.mountain[i]>=0,"negative final ledger");
        adjusted[i]=l.mountain[i]+2*(max_pool-l.pool[i]);sum+=adjusted[i];
    }
    auto out=net_whists(l.whists,n);
    // Common amnesty cancels from mean-minus-own; no intermediate rounding.
    for(int i=0;i<n;++i)out[i]+=10*(sum*(unit/n)-unit*adjusted[i]);
    return out;
}
struct Semester {
    Ledger ledger;
    unsigned pool_winners=0,mountain_winners=0;
    int first_dealer=0;
};
class SkakSession {
    Rules rules_;
    int initial_,dealer_;
    RaspasState state_{false,true,false,2};
    Ledger current_,total_;
    unsigned pool_winners_=0;
    std::vector<Semester> completed_;
    void finish_semester(){
        int anchor=(initial_+int(completed_.size()))%4;
        unsigned hills=select_tie(extremum(current_.mountain,4,false),4,rules_.prize_tie,anchor);
        prize(current_.whists,4,pool_winners_,rules_.pool_bonus,Tie::Share,anchor);
        prize(current_.whists,4,hills,rules_.mountain_bonus,Tie::Share,anchor);
        completed_.push_back({current_,pool_winners_,hills,anchor});
        add(total_,current_);
        current_={};pool_winners_=0;
        if(finished()){
            prize(total_.whists,4,extremum(total_.pool,4,true),rules_.pool_bonus,rules_.prize_tie,initial_);
            prize(total_.whists,4,extremum(total_.mountain,4,false),rules_.mountain_bonus,rules_.prize_tie,initial_);
            state_={};return;
        }
        dealer_=(initial_+int(completed_.size()))%4;state_={false,true,false,2};
    }
public:
    explicit SkakSession(Rules r,int first):rules_(r),initial_(first),dealer_(first){
        r.validate();require(r.kind==Kind::Skak&&first>=0&&first<4,"invalid Skak session");
        completed_.reserve(4);
    }
    const Rules& rules()const{return rules_;}
    int dealer()const{return dealer_;}
    const RaspasState& state()const{return state_;}
    const Ledger& current()const{return current_;}
    const Ledger& total()const{return total_;}
    const std::vector<Semester>& semesters()const{return completed_;}
    unsigned pool_winners()const{return pool_winners_;}
    bool finished()const{return completed_.size()==4;}
    void apply(const Deal& d){
        require(!finished(),"session finished");
        // Validate and derive before mutating; rejected input leaves state intact.
        auto delta=deal_delta(rules_,state_,dealer_,d,current_.mountain);
        auto next=transition(rules_,state_,dealer_,d);
        add(current_,delta);
        if(!pool_winners_){
            unsigned crossed=0;
            for(int i=0;i<4;++i)if(current_.pool[i]>=rules_.target)crossed|=1u<<i;
            if(crossed)pool_winners_=select_tie(crossed,4,rules_.crossing_tie,(dealer_+1)%4);
        }
        state_=next;
        if(pool_winners_&&!state_.active){finish_semester();return;}
        dealer_=(dealer_+1)%4;
    }
    Points scores()const{require(finished(),"session not finished");return final_scores(total_,4);}
};
}
