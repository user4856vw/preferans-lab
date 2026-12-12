package org.preferanslab;

import org.junit.runner.Description;
import org.junit.runner.Request;

/** Read actual bytecode through JUnit discovery without executing instrumentation. */
public final class MigrationDiscovery {
    public static void main(String[] args) throws Exception {
        for (String name : args) {
            Class<?> type = Class.forName("org.preferanslab." + name);
            Description testClass = Request.aClass(type).getRunner().getDescription();
            for (Description test : testClass.getChildren()) {
                if (test.getMethodName() == null || !type.getName().equals(test.getClassName()))
                    throw new AssertionError("Unexpected compiled instrumentation discovery: " + name);
                System.out.println(test.getClassName() + "#" + test.getMethodName());
            }
        }
        if (!ApkProofRunner.class.getSuperclass().getName().equals("androidx.test.runner.AndroidJUnitRunner"))
            throw new AssertionError("Unexpected instrumentation runner superclass");
    }
}
