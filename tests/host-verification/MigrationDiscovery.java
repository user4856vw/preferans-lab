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
