package org.preferanslab;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.nio.charset.StandardCharsets;

/** UTF-8 projections of verified research records. The journals remain the authority. */
final class ExperimentReports {
    static final String AUTOMATIC = "org.preferanslab.automatic-report/1";
    static final String ATTEMPT = "org.preferanslab.automatic-attempt-report/1";
    static final String CATALOGUE = "org.preferanslab.automatic-catalogue/1";
    static final String PAIRED_CSV = "org.preferanslab.paired-summary-csv/1";
    static final String MEASUREMENT_SCOPE = "completed decisions in archived outcomes";
    private ExperimentReports() {}

    static byte[] utf8(String value) {return value.getBytes(StandardCharsets.UTF_8);}

    // Unquoted empty fields denote null; quoted empty strings preserve a measured empty value.
    static void csvRow(StringBuilder out,Object... fields) {
        for(int i=0;i<fields.length;i++) {
            if(i>0)out.append(',');
            Object value=fields[i];
            if(value==null||value==JSONObject.NULL)continue;
            String text=value.toString();
            if(text.isEmpty()||text.indexOf(',')>=0||text.indexOf('"')>=0||text.indexOf('\r')>=0||text.indexOf('\n')>=0)
                out.append('"').append(text.replace("\"","\"\"")).append('"');
            else out.append(text);
        }
        out.append('\n');
    }

    static String pairedCsv(JSONObject report) {
        JSONObject c=report.optJSONObject("config"),s=report.optJSONObject("summary");
        StringBuilder out=new StringBuilder("state,reference,candidate,opponents,sampling,seed,trump,misere,cards,budget,completed,failed,censored,wins,ties,losses,different_lines,mean_signed_delta,cluster_se,normal_95_low,normal_95_high,elapsed_ms,cpu_ms,requested,started,not_started,interval_method,interval_95_low,interval_95_high,deal_protocol,analysis_root,schema,run_id,source_revision,evaluated_worlds,strategic_decisions,forced_decisions,message\n");
        csvRow(out,report.opt("state"),c.opt("a"),c.opt("b"),c.opt("opponents"),c.opt("sampling"),c.opt("seed"),
            c.opt("trump"),c.opt("misere"),c.opt("cards"),c.opt("budget"),s.opt("completed"),report.opt("failed"),
            report.opt("censored"),s.opt("wins"),s.opt("ties"),s.opt("losses"),s.opt("differentLines"),s.opt("meanSignedDelta"),
            s.opt("clusterSE"),s.opt("normal95Low"),s.opt("normal95High"),report.opt("elapsedMs"),report.opt("cpuMs"),c.opt("deals"),
            report.opt("started"),report.opt("notStarted"),s.opt("intervalMethod"),s.opt("interval95Low"),s.opt("interval95High"),
            c.opt("dealProtocol"),c.opt("analysisRoot"),PAIRED_CSV,report.opt("id"),report.opt("sourceRevision"),
            s.opt("evaluatedWorlds"),s.opt("strategicDecisions"),s.opt("forcedDecisions"),report.opt("message"));
        return out.toString();
    }

    static JSONObject automatic(AutomaticExperimentArchive.Run run) throws JSONException {
        AutomaticExperimentArchive.Progress p=run.progress;
        return new JSONObject().put("schema",AUTOMATIC).put("identity",run.identity).put("runDigest",run.digest)
                .put("progress",p.document(run)).put("requested",run.config.count)
                .put("censored",p.started-p.next).put("notStarted",run.config.count-p.started)
                .put("engineCompatible",run.compatible).put("measurementScope",MEASUREMENT_SCOPE);
    }

    static String automaticCsv(JSONObject report) throws JSONException {
        JSONObject id=report.getJSONObject("identity"),c=id.getJSONObject("config"),p=report.getJSONObject("progress");
        StringBuilder out=new StringBuilder("schema,run_id,run_digest,source_revision,policy,sampling,cards,trump,misere,deal_seed,analysis_seed,configured_budget,requested,started,completed,failed,censored,not_started,attempts,evaluated_worlds,elapsed_ms,cpu_ms,lost_reservation_ms,state\n");
        csvRow(out,AUTOMATIC,id.get("id"),report.get("runDigest"),id.get("sourceRevision"),c.get("policy"),c.get("sampling"),
                c.get("cards"),c.get("trump"),c.get("misere"),c.get("dealSeed"),c.get("analysisSeed"),c.get("budget"),
                report.get("requested"),p.get("started"),p.get("complete"),p.get("failed"),report.get("censored"),
                report.get("notStarted"),p.get("attempts"),p.get("evaluated"),p.get("elapsedMs"),p.get("cpuMs"),
                p.get("lostBudgetMs"),p.get("state"));
        return out.toString();
    }

    static JSONObject attempt(AutomaticExperimentArchive.Run run,JSONObject record,Object evaluated) throws JSONException {
        JSONObject outcome=record.optJSONObject("outcome");
        JSONObject report=new JSONObject().put("schema",ATTEMPT).put("runId",run.id).put("runDigest",run.digest)
            .put("dealIndex",record.get("index")).put("attempt",record.get("attempt"))
            .put("state",outcome==null?record.get("status"):outcome.get("status"))
            .put("evaluatedWorlds",evaluated);
        // Allowlist resource values only. Partial traces may contain real hands, seeds and private decisions.
        for(String key:new String[]{"wallMs","cpuMs","elapsedMs","runCpuMs","budgetReservationMs","recoveredMs"})
            report.put(key,record.has(key)?record.get(key):JSONObject.NULL);
        return report;
    }

    static JSONObject catalogue(AutomaticExperimentArchive.Run run,DealTriage.Settings settings,
                                DealTriage.Category category,DealTriage.Catalogue catalogue,int offset,int page)
            throws JSONException {
        java.util.List<DealTriage.Finding> all=catalogue.rows.get(category);
        JSONArray rows=new JSONArray();
        for(int i=offset;i<Math.min(all.size(),offset+page);i++)rows.put(all.get(i).document());
        return new JSONObject().put("schema",CATALOGUE).put("runId",run.id).put("runDigest",run.digest)
            .put("settings",settings.document()).put("category",category.name()).put("scanned",catalogue.scanned)
            .put("matching",catalogue.count(category)).put("selected",all.size()).put("offset",offset).put("findings",rows);
    }

    static String catalogueCsv(JSONObject report) throws JSONException {
        StringBuilder out=new StringBuilder("schema,run_id,category,scanned,matching,selected,deal_number,decision_number,actor_seat,subject_seat,evaluated_worlds,feasible_support,quantity,reason\n");
        JSONArray rows=report.getJSONArray("findings");
        for(int i=0;i<rows.length();i++) {
            JSONObject row=rows.getJSONObject(i);
            csvRow(out,CATALOGUE,report.get("runId"),report.get("category"),report.get("scanned"),report.get("matching"),
                    report.get("selected"),row.getInt("deal")+1,oneBased(row,"step"),oneBased(row,"actor"),
                    oneBased(row,"subjectSeat"),row.get("worlds"),row.get("support"),row.get("quantity"),row.get("reason"));
        }
        return out.toString();
    }

    private static Object oneBased(JSONObject row,String key) throws JSONException {
        return row.isNull(key)?JSONObject.NULL:row.getInt(key)+1;
    }
}
