#include "misere_exposure.hpp"
#include "misere_selection.hpp"
#include "training.hpp"
#include <iostream>
using namespace pref;
void check(bool v){if(!v)throw std::runtime_error("exposure regression");}
int main(){
    for(int d=0;d<3;++d)for(int l=0;l<3;++l){
        check(misere_exposed(true,l,d,0)==(l!=d));
        check(misere_exposed(true,l,d,1));
        check(!misere_exposed(false,l,d,30));
    }
    // Real full post-discard deals. Expose defenders' current hands only.
    for(unsigned seed=1;seed<=12;++seed){
        std::mt19937_64 rng(seed);
        auto deal=misere_selection::selected_deal(16,seed%3,(seed/3)%3,rng);
        auto p=deal.position;auto original=p;Mask available=~Mask{0};
        std::array<Mask,seats> voids{};
        unsigned played=0;
        while(p.hand[0]|p.hand[1]|p.hand[2]){
            int who=p.next();InformationSet x;
            x.observer=who;x.leader=p.leader;x.declarer=p.declarer;x.trump=no_trump;x.misere=true;
            x.own=p.hand[who];x.unseen=available&~x.own;x.table=p.table;x.forbidden=voids;
            if(who==p.declarer)x.unseen&=~deal.discard;
            for(int i=0;i<seats;++i){x.remaining[i]=std::popcount(p.hand[i]);if(i!=p.declarer)x.forbidden[i]|=deal.talon;}
            std::array<Mask,seats> visible{};
            for(int i=0;i<seats;++i)if(i!=p.declarer)visible[i]=p.hand[i];
            if(misere_exposed(true,original.leader,p.declarer,played)){
                constrain_exposed_defenders(x,visible);
                for(int k=0;k<8;++k){auto w=sample(x,rng);
                    for(int i=0;i<seats;++i)if(i!=p.declarer)check(w.hand[i]==p.hand[i]);
                    if(who==p.declarer)check(w.hand==p.hand);
                }
                // The interface actively rejects accidentally published declarer cards.
                if(p.hand[p.declarer]){auto bad=visible;bad[p.declarer]=p.hand[p.declarer];bool rejected=false;
                    try{auto q=x;constrain_exposed_defenders(q,bad);}catch(const std::invalid_argument&){rejected=true;}check(rejected);}
            }
            int c=std::countr_zero(legal(p));
            if(!p.table.empty()&&c/ranks!=p.table[0]/ranks)voids[who]|=Mask{255}<<((p.table[0]/ranks)*ranks);
            available&=~bit(c);p=play(p,c).first;++played;
        }
        check(played==30);
    }
    // One observer, identical public defender masks, two possible declarer
    // hands/discards: sampling must allow both, not read the true discard.
    InformationSet x;x.misere=true;x.declarer=0;x.observer=x.leader=1;
    x.own=bit(0);x.unseen=bit(8)|bit(16)|bit(17)|bit(18);x.remaining={1,1,1};
    constrain_exposed_defenders(x,{0,bit(0),bit(8)});
    std::mt19937_64 rng(42);Mask possible=0;
    for(int i=0;i<128;++i){auto w=sample(x,rng);check(w.hand[2]==bit(8));possible|=w.hand[0];}
    check(possible==(bit(16)|bit(17)|bit(18)));
    std::cout<<"Exposure timing, exact public hands and concealed discard tests passed\n";
}
