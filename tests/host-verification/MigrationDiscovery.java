package org.preferanslab;

import java.lang.reflect.Method;
import java.lang.reflect.Modifier;
import org.junit.Ignore;
import org.junit.Test;
import org.junit.runner.RunWith;
import org.junit.runners.model.FrameworkMethod;
import org.junit.runners.model.TestClass;

/** Inspect compiled JUnit methods and registration without booting Android or running an instrumentation test. */
public final class MigrationDiscovery {
    public static void main(String[] args) throws Exception {
        if (args.length == 1 && args[0].equals("--fixture-seeds")) {
            Method choose = MigrationSessionTest.class.getDeclaredMethod("selectSeed", int.class, int.class, int.class);
            choose.setAccessible(true);
            for (int n = 1; n <= 10; n++) {
                int phase = n >= 8 ? 3 : n;
                int bid = phase == 4 ? 15 : phase == 5 ? -1 : 0;
                long seed = (Long)choose.invoke(null, phase, phase == 1 ? 1 : 0, bid);
                if (seed < 90100012003L || seed >= 90100012259L) throw new AssertionError("Fixture seed search escaped its bound");
                System.out.printf(java.util.Locale.ROOT, "MIG-%02d bounded rules-oracle fixture setup available%n", n);
            }
            return;
        }
        for (String name : args) {
            Class<?> type = Class.forName("org.preferanslab." + name, false, MigrationDiscovery.class.getClassLoader());
            RunWith runner = type.getAnnotation(RunWith.class);
            if (!name.equals("MigrationSessionTest") &&
                (runner == null || !runner.value().getName().equals("androidx.test.ext.junit.runners.AndroidJUnit4")))
                throw new AssertionError("Existing Android runner registration changed: " + name);
            if (type.isAnnotationPresent(Ignore.class)) throw new AssertionError("Ignored test class: " + name);
            for (FrameworkMethod test : new TestClass(type).getAnnotatedMethods(Test.class)) {
                Method method = test.getMethod();
                if (method.isAnnotationPresent(Ignore.class) || method.getParameterCount() != 0 ||
                    !Modifier.isPublic(method.getModifiers()) || Modifier.isStatic(method.getModifiers()) ||
                    !method.getReturnType().equals(void.class))
                    throw new AssertionError("Invalid compiled instrumentation test: " + method.getName());
                System.out.println(type.getName() + "#" + method.getName());
            }
        }
        if (!ApkProofRunner.class.getSuperclass().getName().equals("androidx.test.runner.AndroidJUnitRunner"))
            throw new AssertionError("Unexpected instrumentation runner superclass");
    }
}
