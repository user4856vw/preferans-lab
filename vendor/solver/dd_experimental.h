#pragma once
#include <cstdint>
// Research-only exact representations. No probabilistic key truncation.
// Each suit is a base-four ownership word of at most 8 cards, terminated by 3.
namespace dd_experimental {
constexpr std::uint32_t remove_card(std::uint32_t code,unsigned rank){
    unsigned k=2*rank;
    std::uint32_t low=(std::uint32_t{1}<<k)-1;
    return ((code>>2)&~low)|(code&low);
}
struct Key {
    std::uint32_t lo,mid;
    std::uint16_t hi;
    bool operator==(const Key&)const=default;
};
constexpr Key key(const std::int32_t* c,unsigned leader){
    std::uint64_t lo=std::uint64_t(c[0])|(std::uint64_t(c[1])<<18)|
        (std::uint64_t(c[2])<<36)|(std::uint64_t(c[3])<<54);
    return {std::uint32_t(lo),std::uint32_t(lo>>32),std::uint16_t((unsigned(c[3])>>10)|(leader<<8))};
}
}
