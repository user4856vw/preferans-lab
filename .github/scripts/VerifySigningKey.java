import java.nio.file.*;
import java.security.*;
import java.util.HexFormat;
import java.util.Arrays;

class VerifySigningKey {
    public static void main(String[] args) {
        char[] password = System.getenv("ANDROID_KEYSTORE_PASSWORD").toCharArray();
        try {
            KeyStore store = KeyStore.getInstance("PKCS12");
            try (var in = Files.newInputStream(Path.of(System.getenv("PREFERANS_KEYSTORE")))) {
                store.load(in, password);
            }
            String alias = System.getenv("ANDROID_KEY_ALIAS");
            if (!(store.getKey(alias, password) instanceof PrivateKey))
                throw new GeneralSecurityException("Not a private key");
            String fingerprint = HexFormat.of().withUpperCase().formatHex(
                MessageDigest.getInstance("SHA-256").digest(store.getCertificate(alias).getEncoded()));
            if (!fingerprint.equals("AC5CF8ECDF5E6078E1C3628739F2268A59D447298235E9C410200FA32BC0DBE0"))
                throw new GeneralSecurityException("Certificate mismatch");
            System.out.println("PKCS12 private key and expected certificate verified using Gradle password");
        } catch (Exception e) {
            System.err.println("::error::PKCS12 private-key or certificate verification failed (" + e.getClass().getSimpleName() + ")");
            System.exit(1);
        } finally {
            Arrays.fill(password, '\0');
        }
    }
}
