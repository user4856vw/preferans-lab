import org.junit.runner.JUnitCore;
import org.junit.runner.Request;
import org.junit.runner.Result;
import org.junit.runner.notification.Failure;
import org.preferanslab.StageOnePortableStorageVerification;

public class ProviderCounterexample {
    public static void main(String[] methods) {
        boolean passed = true;
        for (String method : methods) {
            Result result = new JUnitCore().run(Request.method(StageOnePortableStorageVerification.class, method));
            System.out.printf("%s: executed=%d passed=%s%n", method, result.getRunCount(), result.wasSuccessful());
            for (Failure failure : result.getFailures()) System.out.println(failure.getTrace());
            passed &= result.wasSuccessful();
        }
        if (!passed) System.exit(1);
    }
}
