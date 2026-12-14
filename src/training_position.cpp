#include "training_position.hpp"
#include "table_game.hpp"
#include "training.hpp"
#include <numeric>

namespace pref {
namespace {
void require(bool ok,const char* message){if(!ok)throw std::invalid_argument(message);}
bool seat(int value){return value>=0&&value<seats;}
Mask suit_mask(int suit){return Mask{255}<<(suit*ranks);}
Mask card(int value){require(value>=0&&value<deck,"invalid card");return bit(value);}
Mask include(Mask seen,Mask more){require(!(seen&more),"card appears more than once");return seen|more;}
int completed(const std::array<int,seats>& tricks){return std::accumulate(tricks.begin(),tricks.end(),0);}
competitive::Raspas raspas_frame(const TrainingPosition& source,const TrainingFrame& frame){
    competitive::Raspas r;
    r.p=frame.position;r.first=source.first;r.tricks=frame.tricks;
    r.played=3*completed(frame.tricks)+r.p.table.size();
    r.convention=static_cast<competitive::Convention>(source.convention);
    r.talon={source.talon[0],source.talon[1]};
    return r;
}
int led(const TrainingPosition& source,const TrainingFrame& frame){
    if(source.mode==-1)return competitive::led_suit(raspas_frame(source,frame));
    return frame.position.table.empty()?-1:frame.position.table.front()/ranks;
}
void observe(TrainingFrame& frame,int actor,int lead,int value,int trump){
    if(lead<0||value/ranks==lead)return;
    frame.voids[actor]|=suit_mask(lead);
    if(trump!=no_trump&&value/ranks!=trump)frame.voids[actor]|=suit_mask(trump);
}
void step(const TrainingPosition& source,TrainingFrame& frame,int value){
    auto& p=frame.position;
    require(training_legal(source,frame)&card(value),"illegal training move");
    observe(frame,p.next(),led(source,frame),value,p.trump);
    if(source.mode==-1){
        auto r=raspas_frame(source,frame);
        competitive::play_raspas(r,value);
        frame.tricks=r.tricks;
        if(!r.last.empty()){
            frame.last=r.last;frame.last_leader=r.last_leader;frame.last_winner=r.last_winner;
        }
        p=std::move(r.p);
    }else{
        auto q=play(p,value).first;
        if(q.table.empty()){
            frame.last=p.table;frame.last.push_back(value);frame.last_leader=p.leader;frame.last_winner=q.leader;
            ++frame.tricks[q.leader];
        }
        p=std::move(q);
    }
    frame.played|=bit(value);
}
void verify_prefix(const TrainingPosition& s,TrainingFrame& frame,Mask table){
    if(s.recorded_prefix.empty())return;
    require(s.recorded_prefix.size()==std::size_t(3*completed(s.tricks)),"history and trick totals disagree");
    Mask history=0;
    for(int value:s.recorded_prefix)history=include(history,card(value));
    require(history==s.played,"history and played-card inventory disagree");

    std::vector<int> line=s.recorded_prefix;
    line.insert(line.end(),s.position.table.begin(),s.position.table.end());
    // Reconstruct owners from chronology using only the cards already played.
    // Trick winners do not depend on cards left in a hand.
    TrainingFrame order;
    order.position=s.position;order.position.hand={};order.position.table.clear();order.position.leader=s.first;
    auto initial=order;
    initial.position.hand=s.position.hand;
    for(int value:line){
        int actor=order.position.next();
        initial.position.hand[actor]|=bit(value);
        order.position.hand[actor]=bit(value);
        step(s,order,value);
    }
    validate(initial.position);
    for(int value:line)step(s,initial,value);
    require(initial.position.hand==s.position.hand&&initial.position.table==s.position.table&&
        initial.position.leader==s.position.leader&&initial.tricks==s.tricks&&initial.played==(s.played|table),
        "reconstructed position disagrees with leader, hands or tricks");
    frame.last=initial.last;frame.last_leader=initial.last_leader;frame.last_winner=initial.last_winner;
    for(int actor=0;actor<seats;++actor)frame.voids[actor]|=initial.voids[actor];
}
}

TrainingPosition random_training_position(std::uint64_t seed,int cards,int mode,int first,int declarer,int convention,int level){
    require(seat(first)&&seat(declarer)&&mode>=-1&&mode<=5,"invalid random training setup");
    TrainingPosition s;
    s.first=first;s.mode=mode;s.convention=convention;s.level=level;
    if(mode==-1){
        require(cards==10,"raspas requires a full deal and talon");
        auto deal=table_deal(seed,first);
        s.position.hand=deal.hands;s.talon={deal.own_order[10],deal.own_order[11]};
        s.discard=deal.talon;
    }else{
        s.position=training_deal(seed,cards,std::min(mode,no_trump),mode==5);
        Mask absent=~(s.position.hand[0]|s.position.hand[1]|s.position.hand[2]);
        if(cards==10)s.discard=absent;else s.public_out=absent;
    }
    s.position.leader=first;s.position.declarer=declarer;
    return s;
}

TrainingFrame training_frame(const TrainingPosition& s,const std::vector<int>& line){
    const auto& p=s.position;
    require(seat(s.first)&&s.mode>=-1&&s.mode<=5&&s.convention>=0&&s.convention<=2&&(s.level==0||(s.level>=6&&s.level<=10)),
        "invalid mode, first hand, contract level or convention");
    require(p.trump==(s.mode<0?no_trump:std::min(s.mode,no_trump))&&p.misere==(s.mode==5),"contract rules disagree");
    require(s.whist_mask>=-1&&s.whist_mask<8,"invalid whist participants");
    if(s.whist_mask!=-1){
        require(seat(p.declarer),"invalid declarer");
        if(s.mode>=0&&s.mode<5)
            require(s.level>=6&&s.whist_mask>0&&!(s.whist_mask&(1<<p.declarer)),"whist needs at least one defender and excludes the declarer");
        else require(s.whist_mask==0,"whist is unavailable in misere or raspas");
    }
    if(s.mode==-1){
        require(p.table.size()<seats&&seat(p.leader)&&seat(p.declarer),"invalid raspas table");
        Position before=p;
        for(std::size_t i=0;i<p.table.size();++i){
            int owner=(p.leader+i)%seats;
            before.hand[owner]=include(before.hand[owner],card(p.table[i]));
        }
        before.table.clear();
        validate(before);
    }else validate(p);
    for(int tricks:s.tricks)require(tricks>=0&&tricks<=10,"invalid trick total");
    int previous=completed(s.tricks);
    int rounds=std::popcount(p.hand[p.next()]);
    require(rounds+previous<=10&&rounds+previous>0&&std::popcount(s.played)==3*previous,"inconsistent trick totals and played cards");
    require(previous!=0||p.leader==s.first,"first trick on wrong leader");
    require(rounds+previous==10?(std::popcount(s.discard)==2&&!s.public_out):!s.discard,
        "full deals require two talon or discarded cards; short deals require public out-of-play cards");
    Mask table=0,known=0;
    for(int c:p.table)table|=card(c);
    for(int c:s.talon)known=include(known,card(c));
    if(s.mode==-1){
        require(rounds+previous==10&&s.talon.size()==2&&s.discard==known,"raspas requires the ordered pair of talon cards");
        require(!previous||!s.recorded_prefix.empty(),"raspas intermediate positions require verified history");
    }else require(s.talon.empty(),"talon order applies only to raspas");
    Mask all=include(include(include(s.played,table),s.public_out),s.discard);
    for(Mask hand:p.hand)all=include(all,hand);
    require(all==~Mask{0},"missing cards");
    TrainingFrame frame;
    frame.position=p;frame.tricks=s.tricks;frame.voids=s.voids;frame.played=s.played|table;

    // Check table plays with the actual led suit, including talon-led raspas.
    auto current=frame;
    current.position.table.clear();current.played=s.played;
    for(std::size_t i=0;i<p.table.size();++i)current.position.hand[(p.leader+i)%seats]|=card(p.table[i]);
    for(int c:p.table)step(s,current,c);
    frame.voids=current.voids;
    verify_prefix(s,frame,table);
    for(int actor=0;actor<seats;++actor){
        for(int suit=0;suit<suits;++suit){
            Mask mask=suit_mask(suit);
            require(!(s.voids[actor]&mask)||(s.voids[actor]&mask)==mask,"void constraint must name an entire suit");
        }
        require(!(frame.position.hand[actor]&frame.voids[actor]),"public void conflicts with remaining cards");
    }
    for(int c:line)step(s,frame,c);
    return frame;
}

Mask training_legal(const TrainingPosition& s,const TrainingFrame& frame){
    return s.mode==-1?competitive::legal_raspas(raspas_frame(s,frame)):legal(frame.position);
}

Mask training_visible_out(const TrainingPosition& s,const TrainingFrame& frame,int observer){
    require(seat(observer),"invalid observer");
    if(s.mode!=-1)return s.public_out|(!s.unknown_synthetic_discard&&observer==s.position.declarer?s.discard:0);
    if(competitive::rostov(static_cast<competitive::Convention>(s.convention)))return 0;
    int trick=completed(frame.tricks);
    return bit(s.talon[0])|(trick>0?bit(s.talon[1]):0);
}

InformationSet training_projection(const TrainingPosition& s,const TrainingFrame& frame){
    require(s.mode!=-1,"raspas has a separate three-player objective");
    const auto& p=frame.position;
    InformationSet x;
    x.observer=p.next();x.leader=p.leader;x.declarer=p.declarer;x.trump=p.trump;x.misere=p.misere;
    x.own=p.hand[x.observer];x.table=p.table;x.forbidden=frame.voids;
    x.unseen=~(frame.played|training_visible_out(s,frame,x.observer)|x.own);
    for(int actor=0;actor<seats;++actor)x.remaining[actor]=std::popcount(p.hand[actor]);
    return x;
}
}
