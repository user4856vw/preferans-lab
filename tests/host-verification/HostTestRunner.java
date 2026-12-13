package org.preferanslab;

import org.junit.internal.TextListener;
import org.junit.runner.Description;
import org.junit.runner.JUnitCore;
import org.junit.runner.Result;
import org.junit.runner.notification.RunListener;

public final class HostTestRunner {
    public static void main(String[] args) throws ClassNotFoundException {
        Class<?>[] classes = new Class<?>[args.length];
        for (int i = 0; i < args.length; i++) classes[i] = Class.forName(args[i]);
        JUnitCore runner = new JUnitCore();
        runner.addListener(new TextListener(System.out));
        runner.addListener(new RunListener() {
            @Override public void testStarted(Description test) {
                System.out.printf("%nHOST_TEST %s#%s%n", test.getClassName(), test.getMethodName());
            }
        });
        System.out.println("JUnit version " + runner.getVersion());
        Result result = runner.run(classes);
        System.exit(result.wasSuccessful() ? 0 : 1);
    }
}
