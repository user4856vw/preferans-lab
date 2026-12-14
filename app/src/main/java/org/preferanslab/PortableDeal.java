package org.preferanslab;

import android.util.JsonReader;
import android.util.JsonToken;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.StringReader;
import java.nio.ByteBuffer;
import java.nio.charset.CodingErrorAction;
import java.nio.charset.StandardCharsets;

/** File format for a permitted terminal deal and an optional open-card training line. */
final class PortableDeal {
    static final String SCHEMA = "preferans-lab.training.v1";
    static final String HINDSIGHT = "open-hindsight";
    static final int MAX_BYTES = 256 * 1024;
    private static final int MAX_DEPTH = 32;

    final JSONObject fixture;
    final String title;
    final int[] variation;

    private PortableDeal(JSONObject fixture, String title, int[] variation) throws JSONException {
        DealArchive.Replay replay = DealArchive.Replay.fromShared(fixture);
        if (title.trim().isEmpty() || title.length() > 80) throw new JSONException("invalid archive title");
        if (variation != null) replay.at(variation);
        this.fixture = fixture;
        this.title = title;
        this.variation = variation == null ? null : variation.clone();
    }

    static PortableDeal completed(JSONObject fixture) throws JSONException {
        return new PortableDeal(fixture, "Раздача " + DealArchive.integer(fixture, "dealNumber"), null);
    }

    static PortableDeal original(DealArchive.Entry entry) throws JSONException {
        return new PortableDeal(DealArchive.portableFixture(entry), entry.title, entry.variation);
    }

    static PortableDeal variation(DealArchive.Entry original, int[] path) throws JSONException {
        JSONObject fixture = DealArchive.portableFixture(original);
        String title = "Вариант · " + original.title;
        return new PortableDeal(fixture, title.substring(0, Math.min(title.length(), 80)), path);
    }

    byte[] encode() throws IOException, JSONException {
        JSONObject file = new JSONObject().put("schema", SCHEMA).put("title", title).put("deal", fixture);
        if (variation != null)
            file.put("training", new JSONObject().put("perspective", HINDSIGHT).put("moves", new JSONArray(variation)));
        byte[] bytes = file.toString().getBytes(StandardCharsets.UTF_8);
        if (bytes.length > MAX_BYTES) throw new IOException("portable file exceeds limit");
        return bytes;
    }

    static PortableDeal decode(byte[] bytes) throws IOException, JSONException {
        return decodeDocument(parseDocument(bytes));
    }

    static PortableDeal decodeDocument(JSONObject document) throws IOException, JSONException {
        try {
            String schema = document.optString("schema");
            if (DealExport.SCHEMA.equals(schema)) return completed(document);
            if (!SCHEMA.equals(schema)) throw new JSONException("unsupported portable format");
            JSONObject training = document.has("training") ? document.getJSONObject("training") : null;
            if (training != null && !HINDSIGHT.equals(training.optString("perspective")))
                throw new JSONException("a saved variation must be open hindsight");
            Object title = document.get("title");
            if (!(title instanceof String)) throw new JSONException("invalid portable title");
            return new PortableDeal(document.getJSONObject("deal"), (String) title,
                    training == null ? null : DealArchive.integers(training.getJSONArray("moves"), 30));
        } catch (NumberFormatException | ArithmeticException | IllegalStateException e) {
            throw new IOException("invalid portable file", e);
        }
    }

    static JSONObject parseDocument(byte[] bytes) throws IOException, JSONException {
        if (bytes.length > MAX_BYTES) throw new IOException("portable file exceeds limit");
        String content = StandardCharsets.UTF_8.newDecoder().onMalformedInput(CodingErrorAction.REPORT)
                .decode(ByteBuffer.wrap(bytes)).toString();
        try (JsonReader reader = new JsonReader(new StringReader(content))) {
            reader.setLenient(false);
            Object value = readValue(reader, 0);
            if (!(value instanceof JSONObject) || reader.peek() != JsonToken.END_DOCUMENT)
                throw new JSONException("portable file must contain one object");
            return (JSONObject) value;
        } catch (NumberFormatException | IllegalStateException e) {
            throw new IOException("invalid portable file", e);
        }
    }

    static byte[] read(InputStream input) throws IOException {
        if (input == null) throw new IOException("document unavailable");
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buffer = new byte[8192];
        int count;
        while ((count = input.read(buffer)) != -1) {
            if (out.size() + count > MAX_BYTES) throw new IOException("portable file exceeds limit");
            out.write(buffer, 0, count);
        }
        return out.toByteArray();
    }

    private static Object readValue(JsonReader reader, int depth) throws IOException, JSONException {
        if (depth > MAX_DEPTH) throw new JSONException("portable file nesting exceeds limit");
        switch (reader.peek()) {
            case BEGIN_OBJECT:
                reader.beginObject();
                JSONObject object = new JSONObject();
                while (reader.hasNext()) {
                    String key = reader.nextName();
                    if (object.has(key)) throw new JSONException("duplicate field in portable file");
                    object.put(key, readValue(reader, depth + 1));
                }
                reader.endObject();
                return object;
            case BEGIN_ARRAY:
                reader.beginArray();
                JSONArray array = new JSONArray();
                while (reader.hasNext()) array.put(readValue(reader, depth + 1));
                reader.endArray();
                return array;
            case STRING: return reader.nextString();
            case NUMBER:
                String number = reader.nextString();
                if (number.matches("-?[0-9]+")) return Long.valueOf(number);
                return Double.valueOf(number);
            case BOOLEAN: return reader.nextBoolean();
            case NULL: reader.nextNull(); return JSONObject.NULL;
            default: throw new JSONException("invalid JSON value");
        }
    }
}
