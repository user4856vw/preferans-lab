// Alexandrov & Erik (1994), P1/P2 diagnostic audit.
// No source percentages become strategic constants.
#include "contract_order.hpp"
#include <iostream>
#include <iomanip>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
using namespace pref;
namespace c=pref::competitive;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
std::uint64_t C(unsigned n,unsigned k){
    if(k>n)return 0;
    std::uint64_t r=1;for(unsigned i=1;i<=k;++i)r=r*(n-i+1)/i;return r;
}
double marginal(const c::Ledger& l,int i,bool doubled){
    int a=(i+1)%3,b=(i+2)%3;
    return (10.0*((doubled?2:1)*(2*l.pool[i]-l.pool[a]-l.pool[b])+l.mountain[a]+l.mountain[b]-2*l.mountain[i]))/3
      +l.whists[i][a]+l.whists[i][b]-l.whists[a][i]-l.whists[b][i];
}
int main(){
    std::cout<<std::fixed<<std::setprecision(8);
    // Table 3 p47, Table 10 p63: columns three/four players.
    // These are recommended thresholds, not derivations in the source.
    constexpr int decl3[]={80,83,85,86},decl4[]={83,85,87,88};
    constexpr int bid3[]={69,65,59,54,50},bid4[]={76,72,67,60,55};
    for(int l=6;l<=10;++l)std::cout<<"T10 level="<<l<<" published3="<<bid3[l-6]<<" published4="<<bid4[l-6]<<"\n";
    for(int co=0;co<3;++co)for(int l=7;l<=10;++l){
        auto conv=static_cast<c::Convention>(co);
        int a=c::rank(l-1,0),b=c::rank(l,0);
        // Special two-outcome model: T=L-1 or L. Both contracts played,
        // exactly one whister. No claims about bidding/pass alternative.
        int d0=c::single_whist_score3(b,l-1,conv)-c::single_whist_score3(a,l-1,conv);
        int d1=c::single_whist_score3(b,l,conv)-c::single_whist_score3(a,l,conv);
        require(d0<0&&d1>0,"two-outcome sign");
        double p=-double(d0)/(d1-d0);
        std::cout<<"T3 co="<<co<<" level="<<l<<" printed3="<<decl3[l-7]<<" printed4="<<decl4[l-7]<<" break_even="<<100*p<<" delta_fail3="<<d0<<" delta_make3="<<d1<<"\n";
        // Full distribution sensitivity: enumerate actual score differences
        // at every feasible trick total, not just adjacent outcomes.
        for(int t=0;t<=10;++t){
            int d=c::single_whist_score3(b,t,conv)-c::single_whist_score3(a,t,conv);
            require(std::abs(c::single_whist_score3(b,t,conv)/3.0-marginal(c::settlement(0,b,2,{t,10-t,0},true,conv),0,c::leningrad(conv)))<1e-8,"marginal differential");
            std::cout<<"T3_DELTA co="<<co<<" level="<<l<<" tricks="<<t<<" delta3="<<d<<"\n";
        }
    }
    // Tables 5/6 pp49-50: at least one / both among k useful cards.
    constexpr int t5[]={26,34,41,48,55,61,66,71,76,80,84,88,91,93,95,97};
    constexpr double t6[]={1.3,2.6,4.3,6.5,9,12,16,19,24,29,33};
    unsigned pairs=0;
    for(unsigned k=0;k<=22;++k){
        unsigned one=0,both=0,n=0;
        for(unsigned i=0;i<22;++i)for(unsigned j=i+1;j<22;++j){
            ++n;one+=i<k||j<k;both+=i<k&&j<k;
        }
        require(n==231&&one==231-C(22-k,2)&&both==C(k,2),"pickup census mismatch");
        pairs+=n;
        if(k>=3&&k<=18)std::cout<<"T5 k="<<k<<" printed="<<t5[k-3]<<" exact="<<100.0*one/n<<" count="<<one<<"\n";
        if(k>=3&&k<=13)std::cout<<"T6 k="<<k<<" printed="<<t6[k-3]<<" exact="<<100.0*both/n<<" count="<<both<<"\n";
    }
    // Table 13 p108: historical third raspas, three players, six
    // mountain points per trick, clean players subtract twelve points
    // (two tricks per p107). Compare historical rule vs current ledger.
    constexpr int NA=9999;
    constexpr int book[3][11]={
        {NA,140,80,20,-40,-100,-160,-220,-280,NA,NA},
        {280,100,40,-20,-80,-140,-200,-260,-320,-380,NA},
        {240,NA,NA,NA,NA,NA,NA,NA,NA,NA,-480}};
    unsigned n13=0,sourceMismatch=0,engineMismatch=0;
    for(int x=0;x<=10;++x)for(int y=0;y<=10-x;++y){
        int z=10-x-y,clean=(x==0)+(y==0)+(z==0);
        c::Ledger historic;c::Raspas r;r.convention=c::Convention::Leningrad;r.tricks={x,y,z};
        for(int i=0;i<3;++i)historic.mountain[i]=r.tricks[i]?6*r.tricks[i]:-12;
        auto actual=c::raspas_settlement(r,2,{100,100,100});
        double ref=marginal(historic,0,true),current=marginal(actual,0,true);
        require(book[clean][x]!=NA,"unexpected source cell");
        sourceMismatch+=std::abs(ref-book[clean][x])>1e-8;engineMismatch+=std::abs(ref-current)>1e-8;++n13;
        std::cout<<"T13 tricks="<<x<<","<<y<<","<<z<<" clean="<<clean<<" published="<<book[clean][x]<<" historical="<<ref<<" current="<<current<<"\n";
    }
    require(n13==66,"raspas census");
    // Table 14 p109, three players, historical Leningrad context.
    // Compare against the actual single-whist marginal, not full pulya.
    constexpr int levels[]={7,8,9,7,7,7,7},tricks[]={7,8,9,6,5,4,3};
    constexpr double values[]={29.3,56,90.6,-101.3,-178.6,-256,-333.3};
    for(int i=0;i<7;++i)std::cout<<"T14 level="<<levels[i]<<" tricks="<<tricks[i]<<" published="<<values[i]<<" current="<<c::single_whist_score3(c::rank(levels[i],0),tricks[i],c::Convention::Leningrad)/3.0<<"\n";
    std::cout<<"T14 misere published=133.3 current="<<marginal(c::settlement(0,c::misere_bid,0,{0,5,5},true,c::Convention::Leningrad),0,true)<<"\n";
    // P2 singleton 8*: free defender lead transfer; 7 must remain
    // unseen. Known discarded suit cards are above 8. No shedding:
    // all unseen ranks with the defender holding 7. One shedding:
    // other defender holds exactly one higher card, removable off-suit.
    // This is a limited source-pattern census, NOT a full misere solver.
    constexpr double noDrop[]={.3,1.08,2.8},oneDrop[]={4.9,11.9,24.5};
    for(unsigned d=0;d<=2;++d){
        unsigned k=7-d;std::uint64_t all=0,no=0,one=0;unsigned ni=0,oi=0;
        for(unsigned a=0;a<(1u<<k);++a){
            unsigned j=std::popcount(a);auto w=C(20-k,10-j);all+=w;
            // low bit represents 7; complement holds remaining ranks.
            unsigned other=(a&1)?k-j:j;
            if(other==0){no+=w;++ni;}
            if(other<=1){one+=w;++oi;}
        }
        require(all==184756,"misere conditional mass");
        std::cout<<"T7_T8 singleton8 discarded="<<d<<" printed_no="<<noDrop[d]<<" printed_one="<<oneDrop[d]<<" iid_no="<<100.0*ni/(1u<<k)<<" iid_one="<<100.0*oi/(1u<<k)<<" capacity_no="<<100.0*no/all<<" capacity_one="<<100.0*one/all<<"\n";
    }
    std::cout<<"P1P2_SUMMARY pickup_pairs="<<pairs<<" raspas_cases="<<n13<<" source_mismatch="<<sourceMismatch<<" current_mismatch="<<engineMismatch<<"\n";
    std::cout<<"ERIK_NEXT_PASS\n";
}
