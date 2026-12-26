#include "pulya_ledger.hpp"
#include <iostream>
using namespace pref::pulya;
std::uint32_t state=20261207;
int next(int mod){state=1664525u*state+1013904223u;return state%mod;}
template<class T> void scalar(T n){std::cout<<n<<",";}
void emit(const Triple& a){for(int n:a)scalar(n);}
void emit(const Thirds& a){for(auto n:a)scalar(n);}
void emit(const Matrix& a){for(auto& b:a)emit(b);}
void emit(const std::array<Thirds,3>& a){for(auto& b:a)emit(b);}
void emit(const Ledger& a){emit(a.pool);emit(a.mountain);emit(a.whists);}
int main(){
 for(int c=0;c<3;c++)for(int trial=0;trial<500;trial++){
  auto conv=static_cast<Convention>(c);
  int target=1+next(50),first=trial%3,n=0;
  Ledger prev{};
  while(!target_reached(conv,target,prev.pool)){
   int i=next(3),k=(i+1)%3;Ledger raw{};
   raw.pool[i]=1+next(10);raw.mountain[k]=next(8);raw.whists[k][i]=next(21);
   auto a=apply_target_deal(conv,target,first,prev,raw);
   auto r=calculate(conv,a.after);
   emit(a.after);emit(a.delta);emit(a.help);emit(a.surplus);emit(r.pool3);emit(r.mountain3);emit(r.direct3);emit(r.total3);emit(r.pair3);
   std::cout<<"\n";
   prev=a.after;first=(first+1)%3;
   if(++n>3*target)throw std::runtime_error("loop limit");
  }
 }
}
