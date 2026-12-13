import java.io.IOException;
class FilenameCounterexample {
    private static final String STAGE_PREFIX = "PreferansLab-export-";
    static String filename(String requested) throws IOException {
        String name = requested.trim();
        if (name.isEmpty() || name.length() > 84 || name.startsWith(".") || name.startsWith(STAGE_PREFIX) ||
                name.indexOf('/') >= 0 || name.indexOf('\\') >= 0 || name.chars().anyMatch(Character::isISOControl))
            throw new IOException("invalid filename");
        return name.endsWith(".json") ? name : name + ".json";
    }

    public static void main(String[] args) throws Exception {
        for (int n = 79; n <= 84; n++) {
            String normalized = filename("a".repeat(n));
            try {
                System.out.printf("%d -> %d -> %d%n", n, normalized.length(), filename(normalized).length());
            } catch (IOException bad) {
                System.out.printf("%d -> %d -> IOException %s%n", n, normalized.length(), bad.getMessage());
            }
        }
    }
}
