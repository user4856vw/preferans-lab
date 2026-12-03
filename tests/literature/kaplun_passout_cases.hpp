#pragma once
#include "raspas_public.hpp"
#include <sstream>
namespace kaplun_passouts {
using namespace pref;
namespace rr=raspas_public;namespace c=competitive;
// Reconstructed fixtures, A. Kaplun volume II, pp191-218.
// Source: preserved individual QA files at 30ef187c1b804856ca29608beedbb719eb636449.
// Notes distinguish author preference, historical move and editorial hypothesis.
struct Case {const char* id;std::array<const char*,3> hands;const char* talon;const char* order;const char* history;unsigned support;const char* reference;const char* note;};
inline const std::array<Case,18> cases{{
    {"AK-R-001",{"SK HQ HJ H9 H8 DQ D8 CA C9 C7","SA SQ ST S7 HK DK CQ CJ CT C8","SJ S8 HA HT H7 DA DT D9 D7 CK"},"DJ S9","SK HQ HJ H9 H8 DQ D8 CA C9 C7 DJ S9","D8 DK DT SK SQ SJ DQ HK D9 C9 C8 CK S8 CA S7 HT",21,"HQ HJ","author plan; HJ also compatible in frozen fixture"},
    {"AK-R-002",{"S7 S9 SJ SA CA C8 D8 D9 DT HJ","S8 SQ C7 CT D7 DJ DQ DK DA H8","ST SK C9 CQ CJ H7 H9 HT HK HA"},"CK HQ","S7 S9 SJ SA CA C8 D8 D9 DT HJ CK HQ","C8 CT CQ HJ H8 HT CA C7 CJ DT DA SK",210,"S8","author risk avoidance; dealer settlement distinction"},
    {"AK-R-003",{"S8 S9 SJ CK CA DT DA H7 HJ HT","ST C8 CJ CQ D8 D9 DQ DK H9 HA","S7 SQ SK SA C7 C9 CT D7 DJ HQ"},"H8 HK","S8 S9 SJ CK CA DT DA H7 HJ HT H8 HK","HT HA HQ HJ H9 DJ CA CQ CT CK CJ C9 DA DQ D7 DT D8 C7 S9 ST",20,"S7","author preference"},
    {"AK-R-004",{"SA S9 S7 HA DK D9 D7 CK CJ C8","SK SJ ST HK H7 DQ DT CA CT C7","SQ S8 HQ HJ HT H9 DJ D8 CQ C9"},"DA H8","SA S9 S7 HA DK D9 D7 CK CJ C8 DA H8","D9 DQ DJ HA HK HQ S9 SJ S8 DT D8 D7 H7 HT CK SQ SA ST S7 SK CQ",4,"C7","author preference"},
    {"AK-R-005",{"S7 S9 CQ DT DJ H7 HT HQ HK HA","S8 ST C7 C8 C9 CJ CA DK H9 HJ","SA SK SQ CT CK D7 D8 D9 DQ H8"},"SJ DA","S7 S9 CQ DT DJ H7 HT HQ HK HA SJ DA","S9 S8 SA DJ DK DQ CQ CJ CT DT ST D7 S7 HJ SK CK HQ C9 H8",1,"H7","unique mechanical allocation; not forced legal move"},
    {"AK-R-006a",{"S7 ST SQ SK CA CQ C9 DQ DT D8","S9 CK CJ CT D7 D9 DJ HT HJ HK","SA SJ C7 C8 DK DA H7 H8 H9 HQ"},"S8 HA","S7 ST SQ SK CA CQ C9 DQ DT D8 S8 HA","ST S9 SA CA HJ H9 CQ CJ C8 C9 CT C7 HT H8 DQ",56,"HK","author preference"},
    {"AK-R-006b",{"S7 ST SQ SK CA CQ C9 DQ DT D8","S9 CK CJ CT D7 D9 DJ HT HJ HK","SA SJ C7 C8 DK DA H7 H8 H9 HQ"},"S8 HA","S7 ST SQ SK CA CQ C9 DQ DT D8 S8 HA","ST S9 SA CA HJ H9 CQ CJ C8 C9 CT C7 HT H8 DQ D9 DK DT",35,"DA","author preference; model tie with SJ"},
    {"AK-R-007",{"SK SQ SJ C8 CK CQ CJ DT H7 H8","ST S7 C9 DK D7 DJ HT H9 HA HK","S8 SA C7 CT D9 DA D8 DQ HJ HQ"},"CA S9","SK SQ SJ C8 CK CQ CJ DT H7 H8 CA S9","C8 C9 C7 SK ST S8 CK DK CT",3432,"DT","author preference; exhaustive baseline exceeds runtime budget"},
    {"AK-R-008",{"SK SQ D7 D8 D9 DT H9 HT HJ HQ","S9 ST C9 CT CJ CQ CK CA DK H7","S7 S8 SJ SA DJ DQ DA H8 HA C7"},"C8 HK","SK SQ D7 D8 D9 DT H9 HT HJ HQ C8 HK","SK C9 C7 HT H7 HA H9 DK H8 SQ S9",5,"SA","author plan; further sequence conditional"},
    {"AK-R-009",{"SJ SQ C8 CK DJ DK H8 HT HJ HQ","ST S8 C9 CT D7 DQ DA H7 HK HA","S7 S9 SA C7 CJ CQ CA D8 D9 H9"},"SK DT","SJ SQ C8 CK DJ DK H8 HT HJ HQ SK DT","SJ ST S9 DJ D7 D9 SQ S8 S7 DK DQ D8 CK CT CQ C8 C9 C7",70,"H7","behaviour-dependent preference; no exclusion"},
    {"AK-R-010a",{"S8 ST SJ SK CA CT H7 HT HK HA","S7 S9 SQ C8 C9 CK D9 DJ DK HJ","SA C7 CJ CQ D7 D8 DQ DA H9 HQ"},"DT H8","S8 ST SJ SK CA CT H7 HT HK HA DT H8","CA D9 D8 HT HJ H9 CT C9 C7 H7",210,"SQ S9","author-compatible alternatives"},
    {"AK-R-010b",{"S8 ST SJ SK CA CT H7 HT HK HA","S7 S9 SQ C8 C9 CK D9 DJ DK HJ","SA C7 CJ CQ D7 D8 DQ DA H9 HQ"},"DT H8","S8 ST SJ SK CA CT H7 HT HK HA DT H8","CA D9 D8 HT HJ H9 CT C9 C7 H7 DK HQ SA SK SQ D7 HA DJ",15,"S9 CK","author-compatible alternatives"},
    {"AK-R-011",{"S7 S8 SJ C8 CT D9 DA H7 H8 HA","SA ST C7 CJ CA D8 DT DJ DK H9","SK S9 C9 CQ CK D7 DQ HJ HQ HK"},"SQ HT","S7 S8 SJ C8 CT D9 DA H7 H8 HA SQ HT","S7 SA SK H7 H9 HJ D9 D8 D7 DA DK DQ CT",462,"CA","corrected source photograph; plan witness"},
    {"AK-R-012",{"SK SQ SJ ST S7 C8 C9 HA H7 DJ","SA S9 S8 HK HQ HJ H8 CQ CT DT","CA CK CJ C7 DA DQ D8 D7 HT H9"},"DK D9","SK SQ SJ ST S7 C8 C9 HA H7 DJ DK D9","DJ DT D8 HA CQ DA C9 CT CK HT H7 HQ",210,"H8","printed totals disagree pp212-213; legal replay uses p212"},
    {"AK-R-013",{"S8 C7 CJ CA D7 D9 DK H8 HQ HK","ST SJ SK C8 CQ DA DT H7 HT HA","S7 S9 SQ C9 CT CK D8 DQ H9 HJ"},"DJ SA","S8 C7 CJ CA D7 D9 DK H8 HQ HK DJ SA","D9 DT D8 S8 ST S9 H8 HA HJ DA DQ DK HT H9 HK CJ CQ CT C8 C9 CA",20,"C7","editorial alternative, not explicit author prescription"},
    {"AK-R-014a",{"S9 SQ C8 CJ DJ DA H7 HJ HQ H9","SA ST C7 C9 CQ D7 D8 D9 DT DK","S7 SJ SK CT CK CA DQ H8 HT HK"},"HA S8","S9 SQ C8 CJ DJ DA H7 HJ HQ H9 HA S8","H9 SA H8 S9 ST S7",3003,"SQ","author plan SQ then DJ; stronger exhaustive incomplete"},
    {"AK-R-014b",{"S9 SQ C8 CJ DJ DA H7 HJ HQ H9","SA ST C7 C9 CQ D7 D8 D9 DT DK","S7 SJ SK CT CK CA DQ H8 HT HK"},"HA S8","S9 SQ C8 CJ DJ DA H7 HJ HQ H9 HA S8","H9 SA H8 S9 ST S7 DA DK DQ DJ DT CA SQ CQ SJ",6,"CJ","author plan CJ then C8; full-info diagnostics separate"},
    {"AK-R-015",{"SQ SJ S8 HA HJ DQ DT CJ C8 C7","SA ST S7 DA DK D9 D8 D7 CA CK","SK S9 HK HQ HT H9 H8 H7 CT C9"},"DJ CQ","SQ SJ S8 HA HJ DQ DT CJ C8 C7 DJ CQ","DT D8 SK C8 CK CT HJ CA HT HA SA HQ",6,"C7","historical move; S8 equally good on actual deal, not necessarily every allocation"}
}};
inline std::vector<int> seq(const char* s){std::istringstream in(s);std::vector<int> v;for(std::string x;in>>x;){rr::require(x.size()==2,"card length");auto a=std::string("SHDC").find(x[0]),b=std::string("AKQJT987").find(x[1]);rr::require(a<4&&b<8,"card");v.push_back(int(a*8+b));}return v;}
inline Mask mask(const char* s){Mask h=0;for(int x:seq(s)){rr::require(!(h&bit(x)),"duplicate");h|=bit(x);}return h;}
inline TableDeal deal(const Case& q){TableDeal d;d.leader=0;d.talon=mask(q.talon);d.own_order=seq(q.order);Mask all=d.talon;rr::require(std::popcount(all)==2,"talon");for(int i=0;i<3;i++){d.hands[i]=mask(q.hands[i]);rr::require(std::popcount(d.hands[i])==10&&!(all&d.hands[i]),"deal");all|=d.hands[i];}rr::require(all==~Mask(0),"deck");return d;}
inline std::string name(int x){return std::string(1,"SHDC"[x/8])+std::string(1,"AKQJT987"[x%8]);}
}
