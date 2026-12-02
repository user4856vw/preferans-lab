int i, rc0, a1, b1;
USC sc0;
#if !defined(STOREBEST)
int j;
#endif

#ifdef PREFERANS_NODE_COUNT
	m_nodes++;
#endif

#ifndef CUT3LASTLAYERS
if (m_depth == 1) {
	int c,t;
	USC sc1,sc2;

	for (i = 0; i < 4; i++) {
		for (j = 0, c = m_code[i]; c != 3; c >>= 2, j++) {
			t = c & 3;
			if (t == w[0]) {
				sc0.set(j,i);
			}
			else if (t == w[1]) {
				sc1.set(j,i);
			}
			else {
				sc2.set(j,i);
			}
		}
	}

	SETT;

	return t == 0 || (t == 1 && w[2] == 0) || (t == 2 && w[1] == 0) ?
#ifdef MISERE
	-1 : 1
#else
	1 : -1
#endif
	;
}
#endif //CUT3LASTLAYERS

if (a >= m_depth) {
	return a;
}
if (b <= -m_depth) {
	return b;
}

if (a < -m_depth) { //can happens, but in bridge never, may be because of only zero window in bridge is used
	a = -m_depth;
}
if (b > m_depth) { //can happens, but in bridge never, may be because of only zero window in bridge is used
	b = m_depth;
}

//probeHash

#ifndef STOREBEST

//original
//	i = ((m_code[0] << 9) ^ (m_code[1] << 6) ^ m_code[2] ^ (m_code[3] << 3) ^ w[0])
//			& m_andKey;

/* Note m_code[3] is stored in index so should be i=...^(m_code[3] << v)
 * where v>=2 && 16+v<=HASH_BITS
 */
#if PREFERANS_HASH_TYPE==0
//total 23 bits
i = (m_code[0] << 9) ^ (m_code[1] << 6) ^ m_code[2] ^ (m_code[3] << 3);

#elif PREFERANS_HASH_TYPE==1
//total 25 bits
i = ( (m_code[0] ^ m_code[1]) << 12) ^ m_code[2] ^ (m_code[3] << 3);

#elif PREFERANS_HASH_TYPE==2
//total 21 bits
i = (m_code[0] << 9) ^ (m_code[1] << 6) ^ m_code[2] ^ (m_code[3] << 3);

#else
//total 23 bits
i = (m_code[0] << 9) ^ (m_code[1] << 6) ^ m_code[2] ^ (m_code[3] << 3);

//i = (m_code[0] << 9) ^ (m_code[1] << 6) ^ m_code[2] ^ (m_code[3] << 2);

//i = ((m_code[0]*m_code[1]) << 6) ^ m_code[2] ^ (m_code[3] << 2);
#endif
i = (i ^ w[0]) & m_andKey;
#ifdef PREF_DD_PACKED_HASH
const auto packedKey=dd_experimental::key(m_code,w[0]);
#ifdef PREF_DD_TT_MOVE
std::uint8_t storedMove=255,preferredMove=255;
int preferredBound=-128;
#endif
#endif

#ifdef PREFERANS_ONE_HASH_ITEM
Hash& h = m_hashTable[i];
#else
Hash &he = m_hashTable[i];
if (he.epoch != m_epoch) {
    he.epoch = m_epoch;
    he.next = 0;
    for (auto &item : he.i) item.f = HASH_INVALID;
}
for(j=0;j<HASH_ITEMS;j++) {
	HashItem& h = he.i[j];
#endif
	if (h.f != HASH_INVALID) {
#ifdef PREF_DD_PACKED_HASH
        if(h.lo==packedKey.lo && h.mid==packedKey.mid && h.hi==packedKey.hi) {
#else
		for (i = 0; i < 4 && h.code[i] == m_code[i]; i++)
		;
		if (i == 4 && h.leader == w[0]) {
#endif
			if (h.f == HASH_EXACT) {
				return h.v;
			}
			if (h.f == HASH_ALPHA && h.v <= a) {
				return a;
			}
			if (h.f == HASH_BETA && h.v >= b) {
				return b;
			}
#ifdef PREF_DD_TT_MOVE
            // Only a previously witnessed fail-high move is a hint.
            // Full key, generation, context and bound checks unchanged.
            if(h.f==HASH_BETA && he.preferred[j]<32 && h.v>preferredBound){
                preferredMove=he.preferred[j];preferredBound=h.v;
            }
#endif
		}
	}

#ifdef PREFERANS_ONE_HASH_ITEM
#else
}
#endif
int8_t f = HASH_ALPHA;
#endif

// Exact tablebase at a complete-trick boundary, before searching descendants.
#ifndef STOREBEST
if(m_endgameProbe&&m_depth<=4){
    int value;
#ifdef MISERE
    constexpr int mode=2;
#elif defined(NO_TRUMP)
    constexpr int mode=1;
#else
    constexpr int mode=0;
#endif
    if(m_endgameProbe(m_endgameContext,m_code,w[0],mode,m_depth,value)){
        RECORD_HASH(value,HASH_EXACT);
        return value;
    }
}
#endif

SC c;

#ifdef MISERE
	#define O PREFERANS_ORDER_FIRST_MOVE_MISERE
#elif defined(NO_TRUMP)
	#define O PREFERANS_ORDER_FIRST_MOVE_NT
#else
#define O PREFERANS_ORDER_FIRST_MOVE
#endif
#define w w[0]
#define SKIP_SUITS 0
#include "moves_many_suits.h"
#undef SKIP_SUITS
#undef w
#undef O

#if defined(PREF_DD_TT_MOVE) && !defined(STOREBEST)
if(preferredMove<32){
#ifdef PREFERANS_NODE_COUNT
    ++m_hintMatched;
#endif
    for(int k=0;k<c.length;++k){
        if(c.a[k].s*8+c.a[k].c!=preferredMove)continue;
#ifdef PREFERANS_NODE_COUNT
        ++m_hintLegal;
        if(k)++m_hintPromoted;
#endif
        // Stable promotion: exactly the same representatives, no deletion.
        std::rotate(c.a,c.a+k,c.a+k+1);
        break;
    }
}
#endif
#ifdef STOREBEST
	m_best = c[0].toIndex();
#endif

SC c1, c2;
for (i = 0; i < c.length; i++, c1.length = c2.length = 0) {
	sc0 = c[i];

#ifdef MISERE
		suitableCards2Misere
#elif defined(NO_TRUMP)
		suitableCards2NT
#else
	suitableCards2
#endif
	(sc0.s, w, c1, c2);

#define r0 sc0.c
	REMOVE_CARD(0)
#undef r

	if (w[2] == 0) {
		a1 = a;
		b1 = b;
#ifdef STOREBEST
#undef STOREBEST
#include "pi1.h"
#define STOREBEST
#else
#include "pi1.h"
#endif
	}
	else {
		a1 = -b;
		b1 = -a;
#ifdef STOREBEST
#undef STOREBEST
#include "pi1.h"
#define STOREBEST
#else
#include "pi1.h"
#endif
		a1 = -a1;
	}

	RESTORE_CARD(0)

	if (a1 > a) {
#ifdef STOREBEST
			m_best = sc0.toIndex();
#endif
		if ((a = a1) >= b) {
#ifndef STOREBEST
#ifdef PREF_DD_TT_MOVE
            storedMove=static_cast<std::uint8_t>(sc0.s*8+sc0.c);
#ifdef PREFERANS_NODE_COUNT
            if(i==0 && preferredMove==storedMove)++m_hintCutoffs;
#endif
#endif
			RECORD_HASH(b, HASH_BETA);
#endif
			return b;
		}
#ifndef STOREBEST
		f = HASH_EXACT;
#endif
	}
}
#ifndef STOREBEST
RECORD_HASH(a, f);
#endif

return a;

