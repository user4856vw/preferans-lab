package org.preferanslab;

import org.json.*;
import java.util.Locale;
import java.util.function.IntFunction;
import java.util.function.BiFunction;

/** Format only a human-facing, position-bound native report. */
final class RaspasAdviceFormat {
    static String describe(JSONObject r,BiFunction<String,String,String> tr,IntFunction<String> card){
        String kind=r.optString("analysisKind","none");
        switch(kind){
            case "forced":return tr.apply("forced_move_note","По правилам это единственная допустимая карта. Выбора нет; расчёт не требуется.");
            case "heuristic":return tr.apply("raspas_heuristic","Эвристика распасов, не точный расчёт.");
            case "sampled_rollout":case "exhaustive_rollout":break;
            default:return tr.apply("analysis_unavailable","Нет подтверждённых данных анализа.");
        }
        int n=r.optInt("analysisCount",0);long support=r.optLong("analysisSupport",0);
        if(n<=0||support<n)return tr.apply("analysis_unavailable","Нет подтверждённых данных анализа.");
        boolean exact=kind.equals("exhaustive_rollout");
        if(exact!=(support==n))return tr.apply("analysis_unavailable","Нет подтверждённых данных анализа.");
        StringBuilder s=new StringBuilder();
        s.append(tr.apply("raspas_provenance_support","Допустимых раскладов")).append(": ").append(support).append('\n');
        s.append(exact?tr.apply("raspas_provenance_all","Перебраны все допустимые расклады"):tr.apply("raspas_provenance_sample","Случайная выборка с повторениями")).append(": ").append(n).append('\n');
        s.append(tr.apply("raspas_provenance_model","Равные веса раскладов; приближённая модель продолжения. Цель — минимум своих взяток, не итоговая пуля.")).append("\n\n");
        JSONArray a=r.optJSONArray("analysis");
        if(a!=null)for(int i=0;i<a.length();i++){
            JSONObject x=a.optJSONObject(i);if(x==null)continue;int c=x.optInt("card",-1);if(c<0||c>=32)continue;
            s.append(card.apply(c)).append(" · ").append(String.format(Locale.ROOT,"%.2f",x.optDouble("mean"))).append(' ').append(tr.apply("expected","вз."));
            JSONArray ms=x.optJSONArray("trickMarginals");JSONArray own=ms==null?null:ms.optJSONArray(0);
            if(own!=null){
                int lo=-1,hi=-1;for(int z=0;z<own.length();z++)if(own.optInt(z)>0){if(lo<0)lo=z;hi=z;}
                if(lo>=0)s.append(" · ").append(tr.apply("raspas_provenance_range","диапазон")).append(' ').append(lo).append("–").append(hi);
            }
            JSONArray ps=x.optJSONArray("pairedVsRecommended");JSONArray p=ps==null?null:ps.optJSONArray(0);
            if(p!=null&&c!=r.optInt("recommendation")){
                int less=0,more=0;for(int j=0;j<21;j++)if(j<10)less+=p.optInt(j);else if(j>10)more+=p.optInt(j);
                s.append("\n  ").append(tr.apply("raspas_provenance_paired","Меньше / столько же / больше взяток, чем при рекомендуемом ходе")).append(": ")
                  .append(String.format(Locale.ROOT,"%.0f / %.0f / %.0f %%",100.0*less/n,100.0*p.optInt(10)/n,100.0*more/n));
            }
            s.append('\n');
        }
        if(support==1)s.append('\n').append(tr.apply("raspas_provenance_one","Расклад единственный; дальнейшая игра всё равно зависит от решений игроков."));
        else if(!exact)s.append('\n').append(tr.apply("raspas_provenance_sample_range","Диапазон и доли относятся только к вычисленной выборке."));
        return s.toString();
    }
}
