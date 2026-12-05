// Source-derived audit: Alexandrov & Erik, Sovremennyi preferans, 1994.
// All source assertions are diagnostics, not production decision constants.
#include "hybrid_suit.hpp"
#include <iostream>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <numeric>
using namespace pref;
namespace c=pref::competitive;
namespace h=c::hybrid;
using U=unsigned;
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
U pop(U x){return std::popcount(x);}
std::vector<std::string> split(const std::string& s,char sep){
    std::vector<std::string> r;std::stringstream ss(s);std::string t;
    while(std::getline(ss,t,sep))r.push_back(t);
    return r;
}
std::vector<std::vector<std::string>> read(const char* path){
    std::ifstream f(path);check(bool(f),"missing source transcription");
    std::vector<std::vector<std::string>> out;std::string line;
    while(std::getline(f,line))if(!line.empty()&&line[0]!='#')out.push_back(split(line,'|'));
    return out;
}
constexpr std::string_view source_rank_symbols="AKQJT987";
U named(const std::string& s){
    U r=0;for(char ch:s)if(ch!='x'){
        auto i=source_rank_symbols.find(ch);check(i<8,"rank");check(!(r&(1u<<i)),"duplicate named rank");r|=1u<<i;
    }return r;
}
bool match(const std::string& p,U a){return pop(a)==p.size()&&(a&named(p))==named(p);}
std::vector<U> holdings(const std::string& p){
    U fixed=named(p);std::vector<U> out;
    // 'x' in a holding means unspecified lower ranks than the last
    // named card. If no named cards, all holdings of that length.
    // This is an explicit audit interpretation, not a quotation.
    U low=fixed?255u&~((1u<<std::bit_width(fixed))-1):255u;
    for(U a=0;a<256;++a)if(match(p,a)&&!(a&~(fixed|low)))out.push_back(a);
    check(!out.empty(),"holding has no expansion");return out;
}
bool favorable(const std::string& p,U a,U b){
    if(p=="*")return true;
    for(auto s:split(p,','))if(match(s,a)||match(s,b))return true;
    return false;
}
std::uint64_t binom(U n,U k){
    if(k>n)return 0;
    std::uint64_t r=1;
    for(U i=1;i<=k;++i)r=r*(n-i+1)/i;
    return r;
}
std::uint64_t weight(U k,U j){return j>10?0:binom(20-k,10-j);}
constexpr std::uint64_t full=184756;
double precision(const std::string& s){
    auto p=s.find('.');return p==std::string::npos?1.0:std::pow(10.0,-double(s.size()-p-1));
}
// Independent tactical interpreter. A trick is a list of rank plays,
// with the next leader calculated from that list. A fixed sequence
// constrains declarer's cards actually played, not every trick's leader.
// Once its prefix ends declarer optimizes freely, defenders always minimize.
struct Played{int seat,rank;};
struct Reference{
    std::vector<int> sequence;
    std::map<std::tuple<U,U,U,int,U>,int> memo;
    int solve(std::array<U,3> hand,int lead,U ix=0){
        if(!hand[0])return 0;
        auto key=std::tuple{hand[0],hand[1],hand[2],lead,ix};
        auto it=memo.find(key);if(it!=memo.end())return it->second;
        std::vector<Played> trick;int v=play(hand,lead,0,ix,trick);
        memo.emplace(key,v);return v;
    }
    int play(std::array<U,3> hand,int lead,int step,U ix,std::vector<Played>& trick){
        if(step==3){
            auto win=std::min_element(trick.begin(),trick.end(),[](auto a,auto b){return a.rank<b.rank;});
            check(win!=trick.end(),"empty trick");
            return int(win->seat==0)+solve(hand,win->seat,ix);
        }
        int seat=(lead+step)%3;if(!hand[seat])return play(hand,lead,step+1,ix,trick);
        U choices=hand[seat];
        bool forced=seat==0&&ix<sequence.size();
        if(forced){choices&=1u<<sequence[ix];check(choices!=0,"invalid fixed sequence");}
        int v=seat==0?-1:9;
        for(U r=0;r<8;++r)if(choices&(1u<<r)){
            auto next=hand;next[seat]^=1u<<r;trick.push_back({seat,int(r)});
            int q=play(next,lead,step+1,ix+unsigned(seat==0),trick);trick.pop_back();
            v=seat==0?std::max(v,q):std::min(v,q);
        }return v;
    }
};
void expand_sequence(const std::string& seq,U own,U wild,U used,std::vector<int>& prefix,std::vector<std::vector<int>>& out){
    if(prefix.size()==seq.size()){out.push_back(prefix);return;}
    char ch=seq[prefix.size()];U choices=(ch=='x'?wild:named(std::string(1,ch)))&own&~used;
    for(U r=0;r<8;++r)if(choices&(1u<<r)){
        prefix.push_back(r);expand_sequence(seq,own,wild,used|(1u<<r),prefix,out);prefix.pop_back();
    }
}
int main(int argc,char** argv){
    check(argc==2,"data directory required");std::string dir=argv[1];
    auto t2=read((dir+"/table2.tsv").c_str()),t4=read((dir+"/table4.tsv").c_str()),t9=read((dir+"/table9.tsv").c_str());
    std::cout<<std::fixed<<std::setprecision(8);
    h::SuitTables tables;
    // First independently verify exact minimax trick counts (not control)
    // and histogram aggregation for all 3^8 assignments and three leads.
    U assignments=0;Reference ref;
    for(U own=0;own<256;++own)for(int lead=0;lead<3;++lead){
        h::Counts count{};U unseen=255u^own;
        for(U a=unseen;;a=(a-1)&unseen){
            U b=unseen^a;int native=h::suit_value({own,a,b},lead);
            check(native/2==ref.solve({own,a,b},lead),"independent minimax disagreement");
            ++count[pop(a)][native/2][native%2];++assignments;
            if(!a)break;
        }
        check(count==tables.get(own,0,lead),"histogram disagreement");
    }
    check(assignments==19683,"assignment census");
    std::cout<<"MINIMAX_CHECK assignments="<<assignments<<" keys="<<tables.size()<<"\n";
    U row=0,source_arithmetic=0,source_unsafe=0,source_omitted=0,model_holds=0,expansions=0;
    for(auto r:t2){
        check(r.size()==5,"table2 columns");++row;
        auto ownlist=holdings(r[1]);unsigned target=std::stoi(r[2]);double printed=std::stod(r[3]);
        bool arith=false,unsafe=false,omitted=false;U tested=0,bad=0,miss=0;double pmin=101,pmax=-1,qmin=101,qmax=-1,bmin=101,bmax=-1;
        for(U own:ownlist){
            U unseen=255u^own,k=pop(unseen),n=1u<<k,claim=0,actual=0;std::uint64_t weighted=0,book_weighted=0,total=0;
            const auto& hist=tables.get(own,0,0);
            for(U a=unseen;;a=(a-1)&unseen){
                U b=unseen^a;bool f=favorable(r[4],a,b);
                bool ok=h::suit_value({own,a,b},0)/2>=int(target);
                auto w=weight(k,pop(a));claim+=f;actual+=ok;total+=w;
                if(f)book_weighted+=w;
                if(ok)weighted+=w;
                if(f&&!ok){++bad;unsafe=true;std::cout<<"T2_COUNTER row="<<row<<" own="<<own<<" opp1="<<a<<" opp2="<<b<<"\n";}
                if(ok&&!f){++miss;omitted=true;}
                ++tested;if(!a)break;
            }
            check(total==full,"capacity mass");std::uint64_t hc=0;U ac=0;
            for(U j=0;j<=k;++j)for(U t=target;t<=8;++t)for(U q=0;q<2;++q){
                ac+=hist[j][t][q];hc+=weight(k,j)*hist[j][t][q];
            }
            check(ac==actual&&hc==weighted,"capacity histogram differential");
            double p=100.0*claim/n,q=100.0*actual/n,bp=100.0*book_weighted/full,hp=100.0*weighted/full;
            if(std::abs(p-printed)>precision(r[3])+1e-8)arith=true;
            pmin=std::min(pmin,p);pmax=std::max(pmax,p);qmin=std::min(qmin,hp);qmax=std::max(qmax,hp);bmin=std::min(bmin,bp);bmax=std::max(bmax,bp);
            if(r[1].find('x')==std::string::npos)std::cout<<"T2_EXACT row="<<row<<" published_pattern="<<p<<" model_iid="<<q<<" published_pattern_capacity="<<bp<<" model_capacity="<<hp<<"\n";
        }
        expansions+=ownlist.size();source_arithmetic+=arith;source_unsafe+=unsafe;source_omitted+=omitted;model_holds+=!unsafe;
        std::cout<<"T2 row="<<row<<" page="<<r[0]<<" own="<<r[1]<<" target="<<target<<" printed="<<printed<<" expanded="<<ownlist.size()<<" worlds="<<tested<<" pattern_iid_min="<<pmin<<" pattern_iid_max="<<pmax<<" pattern_capacity_min="<<bmin<<" pattern_capacity_max="<<bmax<<" model_capacity_min="<<qmin<<" model_capacity_max="<<qmax<<" arithmetic_flag="<<arith<<" claimed_but_not_model="<<bad<<" model_but_not_claimed="<<miss<<"\n";
    }
    std::cout<<"T2_SUMMARY rows="<<row<<" expanded_holdings="<<expansions<<" arithmetic_flags="<<source_arithmetic<<" claims_hold_in_model="<<model_holds<<" unsafe_rows="<<source_unsafe<<" omitted_rows="<<source_omitted<<"\n";
    row=0;U unique_cases=0,holds=0,weak=0,fail=0,suboptimal=0,worlds=0;std::set<std::string> seen;
    for(auto r:t4){
        check(r.size()==5,"table4 columns");++row;auto ownlist=holdings(r[1]);int target=std::stoi(r[2]);
        auto key=r[1]+"|"+r[2]+"|"+r[3]+"|"+r[4];bool dup=!seen.insert(key).second;unique_cases+=!dup;
        U cases=0,hard=0,ambiguous=0,nonoptimal=0;
        for(U own:ownlist){
            std::vector<std::vector<int>> sequences;std::vector<int> prefix;
            expand_sequence(r[4],own,own&~named(r[1]),0,prefix,sequences);check(!sequences.empty(),"sequence expansion");
            U unseen=255u^own;
            for(U a=unseen;;a=(a-1)&unseen){
                U b=unseen^a;
                if(favorable(r[3],a,b)){
                    int best=-1,worst=9;int optimum=ref.solve({own,a,b},0);
                    for(auto seq:sequences){Reference forced;forced.sequence=seq;
                        int v=forced.solve({own,a,b},0);check(v<=optimum,"fixed prefix exceeds minimax");
                        best=std::max(best,v);worst=std::min(worst,v);}
                    ++cases;
                    if(best<target){++hard;std::cout<<"T4_COUNTER row="<<row<<" own="<<own<<" opp1="<<a<<" opp2="<<b<<" optimum="<<optimum<<" best_prefix="<<best<<" target="<<target<<"\n";}
                    else if(worst<target)++ambiguous;
                    if(best<optimum)++nonoptimal;
                }
                if(!a)break;
            }
        }
        check(cases>0,"empty tactical case");worlds+=cases;fail+=hard>0;weak+=!hard&&ambiguous>0;holds+=!hard&&!ambiguous;suboptimal+=nonoptimal>0;
        std::cout<<"T4 row="<<row<<" page="<<r[0]<<" own="<<r[1]<<" target="<<target<<" pattern="<<r[3]<<" sequence="<<r[4]<<" duplicate="<<dup<<" worlds="<<cases<<" failure="<<hard<<" wildcard_sensitive="<<ambiguous<<" suboptimal="<<nonoptimal<<"\n";
    }
    std::cout<<"T4_SUMMARY printed_sequence_groups="<<row<<" unique_groups="<<unique_cases<<" expanded_worlds="<<worlds<<" robust_rows="<<holds<<" wildcard_sensitive_rows="<<weak<<" failed_rows="<<fail<<" suboptimal_rows="<<suboptimal<<"\n";
    std::map<U,std::uint64_t> masses;row=0;
    for(auto r:t9){
        check(r.size()==3,"table9 columns");++row;U k=std::stoi(r[0]),j=std::stoi(r[1]);U mult=2*j==k?1:2;
        U count=mult*binom(k,j);auto w=count*weight(k,j);masses[k]+=w;
        // Exact comparison with the native combinatorial primitive.
        check(binom(k,j)==h::choose(k,j),"choose mismatch");
        double iid=100.0*count/(1u<<k),capacity=100.0*w/full,printed=std::stod(r[2]);
        std::cout<<"T9 row="<<row<<" k="<<k<<" j="<<j<<" printed="<<printed<<" iid="<<iid<<" capacity="<<capacity<<" exact_mass="<<w<<" rounding_flag="<<(std::abs(iid-printed)>precision(r[2])+1e-8)<<"\n";
    }
    for(auto [k,m]:masses)check(m==full,"table9 incomplete mass");
    // Independent literal census of concealed full hands vs joint DP.
    // Same surrogate (not true DD); use rank-allocation reference, not
    // the DP's aggregation or product formula. Test all modes/leads.
    Mask twelve=0;for(int card:{0,1,3,6,7,8,15,16,24,25,30,31})twelve|=bit(card);
    Mask dead=bit(8)|bit(15),own=twelve&~dead;
    std::vector<int> free;for(Mask m=~twelve;m;m&=m-1)free.push_back(std::countr_zero(m));
    check(free.size()==20,"full census");
    U joint=0;
    for(int lead=0;lead<3;++lead){
        c::Auction au(lead);while(au.turn!=0)au.say(c::pass);au.say(0);while(!au.finished)au.say(c::pass);
        c::ContractOrderView v{twelve,au,c::Convention::Sochi};
        // precompute isolated values indexed by rank subset for speed.
        int values[4][3][256]{};
        for(int s=0;s<4;++s){
            U o=(own>>(8*s))&255u,d=(dead>>(8*s))&255u,u=255u&~(o|d);
            for(U a=u;;a=(a-1)&u){for(int l=0;l<3;++l)values[s][l][a]=h::suit_value({o,a,u^a},l);if(!a)break;}
        }
        for(int trump=0;trump<5;++trump){
            h::Hist expected{};
            for(U a=0;a<(1u<<20);++a)if(pop(a)==10){
                Mask opp=0;for(U i=0;i<20;++i)if(a&(1u<<i))opp|=bit(free[i]);
                bool control=trump<4&&(values[trump][lead][(opp>>(8*trump))&255u]&1);
                int tricks=0;for(int s=0;s<4;++s)tricks+=values[s][s!=trump&&control?0:lead][(opp>>(8*s))&255u]/2;
                check(tricks>=0&&tricks<=10,"census trick range");++expected[tricks];
            }
            auto actual=h::histogram(tables,v,{c::rank(6,trump),dead});
            check(expected==actual,"joint capacity DP differential");check(std::accumulate(actual.begin(),actual.end(),std::uint64_t(0))==full,"joint mass");++joint;
        }
    }
    std::cout<<"JOINT_CHECK cases="<<joint<<" full_worlds_per_case="<<full<<"\nERIK_P0_PASS\n";
}
