package org.preferanslab;

import org.json.JSONException;
import org.json.JSONObject;

/** Compatibility across builds of the same experiment engine, independent of the Git revision label. */
final class ExperimentEngineIdentity {
    private static final String SCHEMA = "org.preferanslab.experiment-engine/1";
    private final String sources, runtime;

    ExperimentEngineIdentity(String sources, String runtime) {
        this.sources = sources;
        this.runtime = runtime;
    }

    static ExperimentEngineIdentity current() {
        String abi = System.getProperty("os.arch", "");
        return new ExperimentEngineIdentity(BuildConfig.EXPERIMENT_ENGINE_SOURCES,
                abi.isEmpty() ? "" : BuildConfig.EXPERIMENT_ENGINE_PLATFORM + "/" + abi);
    }

    boolean identified() {
        return sources.matches("[0-9a-f]{64}") && runtime.matches("[A-Za-z0-9./+_-]{3,160}");
    }

    JSONObject document() throws JSONException {
        return new JSONObject().put("schema", SCHEMA).put("sourcesSha256", sources)
            .put("runtime", runtime).put("generator", "indexed-deal@1")
            .put("evaluationStream", AutomaticExperiment.STREAM).put("sampler", PairedExperiment.UNIFORM)
            .put("policies", PairedExperiment.VOTE + "," + PairedExperiment.MEAN)
            .put("observation", AutomaticExperiment.MODEL).put("replay", "post-discard-trick-utility@1");
    }

    boolean matches(JSONObject archive) throws JSONException {
        if (!identified() || archive == null) return false;
        JSONObject current = document();
        if (archive.length() != current.length()) return false;
        java.util.Iterator<String> keys = current.keys();
        while (keys.hasNext()) {
            String key = keys.next();
            if (!current.getString(key).equals(archive.opt(key))) return false;
        }
        return true;
    }
}
