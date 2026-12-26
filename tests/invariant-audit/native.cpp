#include "competitive.hpp"
#include "training.hpp"
#include "training_position.hpp"
#include <cmath>
#include "pulya_session.hpp"
#include <iostream>
#include <set>
#include <tuple>
#include <fstream>

using namespace pref;
namespace c=competitive;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
template<typename F> void reject(F f,const char* why){
    try{f();}catch(const std::invalid_argument&){return;}
    throw std::runtime_error(why);
}
// Independent card-by-card rules oracle: no use of engine legal() or winner().
Mask legal_oracle(Mask hand,int led,int trump){
    Mask follow=0,trumps=0;
    for(int k=0;k<32;k++)if(hand&(Mask{1}<<k)){
        if(k/8==led)follow|=Mask{1}<<k;
        if(k/8==trump)trumps|=Mask{1}<<k;
    }
    return led<0?hand:follow?follow:trumps?trumps:hand;
}
int winner_oracle(const std::vector<int>& trick,int led,int trump,int first){
    require(trick.size()==3,"oracle requires full trick");
    bool has_led=false;
    for(int card:trick)has_led|=card/8==led;
    if(!has_led&&trump==no_trump)led=trick.front()/8; // talon suit absent
    int best=-1,winning=-1;
    for(int i=0;i<3;i++){
        int s=trick[i]/8;
        int tier=s==trump?2:s==led?1:0;
        int value=10*tier+7-trick[i]%8;
        if(tier&&value>best){best=value;winning=i;}
    }
    require(winning>=0,"oracle could not find winner");
    return (first+winning)%3;
}
void partition(const Position& p,Mask dead,Mask completed,const std::array<int,3>& used){
    Mask seen=0;
    auto add=[&](Mask cards){require(!(seen&cards),"physical card overlap");seen|=cards;};
    add(dead);add(completed);
    for(int i=0;i<3;i++){
        add(p.hand[i]);require(std::popcount(p.hand[i])+used[i]==10,"seat capacity not conserved");
    }
    for(int card:p.table){require(card>=0&&card<32,"bad current card");add(Mask{1}<<card);}
    require(seen==~Mask{0},"deck loss");
}
int choose(Mask cards,std::mt19937_64& rng){
    int at=rng()%std::popcount(cards);
    while(at--)cards&=cards-1;
    return std::countr_zero(cards);
}
void checked_auction(int first,int minimum,std::uint64_t& states,std::uint64_t& edges,std::uint64_t& terminals){
    using Key=std::tuple<int,int,int,unsigned,unsigned,unsigned,bool>;
    std::set<Key> seen;
    std::vector<c::Auction> pending{c::Auction(first,minimum)};
    while(!pending.empty()){
        c::Auction a=pending.back();pending.pop_back();
        if(!seen.emplace(a.turn,a.high,a.owner,a.passed,a.spoken,a.misere_called,a.finished).second)continue;
        ++states;
        if(a.finished){
            ++terminals;
            require(a.owner<0?a.passed==7u:a.passed==(7u^(1u<<a.owner)),"terminal auction ownership inconsistent");
            for(int bid=-1;bid<=25;bid++)require(!a.allowed(bid),"post-terminal legal bid");
            reject([&]{auto b=a;b.say(-1);},"terminal accepted later action");
            if(a.owner>=0){
                require(a.contract_allowed(a.high),"winning contract not allowed");
                for(int bid=0;bid<a.high;bid++)require(!a.contract_allowed(bid),"contract below auction");
                require(!a.contract_allowed(a.high==c::misere_bid?16:c::misere_bid),"misere substitution");
            }
            continue;
        }
        require(a.turn>=0&&a.turn<3&&!(a.passed&(1u<<a.turn)),"passed seat returned to auction");
        require(a.allowed(-1)&&!a.allowed(-2)&&!a.allowed(26),"auction range or pass");
        for(int bid=-1;bid<=25;bid++)if(a.allowed(bid)){
            ++edges;
            auto b=a;b.say(bid);
            require((a.passed&b.passed)==a.passed&&b.high>=a.high,"nonmonotone auction history");
            if(bid<0)require(b.passed&(1u<<a.turn),"pass not registered");
            else{
                require(b.owner==a.turn&&b.high==bid,"bid ownership did not transfer");
                if(bid==a.high)require((a.turn-first+3)%3<(a.owner-first+3)%3,"equal bid violated priority");
            }
            pending.push_back(b);
        }
    }
}
void check_information(){
    std::uint64_t cases=0,worlds=0,draws=0,estimates=0;
    std::mt19937_64 rng(20261226);
    for(int actor=0;actor<3;actor++)for(int variant=0;variant<16;variant++){
        InformationSet x;
        x.observer=x.leader=actor;x.declarer=0;x.trump=no_trump;
        x.own=bit(0)|bit(8);x.unseen=bit(1)|bit(2)|bit(9)|bit(10)|bit(16)|bit(24);
        x.remaining={2,2,2};
        int a=(actor+1)%3,b=(actor+2)%3;
        if(variant&1)x.forbidden[a]|=bit(1);
        if(variant&2)x.forbidden[a]|=bit(9);
        if(variant&4)x.forbidden[b]|=bit(2);
        if(variant&8)x.forbidden[b]|=bit(16);
        // Independent exhaustively enumerated assignments of two cards per
        // opponent from six unknown cards; the remainder is unknown dead.
        std::set<std::array<Mask,3>> expected,actual;
        for(Mask ma=x.unseen;ma;ma=(ma-1)&x.unseen)if(std::popcount(ma)==2&&!(ma&x.forbidden[a])){
            Mask rest=x.unseen&~ma;
            for(Mask mb=rest;mb;mb=(mb-1)&rest)if(std::popcount(mb)==2&&!(mb&x.forbidden[b])){
                std::array<Mask,3> h{};h[actor]=x.own;h[a]=ma;h[b]=mb;expected.insert(h);
            }
        }
        PreparedSampler sampler(x);
        require(sampler.world_count()==expected.size(),"allocation count differed from independent support");
        for(std::uint64_t k=0;k<sampler.world_count();k++)
            require(actual.insert(sampler.at(k).hand).second,"duplicate exact world");
        require(actual==expected,"exact support mismatch");
        for(int k=0;k<32;k++){
            require(expected.contains(sampler.draw(rng).hand),"sample escaped support");++draws;
        }
        for(unsigned budget:{1u,8u,128u}){
            auto e=world_estimates(x,budget,20261226,0,true);
            require(e.worlds==std::min<std::uint64_t>(budget,expected.size())&&e.exact==(expected.size()<=budget),"wrong denominator or exact marker");
            Mask reported=0;
            for(auto& row:e.estimates){
                require(row.card>=0&&row.card<32&&!(reported&bit(row.card)),"duplicate or invalid estimate card");
                reported|=bit(row.card);
                require(std::accumulate(row.histogram.begin(),row.histogram.end(),0u)==e.worlds&&row.votes<=e.worlds&&row.zero==row.histogram[0],"estimate mass");
                double weighted=0;
                for(int t=0;t<=10;t++)weighted+=t*row.histogram[t];
                require(std::abs(row.mean-weighted/e.worlds)<1e-10,"reported mean differs from histogram");
            }
            require(reported==x.own&&(reported&bit(select_move(x,e.estimates,DecisionPolicy::VoteThenMean,0))),"missing or illegal recommendation");
            ++estimates;
        }
        ++cases;worlds+=expected.size();
    }
    // Closed training: changing only hidden opponent allocations must leave
    // actor's observation and deterministic estimate unchanged.
    for(int actor=0;actor<3;actor++)for(int mode=0;mode<=5;mode++){
        auto root=random_training_position(1234,2,mode,actor,0,0,6);
        auto alternate=root;
        std::swap(alternate.position.hand[(actor+1)%3],alternate.position.hand[(actor+2)%3]);
        auto x=training_projection(root,training_frame(root,{}));
        auto y=training_projection(alternate,training_frame(alternate,{}));
        require(x.own==y.own&&x.unseen==y.unseen&&x.remaining==y.remaining&&x.forbidden==y.forbidden&&x.table==y.table,"hidden-hand projection changed");
        auto a=world_estimates(x,8,42,0,true),b=world_estimates(y,8,42,0,true);
        require(a.worlds==b.worlds&&a.exact==b.exact&&a.estimates.size()==b.estimates.size(),"hidden estimate size changed");
        for(unsigned j=0;j<a.estimates.size();j++){
            auto& m=a.estimates[j];auto& n=b.estimates[j];
            require(m.card==n.card&&m.mean==n.mean&&m.votes==n.votes&&m.histogram==n.histogram,"hidden estimate changed");
        }
    }
    std::cout<<"PASS information invariants: "<<cases<<" independent supports / "<<worlds<<" exact allocations / "<<draws<<" sampled worlds / "<<estimates<<" budget checks; 18 hidden-hand permutation checks\n";
}
int main(int argc,char** argv){
    require(argc==2||argc==3,"provide terminal fixture and optional full-replay file");
    std::ofstream sequence;
    if(argc==3){sequence.open(argv[2]);require(bool(sequence),"sequence fixture open failed");}
    std::mt19937_64 rng(20261226);
    std::uint64_t deals=0,moves=0,illegal=0;
    for(unsigned seed=0;seed<64;seed++)for(int first=0;first<3;first++){
        auto d=table_deal(seed,first);
        require(std::popcount(d.talon)==2,"talon count");
        for(int i=0;i<3;i++)require(std::popcount(d.hands[i])==10,"initial hand count");
        for(int mode=0;mode<=5;mode++)for(int dec=0;dec<3;dec++){
            const int bid=c::rank(6,mode);
            Mask twelve=d.hands[dec]|d.talon;
            Mask dead=bit(choose(twelve,rng));dead|=bit(choose(twelve&~dead,rng));
            Position p=c::contract(d,dec,bid,dead);
            require(p.hand[dec]==(twelve&~dead)&&p.hand[(dec+1)%3]==d.hands[(dec+1)%3]&&p.hand[(dec+2)%3]==d.hands[(dec+2)%3],"pickup changed other seat");
            Mask completed=0;std::array<int,3> used{},tricks{};
            for(int i=0;i<30;i++){
                partition(p,dead,completed,used);
                int actor=(p.leader+int(p.table.size()))%3;
                require(p.next()==actor,"actor order");
                int led=p.table.empty()?-1:p.table.front()/8;
                Mask expected=legal_oracle(p.hand[actor],led,p.trump);
                require(legal(p)==expected&&expected,"wrong legal set");
                for(int k=0;k<32;k++)if(!(expected&bit(k))){
                    reject([&]{play(p,k);},"accepted illegal card");++illegal;
                }
                int card=choose(expected,rng);++used[actor];++moves;
                auto line=p.table;line.push_back(card);
                auto [q,increment]=play(p,card);
                require(q.hand[actor]==(p.hand[actor]&~bit(card))&&q.hand[(actor+1)%3]==p.hand[(actor+1)%3]&&q.hand[(actor+2)%3]==p.hand[(actor+2)%3],"move changed other cards");
                if(line.size()==3){int win=winner_oracle(line,led,p.trump,p.leader);
                    require(q.leader==win&&q.table.empty()&&increment==(win==dec),"wrong winner or trick award");
                    ++tricks[win];for(int c:line)completed|=bit(c);
                }else require(q.table==line&&q.leader==p.leader&&increment==0,"premature trick");
                p=q;
            }
            partition(p,dead,completed,used);
            require(!legal(p)&&p.table.empty()&&std::accumulate(tricks.begin(),tricks.end(),0)==10,"terminal count");
            ++deals;
        }
        for(auto convention:{c::Convention::Sochi,c::Convention::Rostov,c::Convention::Leningrad}){
            auto r=c::raspas(d,convention);
            Mask completed=0;std::array<int,3> used{},tricks{};
            for(int i=0;i<30;i++){
                partition(r.p,d.talon,completed,used);
                int actor=(r.p.leader+int(r.p.table.size()))%3;
                int led=i/3<2&&convention!=c::Convention::Rostov?r.talon[i/3]/8:r.p.table.empty()?-1:r.p.table.front()/8;
                Mask expected=legal_oracle(r.p.hand[actor],led,no_trump);
                require(c::legal_raspas(r)==expected&&expected,"raspas legal set");
                for(int k=0;k<32;k++)if(!(expected&bit(k))){
                    reject([&]{auto copy=r;c::play_raspas(copy,k);},"raspas accepted illegal card");++illegal;
                }
                int card=choose(expected,rng);++used[actor];++moves;
                auto line=r.p.table;line.push_back(card);int old_leader=r.p.leader;
                c::play_raspas(r,card);
                require(r.played==unsigned(i+1),"raspas move count");
                if(line.size()==3){
                    int win=winner_oracle(line,led,no_trump,old_leader);
                    require(r.last_winner==win&&r.last==line&&r.p.table.empty(),"raspas winner");
                    int next=(i+1<9&&convention!=c::Convention::Rostov)?first:win;
                    require(r.p.leader==next,"raspas next lead");
                    ++tricks[win];for(int c:line)completed|=bit(c);
                }
                require(r.tricks==tricks,"raspas trick count");
            }
            partition(r.p,d.talon,completed,used);
            require(!c::legal_raspas(r)&&std::accumulate(tricks.begin(),tricks.end(),0)==10,"raspas terminal");
            ++deals;
        }
    }
    std::cout<<"PASS card/move invariants: "<<deals<<" complete generated deals, "<<moves<<" moves, "<<illegal<<" illegal-card rejections\n";
    std::uint64_t states=0,edges=0,terminals=0;
    for(int first=0;first<3;first++)for(int min:{0,5,10})checked_auction(first,min,states,edges,terminals);
    std::cout<<"PASS auction invariants: "<<states<<" configuration-tagged reachable states, "<<edges<<" legal transitions, "<<terminals<<" terminal states\n";

    check_information();

    // A real, reproducible sequence of Leningrad passouts: native policy
    // plays each legal move, streak and prior mountains carry forward.
    c::Ledger total{};
    bool evidence=false;
    for(unsigned i=0;i<256;i++){
        int first=i%3,streak=std::min(i,2u);
        auto r=c::raspas(table_deal(1000+i,first),c::Convention::Leningrad);
        std::vector<int> history;
        while(r.played<30){
            int card=c::raspas_bot(c::raspas_view(r));
            history.push_back(card);c::play_raspas(r,card);
        }
        const auto raw=c::raspas_settlement(r,streak,total.mountain);
        const auto applied=pulya::apply_without_target(total,raw);
        if(sequence.is_open()){
            sequence<<1000+i<<' '<<first<<' '<<streak;
            for(int v:total.mountain)sequence<<' '<<v;
            for(int v:history)sequence<<' '<<v;
            sequence<<'\n';require(bool(sequence),"sequence fixture write failed");
        }
        if(std::any_of(raw.mountain.begin(),raw.mountain.end(),[](int m){return m<0;})){
            std::ofstream out(argv[1]);
            out<<1000+i<<' '<<first<<' '<<streak;
            for(int v:total.mountain)out<<' '<<v;
            for(int v:history)out<<' '<<v;
            out<<'\n';
            require(bool(out),"fixture write failed");
            std::cout<<"FINDING INV-18: real Leningrad passout #"<<i+1<<" seed="<<1000+i<<" first="<<first<<" streak="<<streak
                <<" priorMountain="<<total.mountain[0]<<","<<total.mountain[1]<<","<<total.mountain[2]
                <<" tricks="<<r.tricks[0]<<","<<r.tricks[1]<<","<<r.tricks[2]
                <<" rawMountain="<<raw.mountain[0]<<","<<raw.mountain[1]<<","<<raw.mountain[2]
                <<" afterMountain="<<applied.after.mountain[0]<<","<<applied.after.mountain[1]<<","<<applied.after.mountain[2]<<"\n";
            evidence=true;break;
        }
        total=applied.after;
    }
    require(evidence,"did not reproduce Leningrad mountain credit");

    // Diagnostic only: the low-level scoring helper depends on terminal
    // callers. Expose that precondition before new automated call sites.
    auto invalid=c::settlement(0,c::rank(6,0),6,{11,0,0},true,c::Convention::Sochi);
    std::cout<<"RISK INV-16: unchecked settlement helper accepts 11 tricks: pool="<<invalid.pool[0]<<"\n";
}
