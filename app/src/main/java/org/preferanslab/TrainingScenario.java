package org.preferanslab;

import android.content.Context;
import android.content.SharedPreferences;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.security.SecureRandom;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.UUID;
import java.util.concurrent.atomic.AtomicBoolean;

/** Versioned training-only data. A scenario can never enter session or ledger recovery. */
final class TrainingScenario {
    static { System.loadLibrary("preferans_jni"); }
    static final String SCHEMA = "org.preferanslab.training-position/1";
    static final String STORE = "training_positions_v1";
    static final String DRAFT = "draft";
    static final long DECK = 0xffffffffL;
    static final int MAX_BRANCHES = 256;
    private static final List<String> SOURCES = Arrays.asList("random", "editor", "literature", "experiment", "glossary", "archive");
    static final String EXTRA = "training_document";
    static final String AUCTION = "training_auction";
    private static final SecureRandom RANDOM = new SecureRandom();

    final String id, source, sourceId, title, publicSeed, note;
    final int first, leader, declarer, mode, profile, level, whistMask;
    final int viewer, sampleBudget;
    final long analysisSeed;
    final boolean open, hindsight;
    private final long[] masks;
    private final int[] table, tricks, prefix, talon, recorded, cursor;
    private final List<int[]> lines;

    static native String randomHands(long seed, int cards, int mode, int first, int declarer, int profile, int level);
    private static native String view(long[] masks, int[] config, int[] tricks, int[] table, int[] prefix,
                                      int[] talon, int[] line, long analysis, int viewer, boolean open,
                                      int samples, int action, AtomicBoolean cancellation, boolean unknownSyntheticDiscard);

    private TrainingScenario(JSONObject j) throws JSONException {
        keys(j, "schema", "id", "source", "sourceId", "title", "note", "publicSeed", "first", "leader", "declarer",
                "mode", "profile", "level", "whistMask", "viewer", "samples", "analysis", "open", "hindsight", "hands", "voids",
                "played", "out", "discard", "table", "tricks", "prefix", "talon", "recorded", "cursor", "lines");
        if (!SCHEMA.equals(j.get("schema"))) throw new JSONException("Unsupported training document");
        id = string(j, "id", 36);
        if (!UUID.fromString(id).toString().equals(id)) throw new JSONException("Invalid scenario ID");
        source = string(j, "source", 16);
        if (!SOURCES.contains(source)) throw new JSONException("Unknown position source");
        sourceId = string(j, "sourceId", 256);
        title = string(j, "title", 120);
        note = string(j, "note", 1024);
        publicSeed = string(j, "publicSeed", 24);
        open = flag(j, "open");
        hindsight = flag(j, "hindsight");
        if (!publicSeed.isEmpty() && (!source.equals("random") || !open))
            throw new JSONException("Seed disclosure is only supported for open random positions");
        if (!publicSeed.isEmpty()) Long.parseLong(publicSeed);
        first = number(j.get("first"), 0, 2);
        leader = number(j.get("leader"), 0, 2);
        declarer = number(j.get("declarer"), 0, 2);
        mode = number(j.get("mode"), -1, 5);
        profile = number(j.get("profile"), 0, 2);
        level = number(j.get("level"), 0, 10);
        if (level != 0 && level < 6) throw new JSONException("Invalid contract level");
        whistMask = number(j.get("whistMask"), -1, 7);
        viewer = number(j.get("viewer"), 0, 2);
        sampleBudget = number(j.get("samples"), 1, 128);
        Object analysis = j.get("analysis");
        if (!(analysis instanceof Integer || analysis instanceof Long)) throw new JSONException("Invalid analysis seed");
        analysisSeed = ((Number) analysis).longValue();
        long[] hands = masks(j.getJSONArray("hands"));
        long[] voids = masks(j.getJSONArray("voids"));
        masks = new long[]{hands[0], hands[1], hands[2], uint(j.get("played")), uint(j.get("out")),
                uint(j.get("discard")), voids[0], voids[1], voids[2]};
        table = ints(j.getJSONArray("table"), 2, 31);
        tricks = ints(j.getJSONArray("tricks"), 3, 10);
        prefix = ints(j.getJSONArray("prefix"), 30, 31);
        talon = ints(j.getJSONArray("talon"), 2, 31);
        recorded = ints(j.getJSONArray("recorded"), 30, 31);
        cursor = ints(j.getJSONArray("cursor"), 30, 31);
        JSONArray array = j.getJSONArray("lines");
        if (array.length() > MAX_BRANCHES) throw new JSONException("Too many stored continuations");
        lines = new ArrayList<>();
        HashSet<String> seen = new HashSet<>();
        for (int i = 0; i < array.length(); ++i) {
            int[] line = ints(array.getJSONArray(i), 30, 31);
            if (line.length == 0 || !seen.add(Arrays.toString(line))) throw new JSONException("Duplicate or empty continuation");
            lines.add(line);
        }
    }

    private static void keys(JSONObject j, String... names) throws JSONException {
        if (j.length() != names.length) throw new JSONException("Unknown or missing training fields");
        for (String name : names) if (!j.has(name)) throw new JSONException("Missing " + name);
    }

    private static String string(JSONObject j, String key, int max) throws JSONException {
        Object value = j.get(key);
        if (!(value instanceof String) || ((String) value).length() > max ||
                ((String) value).chars().anyMatch(Character::isISOControl)) throw new JSONException("Invalid " + key);
        return (String) value;
    }

    private static boolean flag(JSONObject j, String key) throws JSONException {
        Object value = j.get(key);
        if (!(value instanceof Boolean)) throw new JSONException("Invalid " + key);
        return (Boolean) value;
    }

    private static int number(Object o, int min, int max) throws JSONException {
        if (!(o instanceof Integer || o instanceof Long) || ((Number)o).longValue() < min ||
                ((Number)o).longValue() > max) throw new JSONException("Invalid position number");
        return ((Number)o).intValue();
    }

    private static long uint(Object o) throws JSONException {
        if (!(o instanceof Integer || o instanceof Long) || ((Number)o).longValue() < 0 ||
                ((Number)o).longValue() > DECK) throw new JSONException("Invalid card mask");
        return ((Number)o).longValue();
    }

    private static long[] masks(JSONArray a) throws JSONException {
        if (a.length() != 3) throw new JSONException("Three seats required");
        return new long[]{uint(a.get(0)), uint(a.get(1)), uint(a.get(2))};
    }

    private static int[] ints(JSONArray a, int maxLength, int maxValue) throws JSONException {
        if (a.length() > maxLength) throw new JSONException("Position sequence too long");
        int[] values = new int[a.length()];
        for (int i = 0; i < values.length; i++) values[i] = number(a.get(i), 0, maxValue);
        return values;
    }

    static JSONObject empty(String source, String sourceId, String title, int mode, int profile, int level,
                            int first, int declarer, int viewer, int budget, boolean open) throws JSONException {
        return new JSONObject().put("schema", SCHEMA).put("id", UUID.randomUUID().toString()).put("source", source)
                .put("sourceId", sourceId).put("title", title).put("note", "").put("publicSeed", "").put("first", first)
                .put("leader", first).put("declarer", declarer).put("mode", mode).put("profile", profile)
                .put("level", level).put("whistMask", -1).put("viewer", viewer).put("samples", budget).put("analysis", RANDOM.nextLong())
                .put("open", open).put("hindsight", false).put("played", 0).put("out", 0).put("discard", 0)
                .put("hands", new JSONArray(new long[3])).put("voids", new JSONArray(new long[3]))
                .put("table", new JSONArray()).put("tricks", new JSONArray(new int[3])).put("prefix", new JSONArray())
                .put("talon", new JSONArray()).put("recorded", new JSONArray()).put("cursor", new JSONArray())
                .put("lines", new JSONArray());
    }

    /** Shared portable projection for immutable completed research lines. */
    static TrainingScenario experiment(String sourceId, String title, int mode, int first, int declarer,
                                       int viewer, int budget, long[] hands, long unused, boolean full,
                                       int[] recorded, int cursor, int[] alternative, boolean open, String note)
            throws JSONException {
        JSONObject root=empty("experiment",sourceId,title,mode,0,0,first,declarer,viewer,budget,open)
                .put("hands",new JSONArray(hands)).put("hindsight",true)
                .put(full?"discard":"out",unused).put("recorded",new JSONArray(recorded))
                .put("cursor",new JSONArray(Arrays.copyOf(recorded,cursor))).put("note",note);
        if(alternative!=null)root.put("lines",new JSONArray().put(new JSONArray(alternative)));
        return validate(root);
    }

    static TrainingScenario random(int count, int mode, int profile, int level, int first, int declarer,
                                   int viewer, int budget, boolean open, String requestedSeed) throws JSONException {
        if (!open && !requestedSeed.isEmpty()) throw new JSONException("Blind training uses a private random draw");
        long seed = requestedSeed.isEmpty() ? RANDOM.nextLong() : Long.parseLong(requestedSeed);
        JSONObject draw = new JSONObject(randomHands(seed, count, mode, first, declarer, profile, level));
        JSONObject j = empty("random", count < 10 ? "generated-short" : "generated-full", "Случайная раздача",
                mode, profile, level, first, declarer, viewer, budget, open);
        for (String key : new String[]{"hands", "out", "discard", "talon"}) j.put(key, draw.get(key));
        if (open) j.put("publicSeed", Long.toString(seed));
        return validate(j);
    }

    static TrainingScenario cataloguePosition(JSONObject item, int viewer, int budget, boolean open) throws JSONException {
        int first = item.getInt("leader");
        JSONObject j = empty(item.getString("source"), item.getString("provenance"), item.getString("title"),
            item.getInt("mode"), item.optInt("profile"), item.optInt("level",0), first, item.getInt("declarer"),
            viewer,budget,open);
        for(String key:new String[]{"hands","discard","out","talon","recorded","cursor","lines"})
            if(item.has(key))j.put(key,item.get(key));
        j.put("hindsight", item.optBoolean("revealed",false));
        j.put("note",item.getString("note"));
        return validate(j);
    }

    static TrainingScenario validate(JSONObject j) throws JSONException {
        TrainingScenario scenario = new TrainingScenario(j);
        scenario.at(new int[0], 0, scenario.sampleBudget, null);
        if (scenario.recorded.length > 0) scenario.at(scenario.recorded, 0, scenario.sampleBudget, null);
        if (scenario.cursor.length > 0) scenario.at(scenario.cursor, 0, scenario.sampleBudget, null);
        for (int[] line : scenario.lines) scenario.at(line, 0, scenario.sampleBudget, null);
        return scenario;
    }

    static TrainingScenario fromPortable(byte[] data) throws IOException, JSONException {
        return fromPortable(PortableDeal.parseDocument(data));
    }

    static TrainingScenario fromPortable(JSONObject j) throws JSONException {
        if (!flag(j, "open")) throw new JSONException("Blind sessions are private to the application");
        return validate(j.put("hindsight", true));
    }

    boolean automaticExperiment() { return source.equals("experiment") && sourceId.startsWith("automatic/"); }

    JSONObject at(int[] path, int action, int samples, AtomicBoolean cancel) throws JSONException {
        return new JSONObject(view(masks, new int[]{first, leader, declarer, mode, profile * 16 + level, whistMask},
                tricks, table, prefix, talon, path, analysisSeed, viewer, open, samples, action, cancel, automaticExperiment()));
    }

    JSONObject document() throws JSONException {
        return new JSONObject().put("schema", SCHEMA).put("id", id).put("source", source).put("sourceId", sourceId)
                .put("title", title).put("note", note).put("publicSeed", publicSeed).put("first", first).put("leader", leader)
                .put("declarer", declarer).put("mode", mode).put("profile", profile).put("level", level).put("whistMask", whistMask)
                .put("viewer", viewer).put("samples", sampleBudget).put("analysis", analysisSeed)
                .put("open", open).put("hindsight", hindsight).put("hands", new JSONArray(Arrays.copyOfRange(masks, 0, 3)))
                .put("voids", new JSONArray(Arrays.copyOfRange(masks, 6, 9))).put("played", masks[3])
                .put("out", masks[4]).put("discard", masks[5]).put("table", new JSONArray(table))
                .put("tricks", new JSONArray(tricks)).put("prefix", new JSONArray(prefix)).put("talon", new JSONArray(talon))
                .put("recorded", new JSONArray(recorded)).put("cursor", new JSONArray(cursor)).put("lines", jsonLines(lines));
    }

    private static JSONArray jsonLines(List<int[]> lines) throws JSONException {
        JSONArray array = new JSONArray();
        for (int[] line : lines) array.put(new JSONArray(line));
        return array;
    }

    TrainingScenario atCursor(int[] path, List<int[]> leaves, int budget, boolean seen) throws JSONException {
        // Paths were validated at append and are checked again every time a document is loaded.
        return new TrainingScenario(document().put("cursor", new JSONArray(path)).put("lines", jsonLines(leaves))
                .put("samples", budget).put("hindsight", hindsight || seen));
    }

    TrainingScenario perspective(int seat, boolean reveal) throws JSONException {
        if (!open && !reveal && seat != viewer) throw new JSONException("Changing seats reveals a previously hidden hand");
        return new TrainingScenario(document().put("viewer", seat).put("open", open || reveal)
                .put("hindsight", hindsight || reveal || seat != viewer));
    }

    int[] recorded() { return recorded.clone(); }
    int[] cursor() { return cursor.clone(); }
    List<int[]> variations() {
        List<int[]> result = new ArrayList<>();
        for (int[] line : lines) result.add(line.clone());
        return result;
    }

    int actionCount() {
        return Long.bitCount(masks[0] | masks[1] | masks[2]);
    }

    static SharedPreferences storage(Context context) { return context.getSharedPreferences(STORE, Context.MODE_PRIVATE); }

    void save(Context context, String key) throws IOException, JSONException {
        String encoded = document().toString();
        if (encoded.getBytes(StandardCharsets.UTF_8).length > PortableDeal.MAX_BYTES)
            throw new IOException("Training document too large");
        if (!storage(context).edit().putString(key, encoded).commit()) throw new IOException("Cannot save training position");
    }

    static TrainingScenario read(Context context, String key) throws JSONException {
        String data = storage(context).getString(key, null);
        if (data == null) throw new JSONException("Saved training position absent");
        return validate(new JSONObject(data));
    }

    byte[] export() throws IOException, JSONException {
        if (!open) throw new IOException("Reveal the training position explicitly before exporting it");
        byte[] bytes = document().toString().getBytes(StandardCharsets.UTF_8);
        if (bytes.length > PortableDeal.MAX_BYTES) throw new IOException("Training document too large");
        return bytes;
    }

    static int[] cards(String text) {
        if (text.trim().isEmpty()) return new int[0];
        String[] parts = text.trim().split("\\s+");
        if (parts.length > 32) throw new IllegalArgumentException("Слишком много карт");
        int[] result = new int[parts.length];
        long mask = 0;
        for (int i = 0; i < parts.length; i++) {
            String name = parts[i].toUpperCase(java.util.Locale.ROOT);
            if (name.length() != 2) throw new IllegalArgumentException("Карта " + name);
            int suit = "SHDC".indexOf(name.charAt(0));
            int rank = "AKQJT987".indexOf(name.charAt(1));
            if (suit < 0 || rank < 0) throw new IllegalArgumentException("Карта " + name);
            result[i] = suit * 8 + rank;
            long bit = 1L << result[i];
            if ((mask & bit) != 0) throw new IllegalArgumentException("Карта повторена " + name);
            mask |= bit;
        }
        return result;
    }

    static long cardMask(String text) {
        long mask = 0;
        for (int card : cards(text)) mask |= 1L << card;
        return mask;
    }
}
