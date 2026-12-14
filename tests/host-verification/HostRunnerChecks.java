package org.preferanslab;

import org.junit.Assume;
import org.junit.Ignore;
import org.junit.Test;

public final class HostRunnerChecks {
    public static final class Pass {
        @Test public void actualPass() {}
    }
    public static final class Abort {
        @Test public void abortedAssumption() { Assume.assumeTrue(false); }
    }
    public static final class Skip {
        @Ignore @Test public void ignoredMethod() {}
    }
    public static final class Empty {}
}
