#include "pickup_advice.hpp"
#include "competitive.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <map>
#include <numeric>
#include <set>
#include <tuple>
#include <stdexcept>

namespace pref::pickup {
namespace {
namespace c=competitive;
using Dist=std::array<double,11>;
void check(bool b,const char* why){if(!b)throw std::logic_error(why);}
std::uint64_t binom(int n,int k){if(k<0||k>n)return 0;std::uint64_t a=1;for(int j=1;j<=k;++j)a=a*(n-j+1)/j;return a;}
// B3 isolated-suit lookup: extracted from tests/trick_tables_b3.cpp
// at 7676c701. It is a candidate generator, NEVER a whole-hand probability.
using SuitDist=std::array<double,9>;
struct Entry{std::array<std::array<SuitDist,2>,2> h{};}; // lead, model
// In this isolated-suit game exhausted hands skip; no ruffs, entries or
// outside-suit tempo. Declarer (seat 0) maximizes, defenders minimize.
// Rank zero is strongest (PreferansLab encoding).
int solve(std::array<unsigned,3> h,int leader);
int trick(std::array<unsigned,3> h,int leader,int step,int winner,int best){
 if(step==3)return (winner==0)+solve(h,winner);
 int p=(leader+step)%3;
 if(!h[p])return trick(h,leader,step+1,winner,best);
 int val=p==0?-1:9;
 for(unsigned m=h[p];m;m&=m-1){int r=std::countr_zero(m);auto a=h;a[p]^=1u<<r;
  int q=trick(a,leader,step+1,r<best?p:winner,std::min(r,best));
  val=p==0?std::max(val,q):std::min(val,q);
 }return val;
}
int solve(std::array<unsigned,3> h,int leader){
 if(!h[0])return 0;
 if(!(h[1]|h[2]))return std::popcount(h[0]);
 while(!h[leader])leader=(leader+1)%3;
 return trick(h,leader,0,-1,8);
}
class Table{
 std::array<int,65536> idx;
 std::vector<Entry> rows;
public:
 uint64_t partitions=0;
 Table(){
  idx.fill(-1);rows.reserve(3072);
  for(unsigned own=0;own<256;++own)for(unsigned dead=0;dead<256;++dead){
   if((own&dead)||std::popcount(dead)>2)continue;
   unsigned unknown=255^(own|dead);int u=std::popcount(unknown);Entry e;
   // Count integer masses exactly, then divide once per bin. Both
   // distributions have exact combinatorial denominators. In particular
   // deterministic outcomes must equal 1, not a sum of rounded fractions.
   std::array<std::array<std::array<uint64_t,9>,2>,2> counts{};
   const std::array<uint64_t,2> denom{uint64_t(1)<<u,binom(20,10)};
   for(unsigned a=unknown;;a=(a-1)&unknown){
    unsigned b=unknown^a;uint64_t w=binom(20-u,10-std::popcount(a));
    for(int l=0;l<2;++l){int t=solve({own,a,b},l?0:1);check(t>=0&&t<=std::popcount(own),"suit result");++counts[l][0][t];counts[l][1][t]+=w;}
    ++partitions;if(!a)break;
   }
   for(int l=0;l<2;++l)for(int m=0;m<2;++m){
    check(std::accumulate(counts[l][m].begin(),counts[l][m].end(),uint64_t(0))==denom[m],"exact table mass");
    for(int t=0;t<9;++t)e.h[l][m][t]=double(counts[l][m][t])/double(denom[m]);
   }
   idx[own*256+dead]=rows.size();rows.push_back(e);
  }
  check(rows.size()==3072,"table size");
  for(int m=0;m<2;++m)for(int l=0;l<2;++l){
   check(at(1,0,l,m)[1]==1,"ace");check(at(0,0,l,m)[0]==1,"empty");
   // Every uninterrupted top-card run wins all its cards regardless of lead.
   // Preserve the exact equality test for genuinely deterministic outcomes.
   for(unsigned n=0;n<=8;++n){
    unsigned own=(1u<<n)-1;
    for(unsigned dead=0;dead<256;++dead)if(!(own&dead)&&std::popcount(dead)<=2)
     check(at(own,dead,l,m)[n]==1,"top-run certificate");
   }
  }
 }
 const SuitDist& at(unsigned own,unsigned dead,int lead,int model)const{int i=idx.at(own*256+dead);check(i>=0,"invalid lookup");return rows[i].h[lead][model];}
 size_t size()const{return rows.size();}
 size_t bytes()const{return sizeof(idx)+rows.capacity()*sizeof(Entry);}
};
Dist distribution(const Table& table,Mask twelve,Mask discard,int lead,int model){
 Dist h{};h[0]=1;Mask own=twelve&~discard;
 for(int s=0;s<4;++s){auto& a=table.at((own>>(8*s))&255,(discard>>(8*s))&255,lead,model);Dist b{};
  for(int i=0;i<=10;++i)for(int j=0;j<=8&&i+j<=10;++j)b[i+j]+=h[i]*a[j];h=b;}
 check(std::abs(std::accumulate(h.begin(),h.end(),0.)-1)<1e-9,"convolution mass");return h;
}
double mean(const Dist& h){double x=0;for(int t=0;t<=10;++t)x+=t*h[t];return x;}
double tail(const Dist& h,int t){return std::accumulate(h.begin()+t,h.end(),0.);}

Mask canonical(Mask twelve,Mask discard){
    Mask d=0;
    for(int s=0;s<4;++s)for(int r=0;r<8;){
        if(!(twelve&bit(8*s+r))){++r;continue;}
        int first=r;
        while(r<8&&(twelve&bit(8*s+r)))++r;
        int n=0;for(int k=first;k<r;++k)n+=bool(discard&bit(8*s+k));
        for(int k=r-n;k<r;++k)d|=bit(8*s+k);
    }
    return d;
}
int cash_lower(Mask twelve,Mask discard,int leader,int mode){
    if(leader!=0||mode==5)return 0;
    Mask own=twelve&~discard,unknown=~twelve;
    auto winners=[&](int suit){
        int n=0;for(int r=0;r<8;++r){Mask x=bit(8*suit+r);if(unknown&x)break;if(own&x)++n;}return n;
    };
    int n=mode==4?0:winners(mode);
    if(mode!=4&&n<std::popcount(unknown&(Mask{255}<<(8*mode))))return n;
    for(int s=0;s<4;++s)if(s!=mode)n+=winners(s);
    return n;
}
using Key=std::pair<int,Mask>;
struct Candidate {Key key;int lower;Row row;unsigned done=0;};
void validate_request(const Request& r){
    if(std::popcount(r.twelve)!=12||std::popcount(r.required)>2||
       (r.required&~r.twelve)||r.leader<0||r.leader>=3||!r.allowed||
       (r.allowed&~((bit(26))-1))||
       ((r.allowed&bit(c::misere_bid))&&r.allowed!=bit(c::misere_bid)))
        throw std::invalid_argument("invalid public pickup request");
}
std::vector<Mask> legal_pairs(const Request& r){
    std::vector<Mask> out;
    for(Mask a=r.twelve;a;a&=a-1)for(Mask b=a&(a-1);b;b&=b-1){
        Mask d=bit(std::countr_zero(a))|bit(std::countr_zero(b));
        if((d&r.required)==r.required)out.push_back(d);
    }
    return out;
}
std::vector<Candidate> catalogue(const Request& r,const std::vector<Mask>& raw){
    std::vector<Candidate> out;
    // Do not canonicalize a user's specified card away. Rank-equivalence
    // reduction applies only when neither discard card has been specified.
    auto normalize=[&](Mask d){return r.required?d:canonical(r.twelve,d);};
    std::set<Mask> unique;for(Mask d:raw)unique.insert(normalize(d));
    std::map<int,int> first;
    for(int b=0;b<=c::last_bid;++b)if(r.allowed&bit(b))first.try_emplace(c::mode(b),b);
    auto add=[&](int m,Mask d){
        d=normalize(d);Key k{m,d};
        if(std::none_of(out.begin(),out.end(),[&](const Candidate& x){return x.key==k;}))
            out.push_back({k,cash_lower(r.twelve,d,r.leader,m),Row{m,d},0});
    };
    if(first.contains(5)){
        // Separate misere policy: rank-gap shortlist, not ordinary B3
        // cashability. DD minimizes declarer's tricks in misere.
        auto ds=std::vector<Mask>(unique.begin(),unique.end());
        std::sort(ds.begin(),ds.end(),[&](Mask a,Mask b){
            return std::pair{misere_selection::rank_gaps(r.twelve&~a,~r.twelve),a}<
                   std::pair{misere_selection::rank_gaps(r.twelve&~b,~r.twelve),b};
        });
        Mask base=c::discard_bot(r.twelve,c::misere_bid,r.analysis_seed);
        if((base&r.required)==r.required)add(5,base);
        for(Mask d:ds){if(out.size()>=6)break;add(5,d);}
        return out;
    }
    // Same four restricted/exhaustive, uniform/capacity candidates as B3.
    // For constrained pairs evaluate only pairs containing the chosen cards.
    static const Table table;
    std::array<Mask,4> analytic{};
    std::set<Mask> restricted;
    std::array<std::vector<int>,4> h;
    for(Mask a=r.twelve;a;a&=a-1){int k=std::countr_zero(a);h[k/8].push_back(k);}
    for(auto& x:h)std::reverse(x.begin(),x.end());
    for(int s=0;s<4;++s)if(!h[s].empty()){
        if(h[s].size()>=2)restricted.insert(bit(h[s][0])|bit(h[s][1]));
        for(int t=s+1;t<4;++t)if(!h[t].empty())restricted.insert(bit(h[s][0])|bit(h[t][0]));
    }
    for(int j=0;j<4;++j){
        double best=-1;Mask best_d=0;
        for(Mask d:raw){
            if(j<2&&!r.required&&!restricted.contains(d))continue;
            double v=mean(distribution(table,r.twelve,d,r.leader==0,j%2));
            if(v>best||(v==best&&d<best_d)){best=v;best_d=d;}
        }
        check(best_d!=0,"empty analytical discard set");analytic[j]=normalize(best_d);
    }
    for(auto [m,bid]:first){
        Mask base=c::discard_bot(r.twelve,bid,r.analysis_seed);
        if((base&r.required)!=r.required){
            base=*std::max_element(unique.begin(),unique.end(),[&](Mask a,Mask b){
                return std::pair{c::strength(r.twelve&~a,m),~a}<std::pair{c::strength(r.twelve&~b,m),~b};});
        }
        base=normalize(base);add(m,base);
        for(Mask d:analytic)add(m,d);
        std::tuple<int,int,Mask> best{-1,-1,0};Mask chosen=0;
        for(Mask d:unique)if(d!=base){
            auto q=std::tuple{c::strength(r.twelve&~d,m),cash_lower(r.twelve,d,r.leader,m),~d};
            if(!chosen||q>best){best=q;chosen=d;}
        }
        if(chosen)add(m,chosen);
    }
    return out;
}
}

struct Search::Impl {
    Request request;
    std::vector<Candidate> candidates;
    std::array<int,20> rest{};
    std::mt19937_64 rng;
    std::vector<Mask> draws;
    std::set<Mask> distinct;
    unsigned legal_discards=0,dd_requests=0,completed=0;
    explicit Impl(Request r):request(r),rng(r.analysis_seed){
        validate_request(r);auto pairs=legal_pairs(r);legal_discards=pairs.size();
        candidates=catalogue(r,pairs);
        check(!candidates.empty()&&candidates.size()<=30,"candidate census");
        unsigned i=0;for(Mask m=~r.twelve;m;m&=m-1)rest[i++]=std::countr_zero(m);
        check(i==20,"unseen deck size");
    }
};
Search::Search(Request r):impl(std::make_unique<Impl>(r)){}
Search::~Search()=default;
Result Search::advance(unsigned n,const std::function<bool()>& cancelled){
    auto& x=*impl;
    if(n<1||n>128||n<x.completed)throw std::invalid_argument("invalid sample look");
    auto checkpoint=[&](){if(cancelled&&cancelled())throw std::runtime_error("pickup analysis cancelled");};
    while(x.draws.size()<n){
        checkpoint();auto a=x.rest;Mask w=0;
        for(int j=0;j<10;++j){
            int index;
            if(x.request.policy==Policy::RiskFirstV1){
                std::uniform_int_distribution<int> pick(j,19);index=pick(x.rng);
            }else{
                const std::uint64_t bound=20-j,threshold=(std::uint64_t{0}-bound)%bound;
                std::uint64_t draw;do{draw=x.rng();}while(draw<threshold);
                index=j+int(draw%bound);
            }
            std::swap(a[j],a[index]);w|=bit(a[j]);
        }
        bool fresh=x.distinct.insert(w).second;
        if(x.request.policy==Policy::SuccessThenLevelV2&&!fresh)continue;
        x.draws.push_back(w);
    }
    // World-major order allows a coherent checkpoint for every candidate.
    for(unsigned i=x.completed;i<n;++i){
        for(auto& k:x.candidates){
            if(k.done>i)continue;
            checkpoint();Position p;
            p.declarer=0;p.leader=x.request.leader;p.misere=k.key.first==5;
            p.trump=p.misere?no_trump:k.key.first;
            p.hand[0]=x.request.twelve&~k.key.second;
            p.hand[1]=x.draws[i];p.hand[2]=~x.request.twelve&~p.hand[1];
            int t=10;
            if(k.lower!=10){validate(p);t=optimized(p);++x.dd_requests;}
            check(t>=k.lower&&t<=10,"DD trick result outside bound");
            ++k.row.histogram[t];++k.done;
        }
        x.completed=i+1;
    }
    std::set<Mask> completed(x.draws.begin(),x.draws.begin()+n);
    Result out{n,x.legal_discards,static_cast<unsigned>(x.candidates.size()),x.dd_requests,
               static_cast<unsigned>(completed.size()),{}};
    for(const auto& k:x.candidates){
        check(k.done==n,"incomplete checkpoint");out.rows.push_back(k.row);
    }
    return out;
}
ContractChoice recommend_contract(const Request& request,const Result& result){
    ContractChoice best;
    for(const auto& row:result.rows)for(int b=0;b<=c::last_bid;++b)if((request.allowed&bit(b))&&row.mode==c::mode(b)){
        int success=0,total=0;
        for(int k=0;k<=10;++k){total+=k*row.histogram[k];if(b==c::misere_bid?k==0:k>=c::level(b))success+=row.histogram[k];}
        int merit=b==c::misere_bid?-total:total;
        auto priority=[&](int bid){
            return request.policy==Policy::SuccessThenLevelV2?c::level(bid):-c::level(bid);
        };
        auto key=std::tuple{success,priority(b),merit,-b,~row.discard};
        auto old=std::tuple{best.successes,best.bid<0?0:priority(best.bid),best.merit,-best.bid,~best.discard};
        if(best.bid<0||key>old)best={b,row.discard,success,merit};
    }
    check(best.bid>=0,"no legal sampled contract");return best;
}
ContractChoice choose_contract(Request request,unsigned worlds){
    Search search(request);
    return recommend_contract(request,search.advance(worlds));
}
}
