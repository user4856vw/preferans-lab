package org.preferanslab;

import java.util.LinkedHashSet;
import java.util.Set;
import org.junit.internal.TextListener;
import org.junit.runner.Description;
import org.junit.runner.JUnitCore;
import org.junit.runner.Request;
import org.junit.runner.Result;
import org.junit.runner.Runner;
import org.junit.runner.notification.Failure;
import org.junit.runner.notification.RunListener;

public final class HostTestRunner {
    private static String id(Description test) {
        return test.getClassName()+"#"+test.getMethodName();
    }

    private static boolean discover(Description test,Set<String> ids) {
        if (test.isTest()) return ids.add(id(test));
        boolean valid=true;
        for (Description child:test.getChildren()) valid=discover(child,ids)&&valid;
        return valid;
    }

    public static void main(String[] args) throws ClassNotFoundException {
        Class<?>[] classes=new Class<?>[args.length];
        for (int i=0;i<args.length;i++) classes[i]=Class.forName(args[i]);
        JUnitCore runner=new JUnitCore();
        Runner suite=Request.classes(classes).getRunner();
        Set<String> discovered=new LinkedHashSet<>(), started=new LinkedHashSet<>(),
            ended=new LinkedHashSet<>(), unsuccessful=new LinkedHashSet<>();
        if (!discover(suite.getDescription(),discovered) || discovered.isEmpty()) {
            System.err.println("HOST_INVALID empty or duplicate test discovery");
            System.exit(2);
        }
        for (String id:discovered) System.out.println("HOST_DISCOVERED "+id);
        runner.addListener(new TextListener(System.out));
        runner.addListener(new RunListener() {
            @Override public void testStarted(Description test) {
                if (!started.add(id(test))) unsuccessful.add(id(test));
                System.out.printf("%nHOST_TEST %s%n",id(test));
            }
            @Override public void testFinished(Description test) {
                if (!ended.add(id(test))) unsuccessful.add(id(test));
            }
            @Override public void testFailure(Failure failure) {
                unsuccessful.add(id(failure.getDescription()));
                System.out.printf("%nHOST_FAILED %s%n",id(failure.getDescription()));
            }
            @Override public void testAssumptionFailure(Failure failure) {
                unsuccessful.add(id(failure.getDescription()));
                System.out.printf("%nHOST_ABORTED %s%n",id(failure.getDescription()));
            }
            @Override public void testIgnored(Description test) {
                unsuccessful.add(id(test));
                System.out.printf("%nHOST_SKIPPED %s%n",id(test));
            }
        });
        System.out.println("JUnit version "+runner.getVersion());
        Result result=runner.run(suite);
        for (String id:ended) if (!unsuccessful.contains(id)) System.out.println("HOST_PASSED "+id);
        boolean valid=result.wasSuccessful() && unsuccessful.isEmpty() && discovered.equals(started)
            && discovered.equals(ended) && result.getRunCount()==discovered.size() && result.getIgnoreCount()==0;
        if (!valid) System.err.println("HOST_INVALID incomplete or unsuccessful test execution");
        System.exit(valid?0:1);
    }
}
