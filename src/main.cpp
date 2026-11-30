#include "engine.hpp"
#include "benchmark.hpp"
#include "process_workers.hpp"
#include "packed_endgame.hpp"
#include <array>
#include <charconv>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace std::literals;
constexpr auto help = R"(Preferans Lab — headless research benchmark

Usage:
  preferans-lab [--help|-h]
  preferans-lab benchmark [OPTIONS]

Options for benchmark:
  -d, --deals N       Independent synthetic deals (default: 10; N >= 1).
  -n, --samples N     Hypothetical deals per decision (default: 8; N >= 1).
  -c, --cards N       Cards per player (default: 3; range: 1–10).
  -s, --seed N        Unsigned 64-bit random seed (default: 2026).
  -t, --trump SUIT    spades, hearts, diamonds, clubs, nt (default: nt).
                      Numeric aliases: 0=S, 1=H, 2=D, 3=C, 4=NT.
  -m, --misere        Enable misère; requires no-trump (default: off).
  -w, --workers N|auto  Linux worker processes (default: 1).
  -h, --help          Show this help and exit.

Each independent deal is replayed with each of the three seats as the
experimental player. The benchmark compares expected trick value against
optimal-move voting, using matched random seeds. JSON is written to stdout;
errors go to stderr. This is a synthetic card-play experiment, not full scoring.
Full 10-card hands may be substantially slower than endgames.

Example:
  preferans-lab benchmark -d 100 -n 32 -c 4 -s 2026 -t nt
  preferans-lab benchmark --deals 100 --samples 32 --cards 4 --misere

Legacy positional syntax is also accepted: benchmark DEALS SAMPLES CARDS SEED TRUMP MISERE(0|1).
)";

template<class T> T number(std::string_view raw, std::string_view option) {
    T value{};
    auto [p, ec] = std::from_chars(raw.data(), raw.data()+raw.size(), value);
    if (ec != std::errc{} || p != raw.data()+raw.size())
        throw std::invalid_argument(std::string(option)+": invalid integer '"+std::string(raw)+"'");
    return value;
}
int trump_value(std::string_view s) {
    if (s=="spades" || s=="s" || s=="0") return 0;
    if (s=="hearts" || s=="h" || s=="1") return 1;
    if (s=="diamonds" || s=="d" || s=="2") return 2;
    if (s=="clubs" || s=="c" || s=="3") return 3;
    if (s=="nt" || s=="no-trump" || s=="4") return 4;
    throw std::invalid_argument("--trump: expected spades, hearts, diamonds, clubs or nt");
}
struct Options {
    unsigned deals=10, samples=8, cards=3, workers=1;
    std::uint64_t seed=2026;
    int trump=pref::no_trump;
    bool misere=false;
};
Options parse(int argc,char** argv) {
    Options o;
    if(argc==8 && std::string_view(argv[2]).find_first_not_of("0123456789")==std::string_view::npos) {
        o.deals=number<unsigned>(argv[2],"deals"); o.samples=number<unsigned>(argv[3],"samples");
        o.cards=number<unsigned>(argv[4],"cards"); o.seed=number<std::uint64_t>(argv[5],"seed");
        o.trump=trump_value(argv[6]); int m=number<int>(argv[7],"misere");
        if(m!=0 && m!=1) throw std::invalid_argument("misere must be 0 or 1");
        o.misere=m==1;
    } else {
        std::array<bool,7> seen{};
        for(int i=2;i<argc;++i) {
            std::string_view arg=argv[i];
            auto eq=arg.find('='); auto key=arg.substr(0,eq);
            int id=-1;
            if(key=="-d"||key=="--deals") id=0;
            else if(key=="-n"||key=="--samples") id=1;
            else if(key=="-c"||key=="--cards") id=2;
            else if(key=="-s"||key=="--seed") id=3;
            else if(key=="-t"||key=="--trump") id=4;
            else if(key=="-m"||key=="--misere") id=5;
            else if(key=="-w"||key=="--workers") id=6;
            else throw std::invalid_argument("unknown option: "+std::string(key));
            if(seen[id]) throw std::invalid_argument("duplicate option: "+std::string(key));
            seen[id]=true;
            if(id==5) {
                if(eq!=std::string_view::npos) throw std::invalid_argument("--misere takes no value");
                o.misere=true; continue;
            }
            std::string_view value;
            if(eq!=std::string_view::npos) value=arg.substr(eq+1);
            else {
                if(i+1==argc || std::string_view(argv[i+1]).starts_with('-')) throw std::invalid_argument("missing value for "+std::string(key));
                value=argv[++i];
            }
            switch(id) {
                case 0:o.deals=number<unsigned>(value,key);break;
                case 1:o.samples=number<unsigned>(value,key);break;
                case 2:o.cards=number<unsigned>(value,key);break;
                case 3:o.seed=number<std::uint64_t>(value,key);break;
                case 4:o.trump=trump_value(value);break;
                case 6:o.workers=pref::parse_workers(value);break;
            }
        }
    }
    if(!o.deals) throw std::invalid_argument("--deals must be at least 1");
    if(!o.samples) throw std::invalid_argument("--samples must be at least 1");
    if(o.cards<1||o.cards>10) throw std::invalid_argument("--cards must be between 1 and 10");
    if(o.misere&&o.trump!=pref::no_trump) throw std::invalid_argument("--misere requires --trump nt");
    return o;
}
}
int main(int argc,char** argv) {
    try {
        if(argc==1 || (argc==2 && (argv[1]=="-h"sv || argv[1]=="--help"sv))) {
            std::cout<<help; return 0;
        }
        if(argv[1]!="benchmark"sv) throw std::invalid_argument("unknown command: "+std::string(argv[1]));
        if(argc==3 && (argv[2]=="-h"sv || argv[2]=="--help"sv)) { std::cout<<help; return 0; }
        auto o=parse(argc,argv);
        pref::load_endgames_from_environment();
        std::cout<<pref::benchmark(o.deals,o.samples,o.cards,o.seed,o.trump,o.misere,o.workers)<<'\n';
        return 0;
    } catch(const std::exception& e) {
        std::cerr<<"Error: "<<e.what()<<"\nUse --help for usage.\n"; return 1;
    }
}
