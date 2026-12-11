package org.preferanslab;

import java.util.SplittableRandom;

/** Public-information-only equivalence of legal cards in manual play. */
final class EquivalentCards {
    private static final long DECK = 0xffffffffL;
    private EquivalentCards() {}
    static boolean eligible(long legal, long own, long completed, long current) {
        if (((legal | own | completed | current) & ~DECK) != 0 ||
            (legal & ~own) != 0 || (own & (completed | current)) != 0 ||
            (completed & current) != 0 || Long.bitCount(legal) < 2) return false;
        int first = Long.numberOfTrailingZeros(legal);
        int last = 63 - Long.numberOfLeadingZeros(legal);
        if (first / 8 != last / 8) return false;
        long interval = ((1L << (last - first + 1)) - 1) << first;
        return (interval & current) == 0 && (interval & ~(own | completed)) == 0;
    }
    static int choose(long legal, long own, long completed, long current, long analysisSeed) {
        if (!eligible(legal, own, completed, current)) return -1;
        long positionSeed = analysisSeed ^ (own << 32) ^ Long.rotateLeft(completed, 13) ^ current;
        int index = new SplittableRandom(positionSeed).nextInt(Long.bitCount(legal));
        while (index-- > 0) legal &= legal - 1;
        return Long.numberOfTrailingZeros(legal);
    }
}
