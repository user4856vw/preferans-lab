package org.preferanslab;

import android.os.SystemClock;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.IOException;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.EnumMap;
import java.util.EnumSet;
import java.util.HashSet;
import java.util.List;
import java.util.Locale;
import java.util.PriorityQueue;
import java.util.Set;

import static org.preferanslab.AutomaticExperimentArchive.require;

/** Category-specific, exploratory review of immutable research deals. */
final class DealTriage {
    static final int DEEP_TOTAL_BUDGET=4096, DEEP_MAX_POSITIONS=16;
    static final long DEEP_MS=60_000L;

    enum Category {
        SURPRISE("Неожиданный исход"),
        REGRET("Упущенная возможность"),
        MISERE("Проигранный мизер"),
        BIDDING("Расхождение с торговлей"),
        DISAGREEMENT("Расхождение политик"),
        UNSTABLE("Неустойчивый выбор"),
        CLOSE("Близкий выбор"),
        DISTRIBUTION("Необычный расклад"),
        ERROR("Нарушение или ошибка расчёта"),
        EXEMPLARY("Показательная раздача");

        final String label;
        Category(String label) { this.label=label; }
    }

    static final class Settings {
        final EnumSet<Category> categories;
        final int limit,deep,suitLength;
        final double surprise,regret,close;

        Settings(Set<Category> categories,int limit,int deep,double surprise,double regret,double close,int suitLength) {
            if (!(limit==10||limit==30||limit==50||limit==100||limit==10000) ||
                    !(deep==128||deep==512||deep==1024) ||
                    !(surprise>0&&surprise<=0.5&&regret>=0&&regret<=10&&close>=0&&close<=10) ||
                    suitLength<3||suitLength>8) throw new IllegalArgumentException("Недопустимые пороги или лимиты отбора");
            this.categories=EnumSet.noneOf(Category.class);
            this.categories.addAll(categories);
            this.categories.add(Category.ERROR);
            this.limit=limit;
            this.deep=deep;
            this.surprise=surprise;
            this.regret=regret;
            this.close=close;
            this.suitLength=suitLength;
        }

        static Settings defaults() {
            return new Settings(EnumSet.allOf(Category.class),30,128,0.10,0.25,0.05,6);
        }

        static Settings read(JSONObject data) throws JSONException {
            EnumSet<Category> selected=EnumSet.noneOf(Category.class);
            JSONArray tags=data.getJSONArray("categories");
            for(int i=0;i<tags.length();i++)selected.add(Category.valueOf(tags.getString(i)));
            return new Settings(selected,DealArchive.integer(data,"limit"),DealArchive.integer(data,"depth"),
                    data.getDouble("tail"),data.getDouble("regretTricks"),data.getDouble("closeTricks"),
                    DealArchive.integer(data,"suitLength"));
        }

        JSONObject document() throws JSONException {
            JSONArray tags=new JSONArray();
            for(Category category:categories)tags.put(category.name());
            return new JSONObject().put("categories",tags).put("limit",limit).put("depth",deep)
                    .put("tail",surprise).put("regretTricks",regret).put("closeTricks",close).put("suitLength",suitLength);
        }
    }

    static final class Finding {
        final Category category;
        final int deal,step,actor,subjectSeat,worlds;
        final long support;
        final double priority,quantity;
        final String reason;
        Finding(Category category,int deal,int step,int actor,int subjectSeat,int worlds,long support,double priority,double quantity,String reason) {
            this.category=category;
            this.deal=deal;
            this.step=step;
            this.actor=actor;
            this.subjectSeat=subjectSeat;
            this.worlds=worlds;
            this.support=support;
            this.priority=priority;
            this.quantity=quantity;
            this.reason=reason;
        }
        JSONObject document() throws JSONException {
            return new JSONObject().put("category",category.name()).put("deal",deal)
                    .put("step",step>=0?step:JSONObject.NULL).put("actor",actor>=0?actor:JSONObject.NULL)
                    .put("subjectSeat",subjectSeat>=0?subjectSeat:JSONObject.NULL).put("worlds",worlds).put("support",support).put("quantity",quantity).put("reason",reason);
        }
    }

    private static final Comparator<Finding> BEST=Comparator.comparingDouble((Finding f)->f.priority).reversed()
            .thenComparingInt(f->f.deal).thenComparingInt(f->f.step).thenComparingInt(f->f.actor);

    static final class Catalogue {
        final EnumMap<Category,List<Finding>> rows=new EnumMap<>(Category.class);
        final EnumMap<Category,Integer> counts=new EnumMap<>(Category.class);
        final int scanned;
        Catalogue(EnumMap<Category,PriorityQueue<Finding>> queue,EnumMap<Category,Integer> counts,int scanned) {
            this.scanned=scanned;
            this.counts.putAll(counts);
            for(Category category:Category.values()) {
                List<Finding> sorted=new ArrayList<>(queue.get(category));
                sorted.sort(BEST);
                rows.put(category,Collections.unmodifiableList(sorted));
            }
        }
        int count(Category category) {return counts.getOrDefault(category,0);}
    }

    static Catalogue scan(AutomaticExperimentArchive archive,AutomaticExperimentArchive.Run run,Settings settings,
                          AutomaticExperiment.Control control) throws IOException,JSONException {
        EnumMap<Category,PriorityQueue<Finding>> queues=new EnumMap<>(Category.class);
        EnumMap<Category,Integer> counts=new EnumMap<>(Category.class);
        for(Category category:Category.values()) queues.put(category,new PriorityQueue<>(BEST.reversed()));
        int index=0;
        for(;index<run.progress.next;index++) {
            if(control!=null && control.poll()!=0) break;
            for(Finding finding:classify(archive.deal(run,index),settings)) {
                Category category=finding.category;
                counts.merge(category,1,Integer::sum);
                if(!settings.categories.contains(category)) continue;
                PriorityQueue<Finding> queue=queues.get(category);
                queue.add(finding);
                if(category!=Category.ERROR&&queue.size()>settings.limit)queue.remove();
            }
        }
        return new Catalogue(queues,counts,index);
    }

    static List<Finding> classify(AutomaticExperimentArchive.Deal deal,Settings settings) throws JSONException {
        if(!deal.complete) return Collections.singletonList(new Finding(Category.ERROR,deal.index,-1,-1,-1,0,0,
                0,0,deal.status+" · "+AutomaticExperimentArchive.string(deal.outcome,"diagnostic")));
        EnumMap<Category,Finding> hits=new EnumMap<>(Category.class);
        boolean misere=deal.run.config.misere;
        int cards=deal.run.config.cards;
        if(misere&&deal.taken>0) keep(hits,observed(Category.MISERE,deal,deal.declarer,deal.taken,
                "Наблюдение · разыгрывающий взял "+deal.taken+" взяток"));
        int longest=0, seat=0;
        for(int p=0;p<3;p++) for(int suit=0;suit<4;suit++) {
            int length=Long.bitCount(deal.hands[p]&(255L<<(8*suit)));
            if(length>longest) {longest=length;seat=p;}
        }
        if(longest>=settings.suitLength) keep(hits,observed(Category.DISTRIBUTION,deal,seat,longest,
                "Полный расклад после игры · "+longest+" карт одной масти у игрока "+(seat+1)));
        boolean[] observedFirst=new boolean[3];
        for(int i=0;i<deal.path.length;i++) {
            AutomaticExperimentArchive.Observation step=deal.observation(i);
            if(step.denominator==0)continue;
            int sign=(step.actor==deal.declarer)!=misere?1:-1;
            AutomaticExperimentArchive.Move played=step.move(step.selected);
            AutomaticExperimentArchive.Move best=step.move(step.expected);
            double regret=signedMeanGap(step,step.selected,sign);
            if(regret>=settings.regret && regret>0)
                keep(hits,estimated(Category.REGRET,deal,i,step,regret,regret,
                        "Средняя подписанная оценка · лучший минус сыгранный, "+decimal(regret)+" взятки"));
            Finding disagreement=disagreement(deal.index,i,step,sign);
            if(disagreement!=null) keep(hits,disagreement);
            int second=Integer.MIN_VALUE;
            for(AutomaticExperimentArchive.Move move:step.moves)if(move.card!=best.card)second=Math.max(second,sign*move.sum);
            double gap=(sign*best.sum-second)/(double)step.denominator;
            if(gap<=settings.close) keep(hits,estimated(Category.CLOSE,deal,i,step,-gap,gap,
                    "Разность двух лучших подписанных средних · "+decimal(gap)+" взятки"));
            if(observedFirst[step.actor])continue;
            observedFirst[step.actor]=true;
            int low=0,high=0;
            for(int t=0;t<played.histogram.length;t++) {
                if(t<=deal.taken)low+=played.histogram[t];
                if(t>=deal.taken)high+=played.histogram[t];
            }
            // Inclusive, add-one smoothed two-tail score. An exploratory flag, not a p-value.
            double tail=smoothedTail(low,high,step.denominator);
            if(step.denominator>=16 && tail<=settings.surprise)
                keep(hits,estimated(Category.SURPRISE,deal,i,step,-tail,tail,
                        "Наблюдение · "+deal.taken+" взяток; два хвоста модели · "+decimal(tail)
                        +" (min "+Math.min(low,high)+"/"+step.denominator+", сглаживание +1)"));
            if(deal.taken==(sign==1?cards:0) && regret<=settings.close)
                keep(hits,estimated(Category.EXEMPLARY,deal,i,step,-regret,regret,
                        "Крайний благоприятный исход · "+deal.taken+" взяток; модельное сожаление "+decimal(regret)
                        +" взятки. Причинный вывод недоступен."));
        }
        return new ArrayList<>(hits.values());
    }

    static double signedMeanGap(AutomaticExperimentArchive.Observation view,int card,int sign) {
        return sign*(view.move(view.expected).sum-view.move(card).sum)/(double)view.denominator;
    }

    static Finding disagreement(int deal,int step,AutomaticExperimentArchive.Observation view,int sign) {
        if(view.voting==view.expected)return null;
        double gap=signedMeanGap(view,view.voting,sign);
        String reason="Голосование · "+CardOrder.label(view.voting)+" / Ожидаемые взятки · "+CardOrder.label(view.expected)+
                "\nРазность подписанных средних (ожидание − голосование) · "+decimal(gap)+" взятки · n="+view.denominator;
        return new Finding(Category.DISAGREEMENT,deal,step,view.actor,-1,view.denominator,view.support,gap,gap,reason);
    }

    static double smoothedTail(int low,int high,int denominator) {
        return Math.min(1,2.0*(Math.min(low,high)+1)/(denominator+1));
    }

    private static Finding estimated(Category c,AutomaticExperimentArchive.Deal deal,int step,
                                     AutomaticExperimentArchive.Observation observation,double rank,double value,String reason) {
        return new Finding(c,deal.index,step,observation.actor,-1,observation.denominator,observation.support,rank,value,reason);
    }

    private static Finding observed(Category c,AutomaticExperimentArchive.Deal deal,int seat,double value,String reason) {
        return new Finding(c,deal.index,-1,-1,seat,0,0,value,value,reason);
    }

    private static void keep(EnumMap<Category,Finding> hits,Finding candidate) {
        Finding previous=hits.get(candidate.category);
        if(previous==null || BEST.compare(candidate,previous)<0)hits.put(candidate.category,candidate);
    }

    private static String decimal(double number) { return String.format(Locale.ROOT,"%.3f",number); }

    static String pattern(AutomaticExperimentArchive.Deal deal,AutomaticExperimentArchive.Observation view) {
        int[] suits=new int[4];
        for(int suit=0;suit<4;suit++)suits[suit]=Long.bitCount(view.legal&(255L<<(8*suit)));
        return deal.run.config.trump+"/"+deal.run.config.misere+"/"+(view.actor==deal.declarer)+"/"+view.policy+
                "/"+view.table.length+"/"+view.remaining[view.actor]+"/"+java.util.Arrays.toString(suits);
    }

    static JSONObject deepen(AutomaticExperimentArchive archive,AutomaticExperimentArchive.Run run,Settings settings,
                             Catalogue catalogue,AutomaticExperiment.Control control) throws IOException,JSONException {
        archive.qualifyComparison(run);
        JSONArray results=new JSONArray();
        Set<String> patterns=new HashSet<>(), decisions=new HashSet<>();
        int requested=0,evaluated=0,duplicates=0,attempted=0;
        String status="complete";
        long start=SystemClock.elapsedRealtime();
        outer: for(Category category:Category.values()) {
            for(Finding finding:catalogue.rows.get(category)) {
                if(finding.worlds==0 || finding.step<0)continue;
                if(control.poll()!=0) {status=control.status();break outer;}
                long left=DEEP_MS-(SystemClock.elapsedRealtime()-start);
                if(left<=0 || requested+settings.deep>DEEP_TOTAL_BUDGET || attempted>=DEEP_MAX_POSITIONS) {
                    status="budget-exhausted";
                    break outer;
                }
                AutomaticExperimentArchive.Deal deal=archive.deal(run,finding.deal);
                AutomaticExperimentArchive.Observation view=deal.observation(finding.step);
                if(view.support<=view.denominator || settings.deep<=view.denominator) continue;
                if(!decisions.add(finding.deal+"/"+finding.step)) continue;
                if(!patterns.add(pattern(deal,view))) {duplicates++;continue;}
                requested+=settings.deep;
                attempted++;
                JSONObject row=new JSONObject().put("deal",deal.index).put("step",finding.step).put("actor",view.actor)
                        .put("pattern",pattern(deal,view)).put("originalCard",view.selected).put("originalWorlds",view.denominator)
                        .put("configuredWorlds",settings.deep).put("support",view.support);
                try {
                    String raw=AutomaticExperiment.evaluateObservation(view.actor,view.leader,deal.declarer,run.config.trump,
                            run.config.misere,view.own,view.unseen,view.remaining,view.excluded,view.table,view.taken,
                            settings.deep,view.seed,view.policy,control,Math.min(left,AutomaticExperiment.DEAL_MS));
                    if(raw==null) {
                        status=control.poll()!=0?control.status():"deadline";
                        results.put(row.put("status",status).put("actualWorlds",JSONObject.NULL));
                        break outer;
                    }
                    AutomaticExperimentArchive.Observation deep=new AutomaticExperimentArchive.Observation(
                            new JSONObject(raw),run.config,settings.deep,deal.declarer);
                    require(deep.actor==view.actor&&deep.legal==view.legal&&deep.support==view.support&&deep.seed==view.seed,
                            "Изменилась исходная модель анализа");
                    evaluated+=deep.denominator;
                    results.put(row.put("status","evaluated").put("actualWorlds",deep.denominator).put("selected",deep.selected)
                            .put("unstable",view.selected!=deep.selected).put("evaluation",deep.raw));
                } catch(JSONException|IllegalArgumentException|ArithmeticException failure) {
                    results.put(row.put("status","error").put("diagnostic",String.valueOf(failure.getMessage()))
                            .put("actualWorlds",JSONObject.NULL));
                }
            }
        }
        JSONObject report=new JSONObject().put("schema",AutomaticExperimentArchive.TRIAGE_SCHEMA).put("identity",run.digest)
                .put("sourceNext",run.progress.next).put("settings",settings.document()).put("status",status)
                .put("attempted",attempted).put("allocationsReserved",requested).put("completedAllocations",evaluated)
                .put("duplicatePatterns",duplicates).put("elapsedMs",SystemClock.elapsedRealtime()-start).put("rows",results);
        archive.saveComparison(run,report);
        return report;
    }
}
