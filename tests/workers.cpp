#include "process_workers.hpp"
#include <iostream>
using namespace pref;
void check(bool b){if(!b)throw std::runtime_error("worker regression");}
int main(){
    check(parse_workers("auto")==0&&parse_workers("8")==8&&available_workers()>=1);
    check(resolve_workers(8,3)==3&&resolve_workers(0,1)==1);
    for(auto invalid:{"0","-1","1.5","", "autoX","99999999999999999999"}){
        bool failed=false;try{parse_workers(invalid);}catch(const std::invalid_argument&){failed=true;}check(failed);
    }
    auto work=[](unsigned i){return i*17u+13u;};
    auto ref=process_deals<unsigned>(43,1,work);
    for(unsigned n:{2,3,7,0})check(process_deals<unsigned>(43,n,work)==ref);
    bool failed=false;try{process_deals<unsigned>(13,3,[](unsigned i){if(i==5)throw std::runtime_error("intentional failure");return i;});}catch(const std::runtime_error&){failed=true;}check(failed);
    check(process_deals<unsigned>(43,3,work)==ref);
    std::cout<<"worker ordering, failure and auto resolution passed\n";
}
