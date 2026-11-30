#include "packed_endgame.hpp"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <stdexcept>
namespace pref {
namespace {
constexpr unsigned choose(unsigned n,unsigned k){
    if(k>n)return 0;unsigned v=1;for(unsigned i=1;i<=k;++i)v=v*(n-i+1)/i;return v;
}
unsigned colex(unsigned mask){
    unsigned v=0,j=1;while(mask){unsigned p=std::countr_zero(mask);v+=choose(p,j++);mask&=mask-1;}return v;
}
constexpr unsigned compositions=729; // 9 possible lengths for each of first 3 suits
constexpr unsigned code_space=1u<<18; // 8 two-bit owners + two-bit sentinel
// Predecode upstream suit words once; packed length and owner-0/1 bitsets.
const auto& suit_words(){
    static const auto data=[]{
        std::vector<std::uint32_t> a(code_space,0xffffffffu);
        for(unsigned c=0;c<code_space;++c){unsigned v=c,n=0,m0=0,m1=0;
            while((v&3)!=3&&n<8){if((v&3)==0)m0|=1u<<n;if((v&3)==1)m1|=1u<<n;v>>=2;++n;}
            if(v==3)a[c]=n|(m0<<4)|(m1<<12);
        }return a;
    }();return data;
}
std::uint64_t checksum(const std::string& bytes){
    // FNV-1a is a corruption check, not an authenticity mechanism.
    std::uint64_t h=14695981039346656037ull;
    for(unsigned char c:bytes){h^=c;h*=1099511628211ull;}return h;
}
void putle(std::ostream& o,std::uint64_t v,int n){for(int i=0;i<n;++i)o.put(char((v>>(8*i))&255));}
std::uint64_t getle(std::istream& i,int n){std::uint64_t v=0;for(int j=0;j<n;++j){int c=i.get();if(c==EOF)throw std::runtime_error("truncated packed endgame");v|=std::uint64_t(c)<<(8*j);}return v;}
void check(bool b,const char* why){if(!b)throw std::runtime_error(why);}
}
void PackedEndgame::prepare(){
    check(depth_==3||depth_==4,"unsupported packed depth");
    words_=choose(3*depth_,depth_)*choose(2*depth_,depth_);
    composition_.fill(-1);unsigned n=0,total=3*depth_;
    for(unsigned a=0;a<=8;++a)for(unsigned b=0;b<=8;++b)for(unsigned c=0;c<=8;++c)
        if(a+b+c<=total&&total-a-b-c<=8)composition_[81*a+9*b+c]=n++;
    universe_=n*words_;
    for(unsigned m=0;m<ranks_.size();++m)ranks_[m]=colex(m);
    index_[0].lanes=3;index_[1].lanes=6;
}
int PackedEndgame::address(const std::int32_t raw[4],int mode)const{
    if(mode<0||mode>2)return -1;
    std::array<std::int32_t,4> codes{raw[0],raw[1],raw[2],raw[3]};
    std::sort(codes.begin()+(mode==0?1:0),codes.end());
    unsigned len[4]{},m0=0,m1=0,offset=0;
    const auto& decode=suit_words();
    for(unsigned s=0;s<4;++s){
        unsigned c=codes[s];if(c>=decode.size()||decode[c]==0xffffffffu)return -1;
        auto v=decode[c];len[s]=v&15;if(offset+len[s]>unsigned(3*depth_))return -1;
        m0|=((v>>4)&255)<<offset;m1|=((v>>12)&255)<<offset;offset+=len[s];
    }
    if(offset!=unsigned(3*depth_)||std::popcount(m0)!=depth_||std::popcount(m1)!=depth_)return -1;
    unsigned compressed=0;
    // Delete player-0 slots, then rank the player-1 subset of remaining slots.
    for(unsigned m=m1;m;m&=m-1){unsigned p=std::countr_zero(m);compressed|=1u<<(p-std::popcount(m0&((1u<<p)-1)));}
    int comp=composition_[81*len[0]+9*len[1]+len[2]];if(comp<0)return -1;
    return comp*words_+ranks_[m0]*choose(2*depth_,depth_)+ranks_[compressed];
}
void PackedEndgame::finalize(Index& t){
    t.prefix.resize(t.bits.size()+1);t.prefix[0]=0;
    for(std::size_t j=0;j<t.bits.size();++j)t.prefix[j+1]=t.prefix[j]+std::popcount(t.bits[j]);
    t.count=t.prefix.back();
}
unsigned PackedEndgame::get(const Index& t,std::uint32_t i){
    unsigned bit=3*i,byte=bit/8,shift=bit%8;
    unsigned v=t.values[byte];if(shift>5)v|=unsigned(t.values[byte+1])<<8;
    return (v>>shift)&7;
}
void PackedEndgame::put(Index& t,std::uint32_t i,unsigned v){
    unsigned bit=3*i,byte=bit/8,shift=bit%8;
    t.values[byte]|=std::uint8_t(v<<shift);if(shift>5)t.values[byte+1]|=std::uint8_t(v>>(8-shift));
}
PackedEndgame::PackedEndgame(const EndgameTable& old):depth_(old.depth()){
    prepare();
    for(auto& t:index_)t.bits.resize((universe_+63)/64);
    for(const auto& r:old.records()){
        int mode=r.key.context/3;std::int32_t c[4];for(int s=0;s<4;++s)c[s]=r.key.codes[s];
        int i=address(c,mode);check(i>=0,"invalid source position");
        index_[mode!=0].bits[i/64]|=1ull<<(i%64);
    }
    for(auto& t:index_){finalize(t);t.values.resize((std::size_t(t.count)*t.lanes*3+7)/8);}
    check(size()==old.size(),"compact address collision or missing position");
    for(const auto& r:old.records()){
        int mode=r.key.context/3,leader=r.key.context%3;std::int32_t c[4];for(int s=0;s<4;++s)c[s]=r.key.codes[s];
        unsigned i=address(c,mode);auto& t=index_[mode!=0];auto word=t.bits[i/64];
        unsigned dense=t.prefix[i/64]+std::popcount(word&((1ull<<(i%64))-1));
        put(t,dense*t.lanes+(mode==2?3:0)+leader,r.tricks);
    }
    // Complete round-trip verification, every canonical entry.
    for(const auto& r:old.records()){
        std::int32_t c[4];for(int s=0;s<4;++s)c[s]=r.key.codes[s];
        check(lookup(c,r.key.context%3,r.key.context/3)==r.tricks,"packed value mismatch");
    }
    hits_=misses_=0;
}
int PackedEndgame::lookup(const std::int32_t codes[4],int leader,int mode)const{
    int i=address(codes,mode);if(i<0||unsigned(i)>=universe_||leader<0||leader>2){++misses_;return -1;}
    auto& t=index_[mode!=0];auto w=t.bits[i/64];auto mask=1ull<<(i%64);
    if(!(w&mask)){++misses_;return -1;}
    unsigned dense=t.prefix[i/64]+std::popcount(w&(mask-1));
    ++hits_;return get(t,dense*t.lanes+(mode==2?3:0)+leader);
}
void PackedEndgame::write(std::ostream& o)const{
    std::ostringstream payload(std::ios::binary);
    putle(payload,depth_,4);putle(payload,universe_,4);
    for(const auto& t:index_){putle(payload,t.count,4);for(auto w:t.bits)putle(payload,w,8);
        payload.write(reinterpret_cast<const char*>(t.values.data()),t.values.size());}
    auto p=payload.str();o.write("PREFPK01",8);o.write(p.data(),p.size());putle(o,checksum(p),8);
    check(bool(o),"packed write failed");
}
PackedEndgame::PackedEndgame(std::istream& i):depth_(0){
    // Upper bound from format/domain, not arbitrary game tuning. Reject
    // hostile files without unbounded allocation.
    char magic[8];i.read(magic,8);check(i&&std::string(magic,8)=="PREFPK01","wrong packed format");
    std::string tail;char buf[8192];
    constexpr std::size_t max_file=32u*1024*1024;
    while(i){i.read(buf,sizeof buf);tail.append(buf,i.gcount());check(tail.size()<=max_file,"packed file too large");}
    check(tail.size()>=16,"truncated packed file");
    auto data=tail.substr(0,tail.size()-8);std::istringstream cs(tail.substr(tail.size()-8),std::ios::binary);
    check(checksum(data)==getle(cs,8),"packed checksum mismatch");
    std::istringstream p(data,std::ios::binary);
    depth_=getle(p,4);prepare();check(getle(p,4)==universe_,"packed universe mismatch");
    for(auto& t:index_){
        unsigned expected=getle(p,4);check(expected<=universe_,"packed count invalid");
        t.bits.resize((universe_+63)/64);for(auto& w:t.bits)w=getle(p,8);
        if(universe_%64)check((t.bits.back()>>(universe_%64))==0,"invalid bitmap padding");
        finalize(t);check(t.count==expected,"packed bitmap count mismatch");
        t.values.resize((std::size_t(t.count)*t.lanes*3+7)/8);
        p.read(reinterpret_cast<char*>(t.values.data()),t.values.size());check(bool(p),"truncated packed values");
        for(unsigned j=0;j<t.count*t.lanes;++j)check(get(t,j)<=unsigned(depth_),"invalid packed value");
    }
    check(p.peek()==EOF,"trailing packed data");
    check(size()==(depth_==3?325368u:10559952u),"packed position count mismatch");
}
void load_endgames_from_environment(){
    const char* dir=std::getenv("PREFERANS_ENDGAME_DIR");if(!dir||!*dir)return;
    for(int depth:{3,4}){std::ifstream f(std::string(dir)+"/endgame"+std::to_string(depth)+".bin",std::ios::binary);
        if(!f)throw std::runtime_error("missing requested packed endgame file");
        auto db=std::make_shared<PackedEndgame>(f);check(db->depth()==depth,"wrong file depth");install_packed_endgame(db);}
}
}
