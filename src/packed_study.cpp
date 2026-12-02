#include "packed_endgame.hpp"
#include "training.hpp"
#include <bit>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
using namespace pref;
using Clock=std::chrono::steady_clock;
namespace {
void check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
Position reconstruct(const EndgameRecord& r){
    Position p;int mode=r.key.context/3;p.leader=r.key.context%3;p.trump=mode?no_trump:0;p.misere=mode==2;
    for(int s=0;s<4;++s){auto v=r.key.codes[s];for(int i=0;v!=3;++i,v>>=2)p.hand[v&3]|=bit(8*s+i);}
    return p;
}
void encode(const std::array<Mask,3>& hands,std::int32_t codes[4]){
    for(int s=0;s<4;++s){unsigned shift=0;codes[s]=0;
        for(Mask m=(hands[0]|hands[1]|hands[2])&(Mask{255}<<(8*s));m;m&=m-1){auto b=m&(~m+1);int i=(hands[0]&b)?0:(hands[1]&b)?1:2;codes[s]|=i<<shift;shift+=2;}
        codes[s]|=3<<shift;
    }
}
// Independent, single-trick Bellman step using a verified smaller table.
// No invocation of the vendor solver or its move generator, hash or bounds.
int one_trick(const PackedEndgame& lower,std::array<Mask,3>& hands,int leader,int actorIndex,int mode,int led,int winning,int winner){
    if(actorIndex==3){std::int32_t codes[4];encode(hands,codes);
        int v=lower.lookup(codes,winner,mode);check(v>=0,"missing independent recurrence leaf");
        return v+(winner==0);
    }
    int actor=(leader+actorIndex)%3;Mask m=hands[actor];
    if(actorIndex){
        Mask follow=m&(Mask{255}<<(8*(led/8)));
        if(follow)m=follow;else if(mode==0&&(m&255))m&=255;
    }
    bool maximize=(actor==0)!=(mode==2);int best=maximize?-1:5;
    for(;m;m&=m-1){
        int c=std::countr_zero(m);int w=winner,v=winning;
        if(!actorIndex||(c/8==winning/8&&c<winning)||(mode==0&&c/8==0&&winning/8!=0)){v=c;w=actor;}
        hands[actor]^=bit(c);
        int value=one_trick(lower,hands,leader,actorIndex+1,mode,actorIndex?led:c,v,w);
        hands[actor]^=bit(c);
        best=maximize?std::max(best,value):std::min(best,value);
        if(best==(maximize?4:0))break; // global exact bound
    }
    return best;
}
std::shared_ptr<PackedEndgame> generate(int depth,const std::filesystem::path& dir,const PackedEndgame* lower){
    auto start=Clock::now();EndgameTable old(depth);PackedEndgame packed(old);
    auto path=dir/("endgame"+std::to_string(depth)+".bin");
    {std::ofstream f(path,std::ios::binary);check(bool(f),"cannot create packed file");packed.write(f);}
    std::ifstream in(path,std::ios::binary);auto loaded=std::make_shared<PackedEndgame>(in);
    check(loaded->size()==old.size(),"round trip size");
    auto generated=Clock::now();
    for(const auto& r:old.records()){
        std::int32_t c[4];for(int s=0;s<4;++s)c[s]=r.key.codes[s];
        check(loaded->lookup(c,r.key.context%3,r.key.context/3)==r.tricks,"serialized value mismatch");
        auto p=reconstruct(r);
        int independent=depth==3?exhaustive(p):one_trick(*lower,p.hand,p.leader,0,r.key.context/3,-1,-1,-1);
        check(independent==r.tricks,"independent Bellman verification mismatch");
    }
    auto finish=Clock::now();
    std::cout<<"depth="<<depth<<" entries="<<old.size()<<" bytes="<<std::filesystem::file_size(path)
      <<" generation_seconds="<<std::chrono::duration<double>(generated-start).count()
      <<" independent_verification_seconds="<<std::chrono::duration<double>(finish-generated).count()
      <<" all_values_verified="<<old.size()<<std::endl;
    return loaded;
}
}
int main(int argc,char** argv){
    try{
        if(argc!=2)throw std::invalid_argument("usage: packed-study OUTPUT_DIRECTORY");
        std::filesystem::path dir=argv[1];std::filesystem::create_directories(dir);
        auto three=generate(3,dir,nullptr),four=generate(4,dir,three.get());
        // Negative tests for corruption, truncation and format mismatch.
        {std::ifstream f(dir/"endgame3.bin",std::ios::binary);std::string data((std::istreambuf_iterator<char>(f)),{});
         for(int mode=0;mode<3;++mode){auto bad=data;if(mode==0)bad[20]^=1;else if(mode==1)bad.resize(bad.size()-1);else bad[0]='X';
             bool rejected=false;try{std::istringstream in(bad,std::ios::binary);PackedEndgame t(in);}catch(const std::exception&){rejected=true;}
             check(rejected,"bad packed file accepted");}}
        // Combined production path: all objectives, full and partial tricks,
        // varying roles and depths, reference answers computed first.
        std::mt19937_64 rng(2026120108);std::vector<Position> positions;std::vector<int> reference;
        for(int mode=0;mode<6;++mode)for(int size=2;size<=10;++size){
            for(int i=0;i<32;++i){auto p=training_deal(rng(),size,std::min(mode,no_trump),mode==5);p.leader=i%3;p.declarer=(i/3)%3;
                for(int k=0;k<3;++k){positions.push_back(p);reference.push_back(optimized_uncached(p));
                    p=play(p,std::countr_zero(legal(p))).first;}}
        }
        EngineDiagnostics unloaded;check(try_engine_diagnostics(unloaded),"diagnostic unavailable on idle solver");
        check(!unloaded.databases[0].loaded&&!unloaded.databases[1].loaded,"unexpected loaded table");
        install_packed_endgame(three);install_packed_endgame(four);
        EngineDiagnostics before;check(try_engine_diagnostics(before),"diagnostic after install");
        check(before.databases[0].loaded&&before.databases[1].loaded&&before.databases[0].entries==three->size()&&before.databases[1].entries==four->size(),"diagnostic loaded counts");
        auto h3=three->hits(),h4=four->hits(),m3=three->misses(),m4=four->misses();
        auto start=Clock::now();
        for(unsigned i=0;i<positions.size();++i)check(optimized(positions[i])==reference[i],"production path mismatch");
        // Shuffle verification order to stress contract transitions and reset boundaries.
        std::vector<unsigned> order(positions.size());for(unsigned i=0;i<order.size();++i)order[i]=i;
        std::shuffle(order.begin(),order.end(),rng);reset_solver_metrics(true);
        for(unsigned i:order)check(optimized(positions[i])==reference[i],"mixed-order production mismatch");
        check(three->misses()==m3&&four->misses()==m4,"valid recursive position missing");
        check(three->hits()>h3&&four->hits()>h4,"tablebase never used");
        std::cout<<"combined_production_checks="<<2*positions.size()<<" recursive_hits3="<<three->hits()-h3
          <<" recursive_hits4="<<four->hits()-h4<<" elapsed_seconds="<<std::chrono::duration<double>(Clock::now()-start).count()<<std::endl;
        EngineDiagnostics after,again;check(try_engine_diagnostics(after)&&try_engine_diagnostics(again),"diagnostic snapshot");
        check(after.databases[0].hits==three->hits()&&after.databases[1].hits==four->hits()&&after.databases[0].misses==three->misses()&&after.databases[1].misses==four->misses(),"diagnostic counters");
        check(after.databases[0].hits>before.databases[0].hits&&after.databases[1].hits>before.databases[1].hits,"diagnostic no traffic");
        check(after.root.solves==again.root.solves&&after.root.hits==again.root.hits&&after.databases[0].hits==again.databases[0].hits&&after.databases[1].hits==again.databases[1].hits,"read changed engine");
        clear_packed_endgames();
        EngineDiagnostics cleared;check(try_engine_diagnostics(cleared)&&!cleared.databases[0].loaded&&!cleared.databases[1].loaded,"diagnostic clear");
        std::cout<<"diagnostic snapshots verified (unloaded, loaded, active, read-only, cleared)"<<std::endl;
        // Compare an identical larger set with and without packed lookup;
        // TT reuse remains enabled in both treatments.
        for(int size:{6,8,10})for(int mode:{0,4,5}){
            std::vector<Position> roots;for(int j=0;j<20;++j)roots.push_back(training_deal(rng(),size,std::min(mode,no_trump),mode==5));
            std::vector<int> expected;for(const auto& p:roots)expected.push_back(optimized_uncached(p));
            reset_solver_metrics(true);optimized_uncached(roots.front());
            auto start=Clock::now();for(unsigned j=0;j<roots.size();++j)check(optimized(roots[j])==expected[j],"timed baseline mismatch");
            double base=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            install_packed_endgame(three);install_packed_endgame(four);optimized_uncached(roots.front());
            start=Clock::now();for(unsigned j=0;j<roots.size();++j)check(optimized(roots[j])==expected[j],"timed lookup mismatch");
            double fast=std::chrono::duration<double,std::milli>(Clock::now()-start).count();
            std::cout<<"cards="<<size<<" mode="<<mode<<" TT_ms="<<base<<" TT_plus_packed_ms="<<fast<<std::endl;
            clear_packed_endgames();
        }
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
