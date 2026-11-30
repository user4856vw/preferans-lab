#pragma once
#include <cstdint>
#include <string>
namespace pref {
// Controlled card-play experiment: paired deals, rotate the tested seat.
std::string benchmark(unsigned deals,unsigned samples,unsigned cards,std::uint64_t seed,int trump,bool misere,unsigned workers=1);
}
