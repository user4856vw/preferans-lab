#pragma once
#include "engine.hpp"
#include <algorithm>
#include <compare>
#include <array>
#include <cstdint>
#include <vector>
#include <iosfwd>
namespace pref {
// Upstream's relative rank owner codes, terminator 3; sorted side suits.
struct EndgameKey {
    std::array<std::uint32_t,4> codes{};
    unsigned context=0; // 3*mode + relative leader
    auto operator<=>(const EndgameKey&)const=default;
};
struct EndgameRecord {EndgameKey key;std::uint8_t tricks=0;};
class EndgameTable {
    int depth_;
    std::vector<EndgameRecord> entries_;
    mutable std::uint64_t hits_=0,misses_=0;
public:
    explicit EndgameTable(int depth);
    int depth()const{return depth_;}
    std::size_t size()const{return entries_.size();}
    const std::vector<EndgameRecord>& records()const{return entries_;}
    std::uint64_t hits()const{return hits_;}
    std::uint64_t misses()const{return misses_;}
    // All values represent exact remaining DECLARER trick counts.
    int lookup(const std::int32_t codes[4],int leader,int mode)const;
    void write(std::ostream&)const;
};
int optimized_tablebase_experimental(const Position&,const EndgameTable&);
}
