#pragma once
#include "endgame.hpp"
#include <istream>
#include <memory>
namespace pref {
// Exact compact addressing. No hash collision or probabilistic membership.
class PackedEndgame {
    struct Index {
        std::vector<std::uint64_t> bits;
        std::vector<std::uint32_t> prefix;
        std::vector<std::uint8_t> values;
        std::uint32_t count=0;
        unsigned lanes=0;
    };
    int depth_;
    std::uint32_t universe_=0,words_=0;
    std::array<int,729> composition_{};
    std::array<std::uint16_t,4096> ranks_{};
    std::array<Index,2> index_{};
    mutable std::uint64_t hits_=0,misses_=0;
    void prepare();
    int address(const std::int32_t codes[4],int mode)const;
    void finalize(Index&);
    static unsigned get(const Index&,std::uint32_t);
    static void put(Index&,std::uint32_t,unsigned);
public:
    explicit PackedEndgame(const EndgameTable&);
    explicit PackedEndgame(std::istream&);
    int depth()const{return depth_;}
    std::size_t size()const{return std::size_t(index_[0].count)*3+std::size_t(index_[1].count)*6;}
    std::uint64_t hits()const{return hits_;}
    std::uint64_t misses()const{return misses_;}
    int lookup(const std::int32_t codes[4],int leader,int mode)const;
    void write(std::ostream&)const;
};
int optimized_packed_experimental(const Position&,const PackedEndgame&,bool reuse=false);
void install_packed_endgame(std::shared_ptr<const PackedEndgame>);
void clear_packed_endgames();
void load_endgames_from_environment();
}
