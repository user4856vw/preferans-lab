package org.preferanslab;

import android.content.Context;
import android.content.SharedPreferences;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Comparator;
import java.util.List;
import java.util.Map;
import java.util.UUID;

/** App-private archive. IDs, titles and deletions belong exclusively to this preferences file. */
final class DealArchive {
    static final String STORE = "completed_deal_archive_v1";
    static { System.loadLibrary("preferans_jni"); }

    private final SharedPreferences preferences;

    DealArchive(Context context) {
        preferences = context.getSharedPreferences(STORE, Context.MODE_PRIVATE);
    }

    static final class Entry {
        final String id, title, contract;
        final JSONObject data;
        final int[] variation;
        final int number;

        Entry(String id, JSONObject data) throws JSONException {
            if (integer(data, "archiveVersion") != 1 || !flag(data, "completed"))
                throw new JSONException("unsupported archive entry");
            this.id = id;
            this.data = data;
            JSONObject table = data.optJSONObject("snapshot");
            JSONObject fixture = data.optJSONObject("fixture");
            if ((table == null) == (fixture == null) || (table != null && !flag(table, "recorded")))
                throw new JSONException("archive entry has no completed deal");
            number = integer(table != null ? table : fixture, table != null ? "number" : "dealNumber");
            if (number < 1) throw new JSONException("invalid deal number");
            title = data.optString("title", "Раздача " + number);
            contract = data.optString("contract", fixture == null ? "" : fixture.optString("contract"));
            variation = data.has("variation") ? integers(data.getJSONArray("variation"), 30) : null;
            if (variation != null && fixture == null) throw new JSONException("variation requires a portable original");
        }
    }

    List<Entry> list() {
        List<Entry> entries = new ArrayList<>();
        for (Map.Entry<String, ?> item : preferences.getAll().entrySet()) {
            if (!(item.getValue() instanceof String)) continue;
            try {
                entries.add(new Entry(item.getKey(), new JSONObject((String) item.getValue())));
            } catch (JSONException e) {
                android.util.Log.w("PreferansLab", "Unreadable deal archive entry preserved");
            }
        }
        entries.sort(Comparator.comparingLong((Entry entry) -> entry.data.optLong("savedAt")).reversed()
                .thenComparing(entry -> entry.id));
        return entries;
    }

    Entry read(String id) throws JSONException {
        String raw = preferences.getString(id, null);
        if (raw == null) throw new JSONException("archive entry is missing");
        return new Entry(id, new JSONObject(raw));
    }

    String save(JSONObject data) throws JSONException {
        JSONObject fixture=data.optJSONObject("fixture");
        if(fixture!=null){
            if(data.has("snapshot")||!fixture.has("trainingSource"))throw new JSONException("Invalid explicit archive entry");
            String id=studyIdentity(fixture);
            return writeOnce(id,data);
        }
        JSONObject snapshot = data.getJSONObject("snapshot");
        String identity = "deal:" + flag(data, "competitiveOrigin") + ":" + integer(snapshot, "profile")
                + ":" + integral(snapshot.get("seed")) + ":" + integral(snapshot.get("analysis"));
        return writeOnce(UUID.nameUUIDFromBytes(identity.getBytes(StandardCharsets.UTF_8)).toString(),data);
    }

    private String writeOnce(String id,JSONObject data) throws JSONException {
        synchronized (DealArchive.class) {
            if (preferences.contains(id)) return id;
            return write(id, new JSONObject(data.toString()).put("savedAt", System.currentTimeMillis()));
        }
    }

    private static String studyIdentity(JSONObject fixture) throws JSONException {
        Replay replay=Replay.fromShared(fixture);
        JSONObject origin=fixture.getJSONObject("trainingSource");
        String identity="explicit-auction:"+origin.getString("studyId")+":"+integer(origin,"viewer")+":"+replay.profile+
            ":"+replay.first+":"+Arrays.toString(replay.original)+":"+Arrays.toString(replay.talon)+":"+replay.discard+
            ":"+integer(fixture,"finalBid")+":"+Arrays.toString(eventValues(fixture,"auction","bid",60))+
            ":"+Arrays.toString(eventValues(fixture,"defence","whist",2))+":"+Arrays.toString(replay.recorded);
        return UUID.nameUUIDFromBytes(identity.getBytes(StandardCharsets.UTF_8)).toString();
    }

    String importCompleted(JSONObject shared) throws JSONException {
        return importPortable(PortableDeal.completed(shared));
    }

    String importPortable(PortableDeal file) throws JSONException {
        JSONObject entry = new JSONObject().put("archiveVersion", 1).put("completed", true)
                .put("fixture", file.fixture).put("title", file.title).put("savedAt", System.currentTimeMillis());
        if (file.variation != null) entry.put("variation", new JSONArray(file.variation));
        else if(file.fixture.has("trainingSource"))return writeOnce(studyIdentity(file.fixture),entry);
        return write(UUID.randomUUID().toString(), entry);
    }

    void rename(String id, String title) throws JSONException {
        String name = title.trim();
        if (name.isEmpty() || name.length() > 80) throw new JSONException("invalid archive title");
        write(id, read(id).data.put("title", name));
    }

    private String write(String id, JSONObject data) throws JSONException {
        new Entry(id, data);
        if (!preferences.edit().putString(id, data.toString()).commit())
            throw new IllegalStateException("archive write failed");
        return id;
    }

    void delete(String id) {
        if (!preferences.edit().remove(id).commit()) throw new IllegalStateException("archive delete failed");
    }

    static boolean flag(JSONObject data, String field) throws JSONException {
        Object value = data.get(field);
        if (!(value instanceof Boolean)) throw new JSONException("invalid archive flag");
        return (Boolean) value;
    }

    static int integer(JSONObject data, String field) throws JSONException {
        return Math.toIntExact(integral(data.get(field)));
    }

    static long integral(Object value) throws JSONException {
        if (!(value instanceof Integer) && !(value instanceof Long))
            throw new JSONException("invalid archive number");
        return ((Number) value).longValue();
    }

    static int[] integers(JSONArray array, int max) throws JSONException {
        if (array.length() > max) throw new JSONException("archive list exceeds limit");
        int[] values = new int[array.length()];
        for (int i = 0; i < values.length; i++) values[i] = Math.toIntExact(integral(array.get(i)));
        return values;
    }

    static long mask(Object value) throws JSONException {
        long cards = integral(value);
        if (cards < 0 || cards > 0xffffffffL) throw new JSONException("invalid archive card mask");
        return cards;
    }

    private static long[] hands(JSONArray array, long dead) throws JSONException {
        if (array.length() != 3 || Long.bitCount(dead) != 2) throw new JSONException("invalid archive deck");
        long seen = dead;
        long[] hands = new long[3];
        for (int i = 0; i < hands.length; i++) {
            hands[i] = mask(array.get(i));
            if (Long.bitCount(hands[i]) != 10 || (seen & hands[i]) != 0)
                throw new JSONException("invalid archive hand");
            seen |= hands[i];
        }
        return hands;
    }

    static final class Replay {
        final long[] original, playing;
        final int[] talon, recorded;
        final int first, declarer, mode, profile;
        final long discard;
        final boolean unplayed;
        final JSONObject distribution;
        final JSONObject terminal;

        Replay(JSONObject distribution, int first, int declarer, int mode, int profile, int[] recorded)
                throws JSONException {
            this.first = first;
            this.declarer = declarer;
            this.mode = mode;
            this.profile = profile;
            this.recorded = recorded;
            this.distribution = distribution;
            unplayed = flag(distribution, "unplayed");
            if (mode < -1 || mode > 5 || first < 0 || first > 2 || profile < 0 || profile > 2 ||
                    (mode == -1 ? declarer != -1 : declarer < 0 || declarer > 2) ||
                    (unplayed && (mode < 0 || mode == 5)) || recorded.length != (unplayed ? 0 : 30))
                throw new JSONException("archive is not a terminal deal");
            long talonMask = mask(distribution.get("talon"));
            talon = integers(distribution.getJSONArray("talonOrder"), 2);
            if (talon.length != 2 || talon[0] < 0 || talon[0] >= 32 || talon[1] < 0 || talon[1] >= 32 ||
                    ((1L << talon[0]) | (1L << talon[1])) != talonMask)
                throw new JSONException("invalid archive talon");
            discard = mask(distribution.get("discard"));
            original = hands(distribution.getJSONArray("original"), talonMask);
            playing = hands(distribution.getJSONArray("after"), mode == -1 ? talonMask : discard);
            long[] expected = original.clone();
            if (mode == -1) {
                if (discard != 0) throw new JSONException("discard in raspas");
            } else {
                if ((discard & ~(expected[declarer] | talonMask)) != 0)
                    throw new JSONException("discard outside declarer's pickup");
                expected[declarer] = (expected[declarer] | talonMask) & ~discard;
            }
            if (!Arrays.equals(expected, playing)) throw new JSONException("invalid archive pickup");
            terminal = at(recorded);
        }

        JSONObject at(int[] path) throws JSONException {
            return at(path, false);
        }

        JSONObject at(int[] path, boolean advise) throws JSONException {
            return new JSONObject(replay(playing, talon, first, declarer, mode, profile, discard, path, advise));
        }

        static Replay fromShared(JSONObject shared) throws JSONException {
            if (!DealExport.SCHEMA.equals(shared.optString("schema")))
                throw new JSONException("unsupported share format");
            if (shared.has("snapshot") || shared.has("seed") || shared.has("analysis"))
                throw new JSONException("private checkpoint fields cannot be part of a portable deal");
            if (integer(shared, "dealNumber") < 1) throw new JSONException("invalid deal number");
            boolean unplayed = flag(shared, "unplayed");
            // Older played exports needed no visibility metadata. For an
            // unplayed contract, require the original disclosure permission.
            if (unplayed && flag(shared, "competitive") && !flag(shared, "revealUnplayed"))
                throw new JSONException("this deal was saved without disclosure");
            JSONArray play = shared.getJSONArray("play");
            if (play.length() != (unplayed ? 0 : 30)) throw new JSONException("share is not complete");
            int[] cards = new int[play.length()];
            for (int i = 0; i < cards.length; i++) cards[i] = integer(play.getJSONObject(i), "card");
            int mode = flag(shared, "raspas") ? -1 : integer(shared, "trumpMode");
            if (mode < 0 && !flag(shared, "raspas")) throw new JSONException("missing contract");
            JSONObject distribution = new JSONObject().put("original", shared.getJSONArray("originalHands"))
                    .put("after", shared.getJSONArray("playingHands")).put("talon", shared.get("talon"))
                    .put("talonOrder", shared.getJSONArray("talonOrder")).put("discard", shared.get("discard"))
                    .put("unplayed", unplayed);
            Replay replay = new Replay(distribution, integer(shared, "firstHand"), integer(shared, "declarer"),
                    mode, integer(shared, "profileId"), cards);
            JSONArray actors = replay.terminal.getJSONArray("actors");
            for (int i = 0; i < cards.length; i++) {
                JSONObject move = play.getJSONObject(i);
                if (integer(move, "seat") != actors.getInt(i) || integer(move, "trick") != i / 3 + 1 ||
                        integer(move, "position") != i % 3)
                    throw new JSONException("invalid share move history");
            }
            if (!unplayed && !Arrays.equals(integers(shared.getJSONArray("tricks"), 3),
                    integers(replay.terminal.getJSONArray("tricks"), 3)))
                throw new JSONException("share score differs from the recorded play");
            if(shared.has("trainingSource"))validateStudy(shared,replay);
            return replay;
        }

        static Replay fromEntry(Entry entry) throws JSONException {
            JSONObject shared = storedFixture(entry);
            if (shared != null) return fromShared(shared);
            JSONObject snapshot = entry.data.getJSONObject("snapshot");
            int version = integer(snapshot, "version");
            if (version != 1 && version != SessionSnapshot.VERSION)
                throw new JSONException("unsupported archived snapshot");
            int first = integer(snapshot, "leader"), profile = integer(snapshot, "profile");
            int mode = integer(entry.data, "mode"), declarer = 0;
            int[] cards = integers(snapshot.getJSONArray("path"), 30);
            boolean allowUnplayed = !flag(entry.data, "competitiveOrigin") || snapshot.optBoolean("revealUnplayed");
            // A legacy archive may retain the result of an unwhisted contract under the original closed policy.
            if (cards.length == 0 && !allowUnplayed) return null;
            long seed = integral(snapshot.get("seed")), discard = mask(snapshot.get("discard"));
            String review;
            if (flag(entry.data, "withAuction")) {
                long analysis = integral(snapshot.get("analysis"));
                int[] bids = integers(snapshot.getJSONArray("auction"), 60);
                int declared = integer(snapshot, "declared");
                int[] defence = integers(snapshot.getJSONArray("defence"), 2);
                int streak = integer(snapshot, "streak");
                int[] mountain = integers(snapshot.getJSONArray("initialMountain"), 3);
                boolean policy = TableActivity.snapshotPolicy(snapshot);
                review = TableActivity.profileReviewVersioned(seed, analysis, first, bids, discard, declared,
                        defence, cards, profile, streak, mountain, allowUnplayed, policy);
                JSONObject model = new JSONObject(TableActivity.profileStateVersioned(seed, analysis, first,
                        bids, discard, declared, defence, cards, 1, flag(snapshot, "open"), 0, profile, streak,
                        mountain, policy));
                declarer = model.optInt("declarer", -1);
            } else {
                review = TableActivity.trainingReview(seed, first, mode, discard, cards);
            }
            return new Replay(new JSONObject(review), first, declarer, mode, profile, cards);
        }
    }

    // Explicit and older snapshot-plus-portable entries share one source for
    // inspection, replay and export. A concealed legacy result stays concealed.
    private static JSONObject storedFixture(Entry entry) throws JSONException {
        if(entry.data.has("fixture"))return entry.data.getJSONObject("fixture");
        if(!entry.data.has("portable"))return null;
        JSONObject snapshot=entry.data.getJSONObject("snapshot");
        boolean competition=flag(entry.data,"competitiveOrigin");
        int[] cards=integers(snapshot.getJSONArray("path"),30);
        if(competition&&cards.length==0&&!snapshot.optBoolean("revealUnplayed"))return null;
        JSONObject fixture=entry.data.getJSONObject("portable");
        if(competition!=flag(fixture,"competitive")||integer(snapshot,"number")!=integer(fixture,"dealNumber")||
                integer(snapshot,"profile")!=integer(fixture,"profileId")||integer(snapshot,"leader")!=integer(fixture,"firstHand")||
                integer(entry.data,"mode")!=integer(fixture,"trumpMode")||flag(entry.data,"withAuction")!=flag(fixture,"auctionMode")||
                cards.length!=fixture.getJSONArray("play").length())
            throw new JSONException("archived fixture disagrees with the historical record");
        for(int i=0;i<cards.length;i++)if(cards[i]!=integer(fixture.getJSONArray("play").getJSONObject(i),"card"))
            throw new JSONException("archived fixture disagrees with the historical play");
        return fixture;
    }

    private static int[] eventValues(JSONObject fixture,String field,String key,int limit) throws JSONException {
        JSONArray array=fixture.getJSONArray(field);
        if(array.length()>limit)throw new JSONException("too many " + field + " events");
        int[] out=new int[array.length()];
        for(int i=0;i<out.length;i++){
            JSONObject event=array.getJSONObject(i);
            out[i]=key.equals("whist")?(flag(event,key)?1:0):integer(event,key);
        }
        return out;
    }

    private static void validateStudy(JSONObject fixture,Replay replay) throws JSONException {
        JSONObject origin=fixture.getJSONObject("trainingSource");
        int viewer=integer(origin,"viewer");
        String id=origin.getString("studyId");
        TrainingAuction.Source originKind=TrainingAuction.Source.read(origin.getString("source"));
        boolean prior=flag(origin,"previouslyExposed");
        boolean hindsight=flag(origin,"hindsight");
        if(integer(origin,"version")!=1||viewer<0||viewer>2||!uuid(id)||
                prior!=(originKind!=TrainingAuction.Source.RANDOM)||prior&&!hindsight||hindsight!=flag(fixture,"usedReplay")||
                flag(fixture,"competitive")||!flag(fixture,"auctionMode")||integer(fixture,"raspasStreak")!=0||
                integer(fixture,"secondHand")!=(replay.first+1)%3||integer(fixture,"thirdHand")!=(replay.first+2)%3||
                !Arrays.equals(integers(fixture.getJSONArray("initialMountain"),3),new int[3]))
            throw new JSONException("invalid explicit auction provenance");
        if(!(origin.get("sourceId") instanceof String)||!(origin.get("title") instanceof String)||!(origin.get("note") instanceof String))
            throw new JSONException("invalid explicit auction source labels");
        int[] bids=eventValues(fixture,"auction","bid",60), defence=eventValues(fixture,"defence","whist",2);
        JSONArray bidding=fixture.getJSONArray("auction"), whisting=fixture.getJSONArray("defence");
        int actor=replay.first, passed=0;
        for(int i=0;i<bids.length;i++){
            if(passed==7||integer(bidding.getJSONObject(i),"seat")!=actor)
                throw new JSONException("invalid archived bidder");
            if(bids[i]<0)passed|=1<<actor;
            if(passed!=7)do{actor=(actor+1)%3;}while((passed&(1<<actor))!=0);
        }
        int whistMask=0;
        for(int i=0;i<defence.length;i++){
            int seat=(replay.declarer+1+i)%3;
            if(integer(whisting.getJSONObject(i),"seat")!=seat)throw new JSONException("invalid archived defender");
            whistMask|=defence[i]<<seat;
        }
        if(integer(fixture,"whistMask")!=whistMask)throw new JSONException("invalid archived whist participants");
        int[] tricks=integers(fixture.getJSONArray("tricks"),3);
        JSONObject expected=new JSONObject(validateExplicitAuction(replay.first,replay.declarer,replay.mode,replay.profile,
            integer(fixture,"level"),integer(fixture,"finalBid"),bids,defence,tricks,replay.unplayed));
        JSONObject actual=fixture.getJSONObject("settlement");
        for(String key:new String[]{"pool","mountain"})
            if(!Arrays.equals(integers(actual.getJSONArray(key),3),integers(expected.getJSONArray(key),3)))
                throw new JSONException("invalid archived settlement "+key);
        JSONArray transfers=actual.getJSONArray("whists"), priorTransfers=expected.getJSONArray("whists");
        if(transfers.length()!=3)throw new JSONException("invalid archived whist ledger");
        for(int i=0;i<3;i++)
            if(!Arrays.equals(integers(transfers.getJSONArray(i),3),integers(priorTransfers.getJSONArray(i),3)))
                throw new JSONException("invalid archived whist transfer");
    }

    private static boolean uuid(String value){
        try{return UUID.fromString(value).toString().equals(value);}
        catch(IllegalArgumentException invalid){return false;}
    }

    // Historical archives store a private snapshot. Project only the closed
    // result and permitted revealed distribution, never serialize that snapshot.
    static JSONObject portableFixture(Entry entry) throws JSONException {
        JSONObject stored = storedFixture(entry);
        if (stored != null) {
            Replay.fromShared(stored);
            return stored;
        }
        Replay replay = Replay.fromEntry(entry);
        if (replay == null) throw new JSONException("this deal was saved without disclosure");
        JSONObject snapshot = entry.data.getJSONObject("snapshot");
        boolean withAuction = flag(entry.data, "withAuction");
        JSONObject fixture = new JSONObject().put("schema", DealExport.SCHEMA)
                .put("sourceRevision", entry.data.optString("sourceRevision")).put("dealNumber", integer(snapshot, "number"))
                .put("profileId", replay.profile).put("contract", entry.contract).put("competitive", flag(entry.data, "competitiveOrigin"))
                .put("revealUnplayed", snapshot.optBoolean("revealUnplayed")).put("unplayed", replay.unplayed)
                .put("firstHand", replay.first).put("secondHand", (replay.first + 1) % 3).put("thirdHand", (replay.first + 2) % 3)
                .put("declarer", replay.declarer).put("trumpMode", replay.mode).put("level", integer(entry.data, "level"))
                .put("raspas", replay.mode == -1).put("auctionMode", withAuction)
                .put("originalHands", replay.distribution.getJSONArray("original")).put("playingHands", replay.distribution.getJSONArray("after"))
                .put("discard", replay.discard).put("talon", replay.distribution.getLong("talon")).put("talonOrder", new JSONArray(replay.talon))
                .put("raspasStreak", snapshot.getInt("streak")).put("initialMountain", snapshot.getJSONArray("initialMountain"))
                .put("openMisere", flag(snapshot, "open")).put("fullOpenTraining", flag(entry.data, "fullOpen"))
                .put("usedHint", flag(snapshot, "hint")).put("usedAuto", flag(snapshot, "autoUsed"))
                .put("tricks", replay.terminal.getJSONArray("tricks"));
        if (withAuction) fixture.put("opponentContractPolicy", TableActivity.snapshotPolicy(snapshot)
                ? "pickup-risk-first-v1" : "legacy-auction-floor-v1");
        JSONObject round = snapshot.getJSONArray("rounds").optJSONObject(integer(snapshot, "number") - 1);
        // Earlier training entries have no competitive settlement. Only copy
        // terminal public values from a competitive record, never its seed ID.
        if (round != null) fixture.put("settlement", round.getJSONObject("settlement"))
                .put("finalBid", round.optInt("bid", -1)).put("whistMask", round.optInt("whistMask"));
        JSONArray auction = new JSONArray(), defence = new JSONArray(), play = new JSONArray();
        int actor = replay.first, passed = 0;
        for (int bid : integers(snapshot.getJSONArray("auction"), 60)) {
            auction.put(new JSONObject().put("seat", actor).put("bid", bid));
            if (bid < 0) passed |= 1 << actor;
            if (passed != 7) do { actor = (actor + 1) % 3; } while ((passed & (1 << actor)) != 0);
        }
        int[] whists = integers(snapshot.getJSONArray("defence"), 2);
        for (int i = 0; i < whists.length; i++) defence.put(new JSONObject()
                .put("seat", (replay.declarer + 1 + i) % 3).put("whist", whists[i] == 1));
        JSONArray actors = replay.terminal.getJSONArray("actors");
        for (int i = 0; i < replay.recorded.length; i++) play.put(new JSONObject().put("card", replay.recorded[i])
                .put("seat", actors.getInt(i)).put("trick", i / 3 + 1).put("position", i % 3));
        return fixture.put("auction", auction).put("defence", defence).put("play", play)
                .put("recommendations", snapshot.optJSONArray("adviceLog"))
                .put("recommendationsTruncated", snapshot.optBoolean("adviceLogTruncated"));
    }

    private static native String validateExplicitAuction(int first,int declarer,int mode,int profile,int level,int finalBid,
        int[] bids,int[] defence,int[] tricks,boolean unplayed);

    private static native String replay(long[] hands, int[] talon, int leader, int declarer, int mode,
                                        int profile, long discard, int[] history, boolean advise);
}
