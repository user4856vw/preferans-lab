#pragma once
#include <vector>
#include <cassert>
// Minimal local replacement for the only permutation mode used by Preferans.
// Enumerates all base-r digit strings of length n (with replacement).
class Permutations {
    std::vector<std::vector<int>> rows;
    std::size_t cursor=0;
public:
    enum Mode { PERMUTATIONS_WITH_REPLACEMENTS };
    Permutations()=default;
    Permutations(int n,int r,Mode m){init(n,r,m);}
    void init(int n,int r,Mode) {
        assert(n>=0 && r>0); rows.clear(); cursor=0;
        std::vector<int> a(n,0);
        for (;;) {
            rows.push_back(a);
            int i=n-1;
            while(i>=0 && ++a[i]==r){a[i]=0; --i;}
            if(i<0) break;
        }
    }
    int getIndex(int i) const{return rows.at(cursor).at(i);}
    bool next(){return ++cursor<rows.size();}
    auto begin(){return rows.begin();} auto end(){return rows.end();}
};
