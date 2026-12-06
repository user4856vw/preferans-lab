package org.preferanslab;

import android.os.Handler;
import android.os.Looper;
import android.os.Build;
import android.view.View;
import android.widget.Button;
import org.json.*;
import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * Independent lifecycle of post-pickup advisory work. No mutation of a bid,
 * confirmed discard, path or ledger. Cancellation between native DD cells;
 * in-place orientation change does not call cancel or submit.
 */
final class PickupAdvisor {
    static final int INITIAL_WORLDS=8; // B4 provisional checkpoint
    private static final long DEBOUNCE_MS=120; // UI coalescing, not solver tuning
    private final TableActivity table;
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final ExecutorService worker=Executors.newSingleThreadExecutor();
    private Request pending,shown;
    private AtomicBoolean cancellation;
    private Future<?> future;
    private Runnable queued;
    private JSONObject result;
    private String failure;
    private boolean destroyed;
    long recommended,highlight,submissions,accepted;
    int recommendedBid=-1;
    Button panelApply,dialogApply;

    PickupAdvisor(TableActivity table){this.table=table;}
    static final class Request {
        final long twelve,required,allowed,analysis;
        final int leader;
        Request(long t,long r,long a,int l,long s){twelve=t;required=r;allowed=a;leader=l;analysis=s;}
        @Override public boolean equals(Object obj){
            if(!(obj instanceof Request))return false;
            Request x=(Request)obj;
            return twelve==x.twelve&&required==x.required&&allowed==x.allowed&&leader==x.leader&&analysis==x.analysis;
        }
        @Override public int hashCode(){return Objects.hash(twelve,required,allowed,leader,analysis);}
    }
    boolean applicable(){
        return table.model!=null&&(table.selecting()||
            table.auctionMode()&&table.phase()==3&&table.next()==0&&table.declarer()==0);
    }
    Request request(){
        if(!applicable())return null;
        long own=table.model.optLong("own");
        long required=table.selecting()?table.selected:table.discard;
        long twelve=table.selecting()?own:own|table.discard;
        long allowed=0;
        if(table.auctionMode()){
            int floor=table.model.optInt("bid",-1);
            if(floor<0||floor>25)throw new IllegalStateException("Missing auction floor");
            for(int bid=floor;bid<=25;bid++)if((bid==15)==(floor==15))allowed|=1L<<bid;
            if(table.phase()==3){
                long actual=0;
                for(int bid=0;bid<=25;bid++)if(table.allowed(bid))actual|=1L<<bid;
                if(actual!=allowed)throw new IllegalStateException("Declaration menu/solver legality mismatch");
            }
        }else allowed=1L<<table.bidRank(table.level,table.mode);
        if(Long.bitCount(twelve)!=12||(required&~twelve)!=0||Long.bitCount(required)>2||allowed==0)
            throw new IllegalStateException("Invalid pickup view");
        return new Request(twelve,required,allowed,table.leader,table.analysis);
    }

    private void stopWork(){
        if(queued!=null){ui.removeCallbacks(queued);queued=null;}
        if(cancellation!=null)cancellation.set(true);
        if(future!=null){future.cancel(false);future=null;}
        pending=null;cancellation=null;
    }
    void invalidate(){
        stopWork();shown=null;result=null;failure=null;recommended=0;recommendedBid=-1;
        mark(0);buttons();
    }
    void destroy(){destroyed=true;invalidate();worker.shutdownNow();}
    boolean ready(){return result!=null&&shown!=null&&shown.equals(request());}
    private void mark(long mask){
        if(highlight==mask)return;
        highlight=mask;
        if(table.hand!=null)for(int i=0;i<table.hand.getChildCount();i++){
            View v=table.hand.getChildAt(i);
            if(!(v instanceof TableActivity.CardButton))continue;
            int card=((TableActivity.CardButton)v).card;
            if(Build.VERSION.SDK_INT>=30)v.setStateDescription((highlight&(1L<<card))!=0?"Рекомендуется в снос":null);
            v.invalidate();
        }
    }
    private void buttons(){
        boolean visible=table.selecting()&&recommended!=0&&result!=null&&shown!=null&&
            shown.equals(request())&&Long.bitCount(table.selected)<2;
        for(Button b:new Button[]{panelApply,dialogApply})if(b!=null){
            b.setVisibility(visible?View.VISIBLE:View.GONE);b.setEnabled(visible);
        }
    }
    Button applyButton(){
        Button b=table.button("Выбрать рекомендованный снос",this::apply);
        b.setMinHeight(table.dp(44));b.setMinimumHeight(table.dp(44));
        b.setSingleLine(false);b.setMaxLines(Integer.MAX_VALUE);b.setEllipsize(null);
        b.setVisibility(View.GONE);
        return b;
    }
    void apply(){
        if(!table.selecting()||table.busy||!ready()||Long.bitCount(recommended)!=2||
            (recommended&~table.model.optLong("own"))!=0)return;
        table.selected=recommended;
        // User explicitly chose the pair; no confirm/contract ordering here.
        table.render();table.saveSession();
    }
    void refresh(){
        if(destroyed||!table.foreground||!table.sessionReady||!table.adviceWanted()||!applicable()){
            if(pending!=null||shown!=null||highlight!=0)invalidate();
            return;
        }
        final Request r;
        try{r=request();}
        catch(RuntimeException e){invalidate();table.detail.setText("Ошибка подсказки: "+e.getMessage());return;}
        if(r.equals(shown)){
            if(result!=null)present();
            else if(failure!=null)table.detail.setText("Ошибка расчёта сноса: "+failure);
            return;
        }
        if(r.equals(pending)){
            table.detail.setText("Расчёт сноса и контракта…");return;
        }
        invalidate();
        pending=r;AtomicBoolean cancel=new AtomicBoolean();cancellation=cancel;
        table.detail.setText("Расчёт сноса и контракта…");
        queued=()->{
            queued=null;
            if(cancel.get()||!r.equals(pending))return;
            submissions++;
            future=worker.submit(()->{
                JSONObject data=null;String error=null;
                try{
                    String raw=TableActivity.pickupAdvice(r.twelve,r.required,r.allowed,r.leader,r.analysis,INITIAL_WORLDS,cancel);
                    if(!cancel.get())data=new JSONObject(raw);
                }catch(Exception e){if(!cancel.get())error=e.toString();}
                final JSONObject answer=data;final String err=error;
                ui.post(()->{
                    if(cancel.get()||destroyed||table.isDestroyed()||!table.foreground||!table.adviceWanted()||
                        cancellation!=cancel||!r.equals(pending))return;
                    final Request current;
                    try{current=request();}catch(RuntimeException invalid){invalidate();table.detail.setText("Ошибка подсказки: "+invalid.getMessage());return;}
                    if(!r.equals(current))return;
                    pending=null;cancellation=null;future=null;shown=r;
                    if(err!=null||answer==null){failure=err==null?"Пустой результат":err;table.detail.setText("Ошибка расчёта сноса: "+failure);return;}
                    try{
                        validate(r,answer);result=answer;accepted++;
                        table.usedHint=true;table.saveSession();
                        LabStats.increment(table,"training/pickup/analyses");
                        present();
                    }catch(Exception e){result=null;recommended=0;recommendedBid=-1;mark(0);failure=e.toString();buttons();table.detail.setText("Ошибка расчёта сноса: "+failure);}
                });
            });
        };
        ui.postDelayed(queued,DEBOUNCE_MS);
    }
    static int mode(int bid){if(bid==15)return 5;return new int[]{0,3,2,1,4}[(bid-(bid>15?1:0))%5];}
    static int level(int bid){return bid==15?0:6+(bid-(bid>15?1:0))/5;}
    static int sumTricks(JSONArray h){int sum=0;for(int k=0;k<=10;k++)sum+=k*h.optInt(k);return sum;}
    static int successes(JSONArray h,int bid){
        if(bid==15)return h.optInt(0);
        int n=0;for(int k=level(bid);k<=10;k++)n+=h.optInt(k);return n;
    }
    private static void validate(Request r,JSONObject x)throws JSONException{
        int n=x.getInt("worlds");JSONArray rows=x.getJSONArray("rows");
        int pairs=Long.bitCount(r.required)==0?66:Long.bitCount(r.required)==1?11:1;
        if(n!=INITIAL_WORLDS||x.getInt("legalDiscards")!=pairs||rows.length()==0||
            rows.length()!=x.getInt("candidateKeys")||rows.length()>30||
            x.getInt("ddRequests")<0||x.getInt("ddRequests")>n*rows.length())throw new JSONException("Invalid candidate census");
        Set<String> keys=new HashSet<>();Set<Integer> covered=new HashSet<>(),legal=new HashSet<>();
        for(int b=0;b<=25;b++)if((r.allowed&(1L<<b))!=0)legal.add(mode(b));
        for(int i=0;i<rows.length();i++){
            JSONObject row=rows.getJSONObject(i);
            long d=row.getLong("discard");int m=row.getInt("mode");
            if(Long.bitCount(d)!=2||(d&~r.twelve)!=0||(d&r.required)!=r.required||
                !legal.contains(m)||!keys.add(m+":"+d))throw new JSONException("Illegal candidate");
            covered.add(m);
            JSONArray h=row.getJSONArray("histogram");int mass=0;
            if(h.length()!=11)throw new JSONException("Histogram size");
            for(int k=0;k<=10;k++){int count=h.getInt(k);if(count<0||count>n)throw new JSONException("Histogram count");mass+=count;}
            if(mass!=n)throw new JSONException("Histogram mass");
        }
        if(!covered.equals(legal))throw new JSONException("Missing legal denomination");
    }
    private static final class Choice{
        final JSONObject row;final int bid,success,total;final long discard;
        Choice(JSONObject row,int bid){
            this.row=row;this.bid=bid;JSONArray h=row.optJSONArray("histogram");
            success=successes(h,bid);total=sumTricks(h);discard=row.optLong("discard");
        }
    }
    private static boolean prefer(Choice a,Choice b){
        if(b==null)return true;
        if(a.success!=b.success)return a.success>b.success;
        if(level(a.bid)!=level(b.bid))return level(a.bid)<level(b.bid);
        if(a.total!=b.total)return a.bid==15?a.total<b.total:a.total>b.total;
        if(a.bid!=b.bid)return a.bid<b.bid;
        return a.discard<b.discard;
    }
    private void present(){
        if(!ready())return;
        JSONArray rows=result.optJSONArray("rows");int n=result.optInt("worlds");
        Map<Integer,JSONObject> byMode=new TreeMap<>();
        Choice best=null;
        // B4 mean-ranked discard in each ordinary denomination. The
        // separately labeled risk-oriented recommendation is based on
        // observed fulfilments, not a financial or calibrated probability.
        for(int i=0;i<rows.length();i++){
            JSONObject row=rows.optJSONObject(i);int m=row.optInt("mode");
            JSONObject old=byMode.get(m);
            int total=sumTricks(row.optJSONArray("histogram"));
            if(old==null||(m==5?total<sumTricks(old.optJSONArray("histogram")):total>sumTricks(old.optJSONArray("histogram"))))
                byMode.put(m,row);
            for(int b=0;b<=25;b++)if((shown.allowed&(1L<<b))!=0&&mode(b)==m){
                Choice candidate=new Choice(row,b);if(prefer(candidate,best))best=candidate;
            }
        }
        if(best==null)throw new IllegalStateException("No legal evaluated choice");
        recommended=best.discard;recommendedBid=best.bid;
        mark(table.selecting()?recommended:0);buttons();
        StringBuilder text=new StringBuilder("Предварительный вариант · по доле выполнений\n");
        text.append(table.selecting()?"Рекомендуемый снос: ":"Подтверждённый снос: ").append(table.names(best.discard)).append('\n');
        text.append("Контракт: ").append(table.bidName(best.bid)).append(" · ").append(best.success).append('/').append(n).append(" раскладов\n");
        text.append(String.format(Locale.ROOT,"Среднее: %.2f вз.\n",best.total/(double)n));
        text.append("Распределение взяток: ");
        JSONArray hist=best.row.optJSONArray("histogram");
        for(int k=0;k<=10;k++)if(hist.optInt(k)>0)text.append(k).append(':').append(hist.optInt(k)).append(' ');
        text.append("\n\nВарианты по мастям (снос по среднему числу взяток):\n");
        for(Map.Entry<Integer,JSONObject> entry:byMode.entrySet()){
            int m=entry.getKey();JSONObject row=entry.getValue();JSONArray h=row.optJSONArray("histogram");
            text.append(table.names(row.optLong("discard"))).append(" · ").append(String.format(Locale.ROOT,"%.2f вз.\n",sumTricks(h)/(double)n));
            for(int b=0;b<=25;b++)if((shown.allowed&(1L<<b))!=0&&mode(b)==m)
                text.append(table.bidName(b)).append(": ").append(successes(h,b)).append('/').append(n).append("  ");
            text.append('\n');
        }
        text.append("\nПроверено пар снос/масть: ").append(rows.length()).append("; допустимых сносов: ").append(result.optInt("legalDiscards")).append(".\n");
        text.append("Начальная выборка ").append(n).append(" равновероятных распределений неизвестных карт. Двойной открытый расчёт в каждом распределении; торговля не учтена в весах. ");
        text.append("Доли в выборке — не откалиброванные вероятности и не гарантия результата. Выбор по доле выполнений, при равенстве — меньший уровень; не денежная оптимизация. ");
        text.append("Для другого сноса выберите карты сами. Подтверждение и заказ остаются за вами.");
        table.detail.setText(SuitGlyph.text(text.toString()));
        try{
            table.logAdvice(table.selecting()?"pickup":"declaration",new JSONObject().put("recommendedDiscard",recommended)
                .put("recommendedBid",recommendedBid).put("required",shown.required).put("allowedBidMask",shown.allowed)
                .put("twelve",shown.twelve).put("result",result));
            table.saveSession();
        }catch(JSONException e){android.util.Log.e("PreferansLab","Pickup audit record failed",e);}
    }
}
