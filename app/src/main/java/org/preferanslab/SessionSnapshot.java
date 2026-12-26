package org.preferanslab;

import android.util.JsonReader;
import android.util.JsonToken;
import android.util.Xml;
import java.io.File;
import java.io.FileInputStream;
import org.xmlpull.v1.XmlPullParser;
import java.io.IOException;
import java.io.StringReader;
import java.util.Arrays;
import java.util.HashSet;
import java.util.Iterator;
import java.util.Set;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/** The persisted competitive session formats. Validation runs before rendering or writing. */
final class SessionSnapshot {
    static final int VERSION = 2;
    private static final String BASE =
        "version seed analysis leader number declared discard selected open recorded hint autoUsed auction defence path pool mountain rounds whists";
    private static final String ADDITIONS =
        "modernBotPolicy profile streak initialMountain revealUnplayed adviceLog adviceLogTruncated";
    private static final String V1 = BASE + " " + ADDITIONS;
    private static final String V2 = V1 + " paused";
    private static final String ROUND = "number contract settlement";
    private static final String ROUND_WITH_STATS = ROUND + " id profile bid declarer tricks unplayed whistMask category";
    private static final String ADVICE =
        "kind phase seat auctionPrefix defencePrefix playPrefix selected confirmedDiscard declared samples openMisere payload";
    private static final long MASK = 0xffffffffL;

    private SessionSnapshot() {}

    static boolean emptyPreferences(File path) throws Exception {
        try (FileInputStream stream = new FileInputStream(path)) {
            XmlPullParser xml = Xml.newPullParser();
            xml.setInput(stream, "UTF-8");
            return xml.nextTag() == XmlPullParser.START_TAG && "map".equals(xml.getName())
                && xml.nextTag() == XmlPullParser.END_TAG && xml.next() == XmlPullParser.END_DOCUMENT;
        }
    }

    static JSONObject read(String raw, int profile) throws IOException, JSONException {
        return normalize(readObject(raw), profile);
    }

    static JSONObject readObject(String raw) throws IOException, JSONException {
        try (JsonReader reader = new JsonReader(new StringReader(raw))) {
            Object value = readValue(reader, 0);
            expect(value instanceof JSONObject && reader.peek() == JsonToken.END_DOCUMENT, "invalid session JSON");
            return (JSONObject)value;
        }
    }

    // JsonReader rejects non-JSON input. Keep integer representation and reject duplicate members.
    private static Object readValue(JsonReader reader, int depth) throws IOException, JSONException {
        expect(depth < 40, "session JSON is nested too deeply");
        switch (reader.peek()) {
            case BEGIN_OBJECT:
                JSONObject object = new JSONObject();
                reader.beginObject();
                while (reader.hasNext()) {
                    String key = reader.nextName();
                    expect(!object.has(key), "duplicate session field");
                    object.put(key, readValue(reader, depth + 1));
                }
                reader.endObject();
                return object;
            case BEGIN_ARRAY:
                JSONArray array = new JSONArray();
                reader.beginArray();
                while (reader.hasNext()) array.put(readValue(reader, depth + 1));
                reader.endArray();
                return array;
            case STRING: return reader.nextString();
            case NUMBER:
                String number = reader.nextString();
                try {
                    if (number.matches("-?(0|[1-9][0-9]*)")) return Long.valueOf(number);
                    double decimal = Double.parseDouble(number);
                    expect(Double.isFinite(decimal), "non-finite session number");
                    return decimal;
                } catch (NumberFormatException e) {
                    throw new JSONException("session number out of range");
                }
            case BOOLEAN: return reader.nextBoolean();
            case NULL: reader.nextNull(); return JSONObject.NULL;
            default: throw new JSONException("invalid session JSON value");
        }
    }

    static JSONObject normalize(JSONObject j, int profile) throws JSONException {
        long version = integer(j.get("version"), 1, VERSION);
        if (version == 1) {
            Set<String> actual = keys(j);
            // Oldest pool schema and the documented pre-policy recovery fixtures.
            // Authenticated release predecessors always write the complete v1 schema.
            Set<String> early = names(V1);
            early.remove("modernBotPolicy");
            Set<String> reduced = new HashSet<>(early);
            reduced.remove("adviceLog");
            reduced.remove("initialMountain");
            // The 0.4.5 development branch briefly wrote the full schema plus a pause bit as v1.
            boolean developmentPause = actual.equals(names(V2));
            expect(developmentPause || actual.equals(names(V1)) || actual.equals(names(BASE))
                || actual.equals(early) || actual.equals(reduced), "invalid version 1 session fields");
            if (!j.has("modernBotPolicy")) j.put("modernBotPolicy", false);
            if (!j.has("profile")) j.put("profile", 0);
            if (!j.has("streak")) j.put("streak", 0);
            if (!j.has("initialMountain")) j.put("initialMountain", new JSONArray(new int[3]));
            if (!j.has("revealUnplayed")) j.put("revealUnplayed", false);
            if (!j.has("adviceLog")) j.put("adviceLog", new JSONArray());
            if (!j.has("adviceLogTruncated")) j.put("adviceLogTruncated", false);
            // Signed v1 predecessors have no pause bit. They recover auto history paused.
            if (!developmentPause) j.put("paused", bool(j, "autoUsed") && !bool(j, "recorded"));
            j.put("version", VERSION);
        }
        Set<String> fields=keys(j);
        if(fields.equals(names(V2+" opponentPolicyVersion"))){
            expect(bool(j,"modernBotPolicy")&&integer(j.get("opponentPolicyVersion"),2,2)==2,
                "invalid opponent policy revision");
        }else expect(fields.equals(names(V2)), "invalid version 2 session fields");
        expect(integer(j.get("profile"), 0, 2) == profile, "session convention mismatch");
        integer(j.get("leader"), 0, 2);
        integer(j.get("streak"), 0, 2);
        long number = integer(j.get("number"), 1, Integer.MAX_VALUE);
        integer(j.get("seed"), Long.MIN_VALUE, Long.MAX_VALUE);
        integer(j.get("analysis"), Long.MIN_VALUE, Long.MAX_VALUE);
        integer(j.get("declared"), -1, 25);
        mask(j.get("discard"));
        mask(j.get("selected"));
        for (String key : new String[]{"open", "modernBotPolicy", "revealUnplayed", "recorded", "hint",
                                      "autoUsed", "adviceLogTruncated", "paused"}) bool(j, key);
        array(j.getJSONArray("auction"), 0, 60, -1, 25);
        array(j.getJSONArray("defence"), 0, 2, 0, 1);
        cards(j.getJSONArray("path"));
        vector(j.getJSONArray("initialMountain"));
        totals(j);
        JSONArray rounds = j.getJSONArray("rounds");
        expect(rounds.length() == number - (bool(j, "recorded") ? 0 : 1), "ledger history count mismatch");
        validateLedger(j, rounds, profile);
        JSONArray log = j.getJSONArray("adviceLog");
        expect(log.length() <= 256, "advice log is too long");
        for (int i = 0; i < log.length(); i++) advice(log.getJSONObject(i));
        return j;
    }

    private static void advice(JSONObject entry) throws JSONException {
        expect(keys(entry).equals(names(ADVICE)), "invalid advice entry fields");
        String kind = text(entry, "kind");
        integer(entry.get("phase"), 0, 5);
        integer(entry.get("seat"), 0, 0);
        integer(entry.get("declared"), -1, 25);
        integer(entry.get("samples"), 1, 512);
        mask(entry.get("selected"));
        mask(entry.get("confirmedDiscard"));
        bool(entry, "openMisere");
        array(entry.getJSONArray("auctionPrefix"), 0, 60, -1, 25);
        array(entry.getJSONArray("defencePrefix"), 0, 2, 0, 1);
        cards(entry.getJSONArray("playPrefix"));
        JSONObject payload = entry.getJSONObject("payload");
        switch (kind) {
            case "card":
            case "auction":
            case "whist":
            case "automatic-forced":
            case "automatic-equivalent":
            case "auto-auction":
            case "auto-whist":
                expect(keys(payload).equals(names("recommendation explanation")), "invalid advice payload fields");
                integer(payload.get("recommendation"), -2, 31);
                text(payload, "explanation");
                break;
            case "card-estimates":
                expect(keys(payload).equals(names("recommendation worlds exact estimates")), "invalid card advice fields");
                integer(payload.get("recommendation"), 0, 31);
                count(payload.get("worlds"));
                bool(payload, "exact");
                JSONArray estimates = payload.getJSONArray("estimates");
                expect(estimates.length() <= 32, "invalid card estimate count");
                for (int i = 0; i < estimates.length(); i++) {
                    JSONObject row = estimates.getJSONObject(i);
                    expect(keys(row).equals(names("card mean zero votes")), "invalid card estimate fields");
                    integer(row.get("card"), 0, 31);
                    Object mean = row.get("mean");
                    expect(mean instanceof Number && ((Number)mean).doubleValue() >= 0
                        && ((Number)mean).doubleValue() <= 10, "invalid expected trick count");
                    count(row.get("zero"));
                    count(row.get("votes"));
                }
                break;
            case "auto-discard":
            case "auto-declaration":
                boolean revised=keys(payload).equals(names("recommendedDiscard recommendedBid worlds successes result"));
                expect(revised||keys(payload).equals(names("recommendedDiscard recommendedBid worlds successes")),
                    "invalid automatic discard advice fields");
                recommended(payload);
                count(payload.get("worlds"));
                count(payload.get("successes"));
                if(revised){
                    JSONObject result=payload.getJSONObject("result");
                    pickupResult(result,entry);
                    expect(result.has("policy")&&result.getLong("recommendedDiscard")==payload.getLong("recommendedDiscard")
                        &&result.getInt("recommendedBid")==payload.getInt("recommendedBid")
                        &&result.getInt("worlds")==payload.getInt("worlds")
                        &&result.getInt("successes")==payload.getInt("successes"),"automatic pickup evidence mismatch");
                }
                break;
            case "pickup":
            case "declaration":
                expect(keys(payload).equals(names("recommendedDiscard recommendedBid required allowedBidMask twelve result")),
                    "invalid pickup advice fields");
                recommended(payload);
                mask(payload.get("required"));
                integer(payload.get("allowedBidMask"), 0, MASK);
                integer(payload.get("twelve"), 0, MASK);
                pickupResult(payload.getJSONObject("result"),entry);
                break;
            default: throw new JSONException("unknown advice kind");
        }
    }

    private static void recommended(JSONObject row) throws JSONException {
        expect(Long.bitCount(integer(row.get("recommendedDiscard"), 0, MASK)) == 2, "invalid recommended discard");
        integer(row.get("recommendedBid"), 0, 25);
    }

    private static void count(Object value) throws JSONException {
        integer(value, 0, Long.MAX_VALUE);
    }

    private static void pickupResult(JSONObject result,JSONObject entry) throws JSONException {
        String legacy="worlds legalDiscards recommendedDiscard recommendedBid successes candidateKeys ddRequests rows";
        boolean revised=keys(result).equals(names(legacy+" uniqueWorlds policy"));
        expect(revised||keys(result).equals(names(legacy)), "invalid pickup result fields");
        if(revised){
            expect(PickupAdvisor.POLICY.equals(text(result,"policy")),"invalid pickup policy");
            long worlds=integer(result.get("worlds"),1,128);
            expect(worlds==integer(entry.get("samples"),1,128)
                &&worlds==integer(result.get("uniqueWorlds"),1,128),"pickup world count mismatch");
            integer(result.get("successes"),0,worlds);
        }
        recommended(result);
        for (String key : new String[]{"worlds", "legalDiscards", "successes", "candidateKeys", "ddRequests"}) count(result.get(key));
        JSONArray rows = result.getJSONArray("rows");
        for (int i = 0; i < rows.length(); i++) {
            JSONObject row = rows.getJSONObject(i);
            expect(keys(row).equals(names("mode discard histogram")), "invalid pickup estimate fields");
            integer(row.get("mode"), 0, 5);
            expect(Long.bitCount(integer(row.get("discard"), 0, MASK)) == 2, "invalid pickup estimate discard");
            JSONArray histogram=row.getJSONArray("histogram");
            array(histogram, 11, 11, 0, Integer.MAX_VALUE);
            if(revised){
                long mass=0;for(int k=0;k<11;k++)mass+=integer(histogram.get(k),0,128);
                expect(mass==result.getInt("worlds"),"pickup histogram mass mismatch");
            }
        }
    }

    private static void validateLedger(JSONObject j, JSONArray rounds, int profile) throws JSONException {
        int[][] sum = new int[5][3];
        Set<String> ids = new HashSet<>();
        for (int r = 0; r < rounds.length(); r++) {
            JSONObject row = rounds.getJSONObject(r);
            Set<String> fields = keys(row);
            expect(fields.equals(names(ROUND)) || fields.equals(names(ROUND_WITH_STATS)), "invalid round fields");
            integer(row.get("number"), r + 1, r + 1);
            text(row, "contract");
            if (row.has("id")) {
                String id = text(row, "id");
                expect(id.matches("[0-9a-f]{1,16}:[0-9a-f]{1,16}") && ids.add(id), "invalid or repeated deal identity");
                integer(row.get("profile"), profile, profile);
                integer(row.get("bid"), -1, 25);
                integer(row.get("declarer"), -1, 2);
                integer(row.get("whistMask"), 0, 7);
                expect(Arrays.asList("auto", "manual", "assisted").contains(text(row, "category")), "invalid statistics category");
                boolean skipped = bool(row, "unplayed");
                JSONArray tricks = row.getJSONArray("tricks");
                array(tricks, 3, 3, 0, 10);
                expect(tricks.getInt(0) + tricks.getInt(1) + tricks.getInt(2) == (skipped ? 0 : 10),
                    "invalid completed trick counts");
            }
            JSONObject settlement = row.getJSONObject("settlement");
            expect(keys(settlement).equals(names("pool mountain whists")), "invalid settlement fields");
            sum = accumulateRound(sum,row,profile);
        }
        JSONArray[] stored = totals(j);
        for (int i = 0; i < sum.length; i++) {
            for (int p = 0; p < 3; p++) expect(sum[i][p] == stored[i].getLong(p), "inconsistent cumulative score");
        }
    }

    static int unclassifiedOrdinal(JSONObject row, int profile) throws JSONException {
        expect(keys(row).equals(names(ROUND)), "invalid unclassified ledger fields");
        int ordinal=(int)integer(row.get("number"),1,Integer.MAX_VALUE);
        text(row,"contract");
        JSONObject settlement=row.getJSONObject("settlement");
        expect(keys(settlement).equals(names("pool mountain whists")), "invalid settlement fields");
        validateRawRound(row,profile,null);
        return ordinal;
    }

    static boolean sameSettlement(JSONObject stored, JSONObject replayed, int profile) throws JSONException {
        JSONArray[] first = rawTotals(stored,profile), second = rawTotals(replayed,profile);
        for (int i = 0; i < first.length; i++) {
            for (int seat = 0; seat < 3; seat++) if (first[i].getInt(seat) != second[i].getInt(seat)) return false;
        }
        return true;
    }

    // Structural validation of a raw settlement differs from balances.
    private static JSONArray[] rawTotals(JSONObject j,int profile) throws JSONException {
        expect(keys(j).equals(names("pool mountain whists")), "invalid settlement fields");
        JSONArray[] lines = scoreLines(j);
        for(int i=0;i<lines.length;i++)
            array(lines[i],3,3,i==1&&profile==RawSettlement.LENINGRAD?-RawSettlement.MAX_CREDIT:0,Integer.MAX_VALUE);
        return lines;
    }

    static int[][] validateRawRound(JSONObject row,int profile,int[] priorMountain) throws JSONException {
        JSONArray[] lines=rawTotals(row.getJSONObject("settlement"),profile);
        int[][] delta=new int[5][3];
        for(int i=0;i<5;i++)for(int p=0;p<3;p++)delta[i][p]=lines[i].getInt(p);
        int[] tricks=null;int bid=-1,declarer=-1;boolean skipped=false;
        if(row.has("id")){
            integer(row.get("profile"),profile,profile);
            bid=(int)integer(row.get("bid"),-1,25);
            declarer=(int)integer(row.get("declarer"),-1,2);
            skipped=bool(row,"unplayed");
            JSONArray t=row.getJSONArray("tricks");array(t,3,3,0,10);
            tricks=new int[]{t.getInt(0),t.getInt(1),t.getInt(2)};
            expect(tricks[0]+tricks[1]+tricks[2]==(skipped?0:10),"invalid completed trick counts");
            if(profile==RawSettlement.LENINGRAD&&bid==-1&&declarer==-1&&!skipped)
                integer(row.get("whistMask"),0,0);
        }
        try{RawSettlement.validate(delta,profile,bid,declarer,skipped,tricks,priorMountain);}
        catch(IllegalArgumentException invalid){throw new JSONException(invalid.getMessage());}
        return delta;
    }

    static int[][] accumulateRound(int[][] balance,JSONObject row,int profile) throws JSONException {
        try{return RawSettlement.added(balance,validateRawRound(row,profile,balance[1]));}
        catch(IllegalArgumentException invalid){throw new JSONException(invalid.getMessage());}
    }

    private static JSONArray[] totals(JSONObject j) throws JSONException {
        JSONArray[] lines=scoreLines(j);
        for(JSONArray line:lines)vector(line);
        return lines;
    }

    private static JSONArray[] scoreLines(JSONObject j) throws JSONException {
        JSONArray whists = j.getJSONArray("whists");
        expect(whists.length() == 3, "invalid whist matrix");
        JSONArray[] lines = {j.getJSONArray("pool"), j.getJSONArray("mountain"),
            whists.getJSONArray(0), whists.getJSONArray(1), whists.getJSONArray(2)};
        return lines;
    }

    private static void vector(JSONArray values) throws JSONException {
        array(values, 3, 3, 0, Integer.MAX_VALUE);
    }

    private static void cards(JSONArray values) throws JSONException {
        array(values, 0, 30, 0, 31);
        long seen = 0;
        for (int i = 0; i < values.length(); i++) {
            long bit = 1L << values.getInt(i);
            expect((seen & bit) == 0, "repeated card in play history");
            seen |= bit;
        }
    }

    private static void array(JSONArray values, int min, int max, int lo, int hi) throws JSONException {
        expect(values.length() >= min && values.length() <= max, "invalid session array length");
        for (int i = 0; i < values.length(); i++) integer(values.get(i), lo, hi);
    }

    private static void mask(Object value) throws JSONException {
        expect(Long.bitCount(integer(value, 0, MASK)) <= 2, "invalid card mask");
    }

    private static long integer(Object value, long min, long max) throws JSONException {
        expect(value instanceof Integer || value instanceof Long, "expected session integer");
        long n = ((Number)value).longValue();
        expect(n >= min && n <= max, "session integer out of range");
        return n;
    }

    private static boolean bool(JSONObject object, String key) throws JSONException {
        Object value = object.get(key);
        expect(value instanceof Boolean, "expected session boolean");
        return (Boolean)value;
    }

    private static String text(JSONObject object, String key) throws JSONException {
        Object value = object.get(key);
        expect(value instanceof String && !((String)value).isEmpty(), "expected session text");
        return (String)value;
    }

    private static Set<String> keys(JSONObject object) {
        Set<String> result = new HashSet<>();
        for (Iterator<String> it = object.keys(); it.hasNext();) result.add(it.next());
        return result;
    }

    private static Set<String> names(String fields) {
        return new HashSet<>(Arrays.asList(fields.split(" ")));
    }

    private static void expect(boolean good, String message) throws JSONException {
        if (!good) throw new JSONException(message);
    }
}
