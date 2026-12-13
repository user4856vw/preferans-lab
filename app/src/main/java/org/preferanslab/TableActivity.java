package org.preferanslab;

import android.app.*;
import android.content.*;
import android.content.res.ColorStateList;
import android.graphics.*;
import android.graphics.drawable.GradientDrawable;
import android.os.*;
import android.view.*;
import android.widget.*;
import org.json.*;
import java.util.*;
import java.security.SecureRandom;
import java.util.concurrent.*;
import java.util.concurrent.atomic.AtomicBoolean;

public final class TableActivity extends Activity {
    static {System.loadLibrary("preferans_jni");}
    static native String trainingReview(long seed,int leader,int mode,long discarded,int[] path);
    static native String profileReview(long seed,long analysis,int leader,int[] auction,long discarded,int declared,int[] defence,int[] path,int profile,int streak,int[] mountain,boolean allowUnplayed);
    static native String profileReviewVersioned(long seed,long analysis,int leader,int[] auction,long discarded,int declared,int[] defence,int[] path,int profile,int streak,int[] mountain,boolean allowUnplayed,boolean modernPolicy);
    boolean modernBotPolicy=true;
    DealReview review;
    boolean revealUnplayed=false;
    String reviewKey="";
    void updateReview(){
        if(!done()||(competitive&&model.optBoolean("unplayed")&&!revealUnplayed)){
            review.clear();reviewKey="";board.setVisibility(View.VISIBLE);hand.setVisibility(View.VISIBLE);return;
        }
        String key=decisionKey()+":"+competitive+":"+revealUnplayed+":"+model.optBoolean("unplayed");
        try{
            if(!key.equals(reviewKey)||review.distribution==null){
                review.clear();String raw=auctionMode()?profileReviewVersioned(seed,analysis,leader,ints(auction),discard,declared,ints(defence),moves(),profile,streak,initialMountain,!competitive||revealUnplayed,modernBotPolicy):
                    trainingReview(seed,leader,mode,discard,moves());
                review.bind(new JSONObject(raw));reviewKey=key;
            }else review.build();
            board.setVisibility(View.GONE);hand.setVisibility(View.GONE);
        }catch(Exception e){
            review.clear();reviewKey="";board.setVisibility(View.VISIBLE);hand.setVisibility(View.VISIBLE);
            android.util.Log.e("PreferansLab","Completed deal review failed",e);
            status.setText(tr("error","Ошибка")+": "+e.getMessage());
        }
    }
    static native String state(long seed,long analysis,int leader,int mode,long discarded,int[] path,int samples,boolean open,int action);
    // Deliberately separate JNI entry point, never dispatched from competitive play.
    static native String openTrainingState(long seed,long analysis,int leader,int mode,long discarded,int[] path,int samples,int action);
    static native String pickupAdvice(long twelve,long required,long allowed,int leader,long analysis,int samples,java.util.concurrent.atomic.AtomicBoolean cancellation);
    final PickupAdvisor pickup=new PickupAdvisor(this);
    static native String profileState(long seed,long analysis,int leader,int[] auction,long discarded,int declared,int[] defence,int[] path,int samples,boolean open,int action,int profile,int streak,int[] mountain);
    static native String profileStateVersioned(long seed,long analysis,int leader,int[] auction,long discarded,int declared,int[] defence,int[] path,int samples,boolean open,int action,int profile,int streak,int[] mountain,boolean modernPolicy);
    static native String openTrainingAuctionState(long seed,long analysis,int leader,int[] auction,long discarded,int declared,int[] defence,int[] path,int samples,int action,int profile,int streak,int[] mountain);
    static String competitiveState(long seed,long analysis,int leader,int[] auction,long discarded,int declared,int[] defence,int[] path,int samples,boolean open,int action){
        return profileState(seed,analysis,leader,auction,discarded,declared,defence,path,samples,open,action,0,0,new int[3]);
    }
    int profile=0,streak=0,trickDelay=850,autoSpeed=1,customAutoDelay=0;
    static final int MIN_AUTO_DELAY=500, MAX_AUTO_DELAY=10000;
    static final int[] AUTO_STEP_MS={500,550,600},AUTO_TRICK_MS={500,850,1200};
    int autoStepDelay(){return customAutoDelay==0?AUTO_STEP_MS[autoSpeed]:customAutoDelay;}
    int autoTrickDelay(){return customAutoDelay==0?AUTO_TRICK_MS[autoSpeed]:customAutoDelay;}
    void readAutoTiming(SharedPreferences prefs){
        autoSpeed=Math.max(0,Math.min(AUTO_STEP_MS.length-1,prefs.getInt("auto_speed",1)));
        int delay=prefs.getInt("auto_delay_ms",0);
        customAutoDelay=delay>=MIN_AUTO_DELAY&&delay<=MAX_AUTO_DELAY?delay:0;
    }
    int[] initialMountain=new int[3];
    String profileName(){return new String[]{tr("sochi","Сочи"),tr("rostov","Ростов"),tr("leningrad","Ленинград")}[profile];}
    String sessionName(){return profile==0?SESSION:SESSION+"_"+profile;}
    static final String OPEN_TRAINING="full_open_training";
    boolean competitive=true,practiceAuction=false,fullOpenTraining=false,practiceRaspasStart=false;
    boolean openTraining(){return !competitive&&fullOpenTraining;}
    boolean auctionMode(){return competitive||practiceAuction;}
    int declared=-1,dealNumber=0,sideWidth=208;
    final ArrayList<Integer> auction=new ArrayList<>(),defence=new ArrayList<>();
    final int[] pool=new int[3],mountain=new int[3];
    final int[][] whists=new int[3][3];
    JSONArray rounds=new JSONArray();
    boolean sessionReady=false,foreground=false,awaitingResume=false;
    private boolean singleAutoStep;
    private Runnable trickPause;
    private AlertDialog autoWarning;
    TextView scorePreview;
    static final int[] BID_SUITS={0,3,2,1,4};
    static final int NAVY=0xff111e30,PANEL=0xff1d2c40,GOLD=0xffd9b477,IVORY=0xfffaf4e5,MUTED=0xffaebccc;
    final SecureRandom rng=new SecureRandom();final ExecutorService worker=Executors.newSingleThreadExecutor();
    final Handler handler=new Handler(Looper.getMainLooper());
    // Bounded per-Activity decision diagnostics. No cards, seeds, or hidden
    // allocations are logged. Worker publishes only its native-call interval;
    // submission, delivery and configuration counters belong to the UI thread.
    static final class DecisionTrace {
        final long number;
        final int action;
        volatile long nativeStartedNanos,nativeFinishedNanos;
        int callbacks,accepted,recommendation=-1;
        DecisionTrace(long number,int action){this.number=number;this.action=action;}
    }
    long decisionNumber,lastOrientationChangeNanos;
    DecisionTrace lastDecision;

    long seed,analysis,discard=0,selected=0;int mode=-1,level=6,leader=0,samples=32,epoch=0,autoCount=0;
    boolean open=true,busy=false,auto=false,grouped=true,four=true,paused=false,hold=false,finishedRecorded=false,usedAuto=false,usedHint=false,usedReplay=false;
    int rankMode=0;int felt=0xff164936;int[] order={0,1,2,3};
    final ArrayList<Integer> path=new ArrayList<>();
    final Map<String,LinkedHashSet<Integer>> branches=new HashMap<>();
    AlertDialog contractDialog,hintDialog;
    TextView hintDetail; boolean pinAnalysis;
    String adviceKey=""; int adviceCard=-1; String adviceText="";
    // Cache belongs to an exact public decision position, not merely a trick number.
    String decisionKey(){return seed+":"+analysis+":"+leader+":"+mode+":"+level+":"+profile+":"+streak+":"+open+":"+samples+":"+discard+":"+selected+":"+declared+":"+auction+":"+defence+":"+Arrays.toString(initialMountain)+":"+auctionMode()+":"+modernBotPolicy+":"+openTraining()+":"+path;}
    boolean humanDecision(){return model!=null&&playing()&&!done()&&!hold&&next()==0;}
    boolean currentAdvice(){return humanDecision()&&adviceKey.equals(decisionKey())&&adviceCard>=0&&(model.optLong("legal")&(1L<<adviceCard))!=0;}
    void presentAdvice(){
        detail.setText(SuitGlyph.text(adviceText+(paused&&usedReplay?"\n\n"+tr("hindsight","Повтор хода: ранее увиденные карты уже известны игроку."):"")));
    }
    void rememberAdvice(int card,String message){
        if(!humanDecision()||card<0||card>=32||(model.optLong("legal")&(1L<<card))==0)throw new IllegalStateException("illegal or stale recommendation");
        adviceKey=decisionKey();adviceCard=card;adviceText=message;
        if(!auto)presentAdvice();
        logSimpleAdvice("card",card,message);
    }
    boolean autoForced=true, autoEquivalent=false;
    int equivalentManualCard(){return equivalentManualCard(-1);}
    int equivalentManualCard(int tapped){
        if(auto||!autoEquivalent||!humanDecision())return -1;
        long completed=0,current=0;int boundary=path.size()/3*3;
        for(int i=0;i<path.size();i++){if(i<boundary)completed|=1L<<path.get(i);else current|=1L<<path.get(i);}
        // The declarer knows their discard. Only the exposed talon cards
        // are known out of play in raspas.
        if(declarer()==0)completed|=discard;
        if(raspas())completed|=model.optLong("talon");
        long own=model.optLong("own");
        return tapped<0 ? EquivalentCards.choose(model.optLong("legal"),own,completed,current,analysis)
            : EquivalentCards.chooseSelected(tapped,model.optLong("legal"),own,completed,current,analysis);
    }
    boolean forcedHumanMove(){
        return humanDecision()&&Long.bitCount(model.optLong("legal"))==1;
    }
    void executeForcedHumanMove(){
        if(!forcedHumanMove()||busy||paused||!foreground||!sessionReady)return;
        int card=Long.numberOfTrailingZeros(model.optLong("legal"));
        logSimpleAdvice("automatic-forced",card,"Exactly one legal card; no strategic choice or solver call.");
        append(card);
    }
    String forcedMessage(int card){
        return tr("forced_move","Обязательный ход")+": "+cardName(card);
    }
    String forcedExplanation(){
        return tr("forced_move_note","По правилам это единственная допустимая карта. Выбора нет; расчёт не требуется.");
    }
    boolean forcedAdvice(){
        long legal=model.optLong("legal");
        if(!humanDecision()||Long.bitCount(legal)!=1)return false;
        int card=Long.numberOfTrailingZeros(legal);
        rememberAdvice(card,forcedMessage(card)+"\n"+forcedExplanation());
        return true;
    }
    static final int ADVICE_OFF=0,ADVICE_ACTION=1,ADVICE_FULL=2;
    static final String AUTO_ADVICE_MODE="auto_advice_mode";
    int autoAdviceMode=ADVICE_FULL;
    void readAutoAdvicePreference(SharedPreferences prefs){
        autoAdviceMode=Math.max(ADVICE_OFF,Math.min(ADVICE_FULL,prefs.getInt(AUTO_ADVICE_MODE,ADVICE_FULL)));
    }
    boolean adviceWanted(){return auto?autoAdviceMode!=ADVICE_OFF:(pinAnalysis||hintDialog!=null&&hintDialog.isShowing());}
    void refreshAdvice(){
        if(awaitingResume)return;
        pickup.refresh();
        if(!foreground||!sessionReady||model==null||auto||!adviceWanted()||pickup.applicable())return;
        if(!humanDecision()){
            if(playing()&&!done())detail.setText(hold?tr("hold","Взятка завершена"):tr("hint_wait_turn","Ожидаем вашего хода. Подсказка обновится автоматически."));
            if(!busy&&!done()&&auctionMode()&&(phase()==0||phase()==4)&&next()==0)showAuctionAdvice();
            return;
        }
        if(currentAdvice()){presentAdvice();return;}
        if(forcedAdvice()){saveSession();return;}
        detail.setText(tr("thinking","Расчёт хода…"));
        if(!busy)compute(1);
    }
    JSONObject model;LinearLayout hand,actions,info,side;TextView status,heading,detail,trainingHelp,hintTrainingHelp;Board board;Button unpinAnalysis,backButton,nextButton;
    String[] suits={"♠","♥","♦","♣"};String[] ranks={"Т","К","Д","В","10","9","8","7"};
    String tr(String key,String fallback){return getSharedPreferences("words",0).getString(key,fallback);}
    int dp(float v){return Math.round(v*getResources().getDisplayMetrics().density);}
    GradientDrawable bg(int color,int border,float radius){GradientDrawable d=new GradientDrawable();d.setColor(color);d.setCornerRadius(dp(radius));if(border!=0)d.setStroke(dp(1),border);return d;}
    TextView label(String t,int size,int color){TextView v=new TextView(this);v.setText(t);v.setTextSize(size);v.setTextColor(color);return v;}
    Button button(String t,Runnable r){Button b=new Button(this);b.setText(t);b.setAllCaps(false);b.setTextColor(IVORY);b.setTextSize(13);b.setMinHeight(0);b.setMinimumHeight(0);b.setMinWidth(0);b.setMinimumWidth(0);b.setPadding(dp(8),dp(4),dp(8),dp(4));b.setBackground(bg(PANEL,0xff52647a,7));b.setOnClickListener(v->r.run());return b;}
    // Table controls are keyed by semantic action, not translated text or
    // render epoch. Keep the same accessibility node while an action exists.
    final Map<String,Button> actionCache=new HashMap<>();
    final ArrayList<View> desiredActions=new ArrayList<>();
    LinearLayout replayActions;
    Button actionButton(String key,String text,Runnable run){
        Button b=actionCache.get(key);
        if(b==null){
            b=button(text,run);b.setTag("action-"+key);b.setMaxLines(2);
            b.setPadding(dp(3),0,dp(3),0);
            b.setAutoSizeTextTypeUniformWithConfiguration(10,13,1,android.util.TypedValue.COMPLEX_UNIT_SP);
            actionCache.put(key,b);
        }else{
            if(!text.contentEquals(b.getText()))b.setText(text);
            b.setOnClickListener(v->run.run());
        }
        // Callers explicitly set enabled state for conditional actions.
        return b;
    }
    void addButton(String key,String text,Runnable run){
        Button b=actionButton(key,text,run);b.setEnabled(true);addAction(b);
    }
    void addAction(View b){desiredActions.add(b);}
    void finishActions(){
        // Remove obsolete children before inserting new ones. Existing
        // controls that merely shift index are never detached.
        for(int i=actions.getChildCount()-1;i>=0;i--)
            if(!desiredActions.contains(actions.getChildAt(i)))actions.removeViewAt(i);
        for(int i=0;i<desiredActions.size();i++){
            View v=desiredActions.get(i);
            if(actions.indexOfChild(v)==i)continue;
            if(v.getParent()==actions)actions.removeView(v);
            LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(0,-1,v==replayActions?1.4f:1f);
            if(v!=replayActions)lp.setMargins(dp(2),0,dp(2),0);
            actions.addView(v,i,lp);
        }
        actions.setVisibility(desiredActions.isEmpty()?View.GONE:View.VISIBLE);
    }
    void renderReplayActions(){
        backButton=actionButton("back","◀",this::rewind);
        backButton.setContentDescription(tr("step_back","Назад"));
        backButton.setEnabled(!competitive&&!path.isEmpty());
        nextButton=actionButton("forward","▶",this::forward);
        nextButton.setContentDescription(tr("step_forward","Вперёд"));
        nextButton.setEnabled(!competitive&&!busy&&!auto&&branches.containsKey(path.toString()));
        Button resume=actionButton("resume","▷",this::resumePlay);
        resume.setContentDescription(tr("resume","Продолжить"));
        resume.setEnabled(!busy&&!auto&&(paused||awaitingResume)&&!done());
        if(replayActions==null){
            replayActions=new LinearLayout(this);
            if(!competitive){
                replayActions.addView(backButton,new LinearLayout.LayoutParams(0,-1,1));
                replayActions.addView(nextButton,new LinearLayout.LayoutParams(0,-1,1));
            }
            replayActions.addView(resume,new LinearLayout.LayoutParams(0,-1,1));
        }
        if(!competitive||paused||awaitingResume)addAction(replayActions);
    }
    void switchMode(boolean targetCompetitive){
        if(targetCompetitive==competitive)return;
        // A mode change is a navigation operation, not a rule mutation.
        // Leave the previous activity alive, preserving its deal and variations.
        if(getIntent().getBooleanExtra("return_to_other_mode",false)){finish();return;}
        if(targetCompetitive){
            new AlertDialog.Builder(this).setTitle(tr("choose_profile","Конвенция")).setItems(new String[]{tr("sochi","Сочи"),tr("rostov","Ростов"),tr("leningrad","Ленинград")},(d,i)->openOtherMode(true,i)).show();
        }else openOtherMode(false,profile);
    }
    void openOtherMode(boolean play,int convention){
        saveSession();startActivity(new Intent(this,TableActivity.class).putExtra("competitive",play).putExtra("profile",convention).putExtra("return_to_other_mode",true));
    }
    void showStats(){
        new AlertDialog.Builder(this).setTitle(tr("stats","Статистика")).setMessage(LabStats.competitiveReport(this)+"\n\n"+LabStats.report(this)).setPositiveButton(tr("close","Закрыть"),null).show();
    }
    JSONArray adviceLog=new JSONArray();
    boolean adviceLogTruncated=false;
    void logAdvice(String kind,JSONObject payload){
        if(model==null||done())return;
        try{
            JSONObject row=new JSONObject().put("kind",kind).put("phase",phase())
                .put("seat",0).put("auctionPrefix",new JSONArray(auction)).put("defencePrefix",new JSONArray(defence))
                .put("playPrefix",new JSONArray(path)).put("selected",selected).put("confirmedDiscard",discard)
                .put("declared",declared).put("samples",samples).put("openMisere",open)
                .put("payload",payload);
            // Re-rendering a pinned panel is not another distinct observation.
            String value=row.toString();
            for(int i=adviceLog.length()-1;i>=0;i--)if(value.equals(adviceLog.optJSONObject(i).toString()))return;
            if(adviceLog.length()>=256){adviceLogTruncated=true;return;}
            adviceLog.put(row);
        }catch(JSONException e){android.util.Log.e("PreferansLab","Advice audit record failed",e);}
    }
    void logSimpleAdvice(String kind,int recommendation,String explanation){
        try{logAdvice(kind,new JSONObject().put("recommendation",recommendation).put("explanation",explanation));}
        catch(JSONException e){android.util.Log.e("PreferansLab","Advice audit record failed",e);}
    }
    boolean completeShareAllowed(){
        return model!=null&&done()&&review.distribution!=null&&
            !(competitive&&model.optBoolean("unplayed")&&!revealUnplayed);
    }
    String shareText(){return shareText(false);}
    String shareText(boolean diagnostic){
        if(model==null)return "";
        if(completeShareAllowed()){
            try{return DealExport.text(this,diagnostic);}
            catch(JSONException e){android.util.Log.e("PreferansLab","Complete export failed",e);return "Ошибка полного экспорта: "+e.getMessage();}
        }
        // Live or concealed terminal export: only public player-view information, never RNG seeds,
        // unrevealed cards, private session JSON or hidden deal state.
        StringBuilder text=new StringBuilder("Preferans Lab · "+(competitive?profileName():tr("practice_mode","Тренировка"))+"\n"+contract()+" · "+tr("deal","Раздача")+" "+dealNumber+"\n");
        for(int p=0;p<3;p++)text.append(player(p)).append(" · ").append(handPositionLabel(p)).append('\n');
        text.append(tr("you","Вы")).append(": ").append(names(model.optLong("own"))).append('\n');
        long publicTalon=model.optLong("talon");if(publicTalon!=0&&phase()!=0)text.append(tr("talon","Прикуп")).append(": ").append(names(publicTalon)).append('\n');
        if(done())text.append("Неполный экспорт: расклад не раскрыт.\n");
        if(!auction.isEmpty()){text.append(tr("auction","Торговля")).append(": ");for(int bid:auction)text.append(bidName(bid)).append(" · ");text.append('\n');}
        for(int i=0;i<path.size();i++){if(i%3==0)text.append(i/3+1).append(". ");text.append(cardName(path.get(i))).append(' ');if(i%3==2)text.append('\n');}
        return text.toString();
    }
    static final int SHARE_NORMAL=0,SHARE_DIAGNOSTIC=1,SHARE_JSON=2;
    Intent shareIntent(int kind)throws Exception{
        if(kind<SHARE_NORMAL||kind>SHARE_JSON)throw new IllegalArgumentException("share kind");
        // Even a direct call cannot bypass the terminal disclosure gate.
        if(kind==SHARE_JSON){
            if(!completeShareAllowed())throw new IllegalStateException("complete export not permitted");
            byte[] data=DealExport.fixture(this).toString().getBytes(java.nio.charset.StandardCharsets.UTF_8);
            java.io.File dir=new java.io.File(getCacheDir(),"deal-exports");
            if(!dir.isDirectory()&&!dir.mkdirs())throw new java.io.IOException("export directory");
            java.io.File[] previous=dir.listFiles();
            if(previous!=null)for(java.io.File old:previous)
                if(old.isFile()&&old.getName().endsWith(".json")&&System.currentTimeMillis()-old.lastModified()>86400000L)old.delete();
            java.io.File file=java.io.File.createTempFile("preferans-deal-"+dealNumber+"-", ".json",dir);
            try(java.io.FileOutputStream out=new java.io.FileOutputStream(file)){out.write(data);}
            android.net.Uri uri=androidx.core.content.FileProvider.getUriForFile(this,getPackageName()+".dealexports",file);
            Intent result=new Intent(Intent.ACTION_SEND).setType("application/json")
                .putExtra(Intent.EXTRA_STREAM,uri);
            result.setClipData(ClipData.newRawUri("Preferans Lab JSON",uri));
            return result.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        }
        return new Intent(Intent.ACTION_SEND).setType("text/plain")
            .putExtra(Intent.EXTRA_TEXT,shareText(kind==SHARE_DIAGNOSTIC));
    }
    void sendShare(int kind){
        try{startActivity(Intent.createChooser(shareIntent(kind),tr("share","Поделиться")));}
        catch(Exception ex){android.util.Log.e("PreferansLab","Share failed",ex);Toast.makeText(this,tr("share_failed","Не удалось подготовить запись раздачи"),Toast.LENGTH_LONG).show();}
    }
    void sharePosition(){
        if(model==null)return;
        if(!completeShareAllowed()){sendShare(SHARE_NORMAL);return;}
        new AlertDialog.Builder(this).setTitle(tr("share_deal","Поделиться раздачей"))
            .setItems(new String[]{tr("share_normal","Запись раздачи"),tr("share_diagnostic","Диагностический отчёт")},(d,which)->{
                if(which==0)sendShare(SHARE_NORMAL);
                else new AlertDialog.Builder(this).setTitle(tr("share_diagnostic","Диагностический отчёт"))
                    .setItems(new String[]{tr("share_diagnostic_text","Текст с диагностикой"),tr("share_json","JSON-файл")},(x,format)->sendShare(format==0?SHARE_DIAGNOSTIC:SHARE_JSON))
                    .setNegativeButton(tr("cancel","Отмена"),null).show();
            }).setNegativeButton(tr("cancel","Отмена"),null).show();
    }
    void applyPanelPreference(boolean value){
        pinAnalysis=value;updateAnalysisPanel();
        getSharedPreferences("table",0).edit().putBoolean("pin_analysis",value).apply();
        if(value)schedule();else pickup.refresh();
    }
    void updateAnalysisPanel(){
        boolean showAuto=auto&&autoAdviceMode!=ADVICE_OFF;
        // Keep the stop control reachable while the recommendation is visible.
        side.setVisibility(pinAnalysis||showAuto?View.VISIBLE:View.GONE);
        unpinAnalysis.setVisibility(showAuto?View.INVISIBLE:View.VISIBLE);
        tableHeader.hint.setEnabled(!auto);
    }
    void showHint(){
        if(auto||hintDialog!=null&&hintDialog.isShowing())return;
        LinearLayout l=vertical();l.setBackgroundColor(NAVY);l.setPadding(dp(16),dp(10),dp(16),dp(12));
        hintDetail=label("",15,IVORY);hintDetail.setText(SuitGlyph.text(detail.getText().toString()));l.addView(hintDetail);
        if(!competitive){
            hintTrainingHelp=label(trainingInstructions(),13,MUTED);
            l.addView(hintTrainingHelp);
        }else if(turn()!=null&&!playing()&&next()!=0){
            l.addView(label(tr("hint_play_only","Расчёт подсказки доступен при розыгрыше или вашем слове в торговле."),13,MUTED));
        }
        pickup.dialogApply=pickup.applyButton();l.addView(pickup.dialogApply,0);
        CheckBox pin=new CheckBox(this);pin.setText(tr("pin_analysis","Закрепить панель анализа"));pin.setTextColor(IVORY);pin.setChecked(pinAnalysis);
        pin.setOnCheckedChangeListener((v,checked)->applyPanelPreference(checked));l.addView(pin);
        ScrollView scroll=new ScrollView(this);scroll.addView(l);
        AlertDialog d=new AlertDialog.Builder(this).setTitle(tr("hint_title","Подсказка")).setView(scroll).setPositiveButton(tr("close","Закрыть"),null).create();
        hintDialog=d;d.setOnDismissListener(x->{if(hintDialog==d){hintDialog=null;hintDetail=null;hintTrainingHelp=null;pickup.dialogApply=null;pickup.refresh();}});
        d.show();schedule();
    }
    void showAuctionAdvice(){
        try{
            int advice=read(1).optInt("recommendation",-2);
            if(!allowed(advice))throw new IllegalStateException("illegal bidding advice");
            String choice=phase()==4?(advice==1?tr("whist","Вист"):tr("pass","Пас")):bidName(advice);
            detail.setText(tr("bid_recommended","Рекомендуемая заявка")+": "+choice+"\n\n"+bidExplanation());
            logSimpleAdvice(phase()==4?"whist":"auction",advice,detail.getText().toString());
            usedHint=true;saveSession();
        }catch(Exception e){detail.setText(tr("error","Ошибка")+": "+e.getMessage());}
    }
    void startPracticeAuction(boolean allPass){
        if(competitive||practiceAuction||mode>=0||busy||auto)return;
        practiceAuction=true;practiceRaspasStart=allPass;auction.clear();defence.clear();declared=-1;selected=discard=0;
        if(allPass){auction.add(-1);auction.add(-1);auction.add(-1);}
        load();
    }
    String trainingInstructions(){
        String cards=openTraining()
            ?tr("training_open_help","Открытые карты. Видны руки всех игроков.")
            :tr("training_closed_help","Закрытые карты. Чужие карты открываются по правилам контракта.");
        String route=practiceRaspasStart?tr("training_route_raspas","Начало: распасовка."):auctionMode()?tr("training_route_auction","Начало: с торговлей."):mode>=0?tr("training_route_direct","Начало: заданный контракт."):tr("training_route_setup","Начало: выберите режим.");
        String action;
        if(done())action=tr("training_review_help","Посмотрите итог и расклад. Для новой тренировки начните следующую раздачу.");
        else if(selecting())action=next()==0?tr("training_discard_help","Возьмите прикуп, выберите две карты и подтвердите снос. Подсказка учитывает выбранные карты."):tr("training_wait_discard_help","Дождитесь сноса разыгрывающего.");
        else if(auctionMode()&&phase()==0)action=next()==0
            ?tr("training_bid_help","Сделайте допустимую заявку или скажите «Пас». Если все пасуют, начнётся распасовка.")
            :tr("training_wait_bid_help","Дождитесь своего слова. В торговле можно сделать заявку или сказать «Пас».");
        else if(auctionMode()&&phase()==3)action=next()==0?tr("training_declare_help","Закажите контракт не ниже выигранной заявки. Подтверждённый снос уже учтён."):tr("training_wait_declare_help","Дождитесь заказа контракта разыгрывающим.");
        else if(auctionMode()&&phase()==4)action=next()==0
            ?tr("training_whist_help","Выберите «Вист» или «Пас на висте».")
            :tr("training_wait_whist_help","Дождитесь решения вистующих.");
        else if(raspas())action=tr("training_raspas_help","Распасовка. Старайтесь брать меньше взяток. Если прикуп задаёт масть, ходите в неё при наличии. Подсказка использует эвристику распасовки, а не точное решение открытого расклада.");
        else if(playing())action=(mode==5?tr("training_misere_help","На мизере разыгрывающий старается не брать взяток."):
            tr("training_play_help","Разыгрывающий старается выполнить контракт, защита — помешать."))+" "+
            (openTraining()?tr("training_exact_help","Подсказка хода использует открытый расклад."):tr("training_sampled_help","Подсказка хода учитывает доступные игроку карты и историю."));
        else action=tr("training_setup_help","Выберите, как начать эту учебную раздачу.");
        return route+"\n"+cards+"\n"+action;
    }
    // Measure against the actual parent allocation, including insets and
    // pinned analysis. Never force a minimum width that overflows the hand.
    // Reflow the existing table in place. Configuration changes must not
    // invoke load(), fresh(), saveSession(), schedule() or alter the epoch.
    LinearLayout tableRoot,tableBar,toolRow,tableContent,tableLeft,tableControls;
    TableHeader tableHeader;
    boolean portraitLayout;
    void applyResponsiveLayout(){
        if(tableRoot==null||side==null)return;
        android.content.res.Configuration cfg=getResources().getConfiguration();
        boolean portrait=cfg.orientation==android.content.res.Configuration.ORIENTATION_PORTRAIT;
        portraitLayout=portrait;
        sideWidth=Math.max(164,Math.min(236,cfg.screenWidthDp/3));
        tableHeader.configure(TableHeader.stackedFor(cfg));
        tableContent.setOrientation(portrait?LinearLayout.VERTICAL:LinearLayout.HORIZONTAL);
        tableLeft.setLayoutParams(new LinearLayout.LayoutParams(portrait?-1:0,portrait?0:-1,1));
        side.setLayoutParams(new LinearLayout.LayoutParams(portrait?-1:dp(sideWidth),portrait?dp(152):-1));
        tableControls.setOrientation(portrait?LinearLayout.VERTICAL:LinearLayout.HORIZONTAL);
        tableControls.setLayoutParams(new LinearLayout.LayoutParams(-1,portrait?-2:dp(44)));
        status.setLayoutParams(new LinearLayout.LayoutParams(portrait?-1:0,portrait?dp(36):-1,portrait?0f:1f));
        actions.setLayoutParams(new LinearLayout.LayoutParams(portrait?-1:0,portrait?dp(48):-1,portrait?0f:1.5f));
        hand.setLayoutParams(new LinearLayout.LayoutParams(-1,portrait?-2:dp(88)));
        tableRoot.requestLayout();
        board.invalidate();
    }
    @Override public void onConfigurationChanged(android.content.res.Configuration config){
        boolean wasPortrait=portraitLayout;
        long changedAt=SystemClock.elapsedRealtimeNanos();
        super.onConfigurationChanged(config);
        applyResponsiveLayout();
        if(wasPortrait!=portraitLayout)lastOrientationChangeNanos=changedAt;
        tableRoot.requestApplyInsets();
        // Contract dialog geometry is presentation only. Reopen with the
        // new width; no bid or contract is committed by dismissal.
        if(contractDialog!=null&&contractDialog.isShowing()){
            final String key=decisionKey();
            contractDialog.dismiss();
            tableRoot.post(()->{if(!isDestroyed()&&key.equals(decisionKey()))chooseContract();});
        }
    }
    final class HandStrip extends LinearLayout {
        HandStrip(){super(TableActivity.this);setGravity(Gravity.CENTER);}
        int columns=1,cardWidth,cardHeight,gap;
        @Override protected void onMeasure(int ws,int hs){
            int count=getChildCount();
            int available=Math.max(0,MeasureSpec.getSize(ws)-getPaddingLeft()-getPaddingRight());
            // Only tall layout wraps; preserve the verified landscape strip.
            columns=Math.max(1,count);
            if(portraitLayout&&count>1&&available/count<dp(42))
                columns=(count+1)/2;
            gap=Math.min(dp(1),available/(4*columns));
            cardWidth=Math.min(dp(58),Math.max(0,available/columns-2*gap));
            cardHeight=dp(portraitLayout&&columns<count?72:80);
            int rows=count==0?1:(count+columns-1)/columns;
            int desiredHeight=rows*(cardHeight+dp(4))+dp(4);
            for(int i=0;i<count;i++)getChildAt(i).measure(
                MeasureSpec.makeMeasureSpec(cardWidth,MeasureSpec.EXACTLY),
                MeasureSpec.makeMeasureSpec(cardHeight,MeasureSpec.EXACTLY));
            setMeasuredDimension(resolveSize(available+getPaddingLeft()+getPaddingRight(),ws),
                resolveSize(desiredHeight,hs));
        }
        @Override protected void onLayout(boolean changed,int l,int t,int r,int b){
            int count=getChildCount(),rows=count==0?1:(count+columns-1)/columns;
            int y=Math.max(0,(getHeight()-rows*(cardHeight+dp(4))+dp(4))/2);
            for(int row=0;row<rows;row++){
                int n=Math.min(columns,count-row*columns);
                int x=(getWidth()-n*(cardWidth+2*gap))/2+gap;
                for(int j=0;j<n;j++){
                    View v=getChildAt(row*columns+j);
                    v.layout(x,y,x+cardWidth,y+cardHeight);
                    x+=cardWidth+2*gap;
                }
                y+=cardHeight+dp(4);
            }
        }
    }
    void renderHand(ArrayList<Integer> cards,long legal,boolean selecting,boolean turn){
        // Keep the identity of every unchanged card. Selection, busy state,
        // hint updates and opponent moves must not recreate its accessibility node.
        for(int i=hand.getChildCount()-1;i>=0;i--){
            CardButton v=(CardButton)hand.getChildAt(i);
            if(!cards.contains(v.card))hand.removeViewAt(i);
        }
        for(int i=0;i<cards.size();i++){
            int c=cards.get(i);
            CardButton v=(CardButton)hand.findViewWithTag("card-"+c);
            if(v==null){
                v=new CardButton(c,false,false);v.setContentDescription(cardName(c));v.setTag("card-"+c);
                v.setOnClickListener(w->tap(c));
                hand.addView(v,i,new LinearLayout.LayoutParams(0,dp(80)));
            }else if(hand.indexOfChild(v)!=i){
                hand.removeView(v);hand.addView(v,i);
            }
            v.update((selected&(1L<<c))!=0,!busy&&!auto&&(selecting||(turn&&(legal&(1L<<c))!=0)));
        }
    }
    LinearLayout vertical(){LinearLayout l=new LinearLayout(this);l.setOrientation(1);return l;}
    void readCardAppearance(android.content.SharedPreferences p){
        String o=p.getString("suits","0123");
        if(o.matches("[0-3]{4}")&&o.chars().distinct().count()==4)
            for(int i=0;i<4;i++)order[i]=o.charAt(i)-'0';
        grouped=p.getBoolean("grouped",true);
        rankMode=Math.max(0,Math.min(2,p.getInt("rankMode",p.getBoolean("ascending",false)?1:0)));
        four=p.getBoolean("four",true);
    }
    @Override public void onCreate(Bundle b){
        super.onCreate(b);
        competitive=getIntent().getBooleanExtra("competitive",true);
        fullOpenTraining=!competitive&&getIntent().getBooleanExtra(OPEN_TRAINING,false);
        profile=Math.max(0,Math.min(2,getIntent().getIntExtra("profile",0)));
        getWindow().getDecorView();
        if(Build.VERSION.SDK_INT>=30){
            getWindow().setDecorFitsSystemWindows(false);

        }else getWindow().getDecorView().setSystemUiVisibility(
            View.SYSTEM_UI_FLAG_LAYOUT_STABLE|View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN|
            View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION|View.SYSTEM_UI_FLAG_FULLSCREEN|
            View.SYSTEM_UI_FLAG_HIDE_NAVIGATION|View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        android.content.SharedPreferences p=getSharedPreferences("table",0);
        readCardAppearance(p);felt=p.getInt("felt",felt);open=p.getBoolean("open",true);samples=p.getInt("samples",32);trickDelay=p.getInt("trickDelay",850);readAutoTiming(p);
        sideWidth=Math.max(164,Math.min(236,getResources().getConfiguration().screenWidthDp/3));pinAnalysis=p.getBoolean("pin_analysis",false);
        LinearLayout root=vertical();tableRoot=root;root.setBackgroundColor(NAVY);root.setPadding(dp(8),dp(8),dp(8),dp(8));setContentView(root);
        if(Build.VERSION.SDK_INT>=30){
            root.setOnApplyWindowInsetsListener((v,insets)->{
                Insets cutout=insets.getInsetsIgnoringVisibility(WindowInsets.Type.displayCutout());
                Insets bars=insets.getInsets(WindowInsets.Type.systemBars());
                int pad=dp(8);v.setPadding(pad+Math.max(cutout.left,bars.left),pad+Math.max(cutout.top,bars.top),
                    pad+Math.max(cutout.right,bars.right),pad+Math.max(cutout.bottom,bars.bottom));
                return insets;
            });
            root.post(()->{if(!isDestroyed()){WindowInsetsController c=root.getWindowInsetsController();if(c!=null){c.hide(WindowInsets.Type.systemBars());c.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);}root.requestApplyInsets();}});
        }
        // Full-width navigation and separate context heading. Reflow
        // preserves these exact view instances and the live decision worker.
        tableHeader=new TableHeader(this,competitive,this::finish,()->switchMode(true),
            ()->switchMode(false),this::showHint,()->{
                if(competitive)showLedger();
                else new AlertDialog.Builder(this).setTitle(tr("pool_table","Пуля · гора · висты")).setMessage(tr("practice_no_pool","Учебные раздачи не входят в игровую пулю. Переключитесь в режим игры для просмотра записи.")).setPositiveButton(tr("close","Закрыть"),null).show();
            },this::showStats,this::sharePosition,this::settings);
        tableBar=tableHeader.tableBar;toolRow=tableHeader.toolRow;heading=tableHeader.heading;
        root.addView(tableHeader,new LinearLayout.LayoutParams(-1,-2));
        LinearLayout content=new LinearLayout(this);tableContent=content;root.addView(content,new LinearLayout.LayoutParams(-1,0,1));
        LinearLayout left=vertical();tableLeft=left;left.setPadding(dp(6),0,dp(6),0);content.addView(left,new LinearLayout.LayoutParams(0,-1,1));
        board=new Board();left.addView(board,new LinearLayout.LayoutParams(-1,0,1));
        review=new DealReview(this);left.addView(review,new LinearLayout.LayoutParams(-1,0,1));
        LinearLayout controls=new LinearLayout(this);tableControls=controls;controls.setGravity(Gravity.CENTER_VERTICAL);left.addView(controls,new LinearLayout.LayoutParams(-1,dp(44)));
        status=label("",14,IVORY);status.setGravity(Gravity.CENTER);status.setMaxLines(2);status.setAutoSizeTextTypeUniformWithConfiguration(10,14,1,android.util.TypedValue.COMPLEX_UNIT_SP);
        controls.addView(status,new LinearLayout.LayoutParams(0,-1,1));
        actions=new LinearLayout(this);controls.addView(actions,new LinearLayout.LayoutParams(0,-1,1.5f));
        hand=new HandStrip();left.addView(hand,new LinearLayout.LayoutParams(-1,dp(88)));
        side=vertical();side.setPadding(dp(9),dp(8),dp(9),dp(8));side.setBackground(bg(PANEL,0xff42566d,10));content.addView(side,new LinearLayout.LayoutParams(dp(sideWidth),-1));
        LinearLayout panelHeader=new LinearLayout(this);panelHeader.setGravity(Gravity.CENTER_VERTICAL);side.addView(panelHeader,new LinearLayout.LayoutParams(-1,dp(44)));
        TextView title=label(tr("kibitzer","Подсказчик"),16,GOLD);title.setTypeface(Typeface.SERIF,Typeface.BOLD);panelHeader.addView(title,new LinearLayout.LayoutParams(0,-1,1));
        title.setGravity(Gravity.CENTER_VERTICAL);title.setAutoSizeTextTypeUniformWithConfiguration(11,16,1,android.util.TypedValue.COMPLEX_UNIT_SP);
        unpinAnalysis=button("×",()->applyPanelPreference(false));unpinAnalysis.setContentDescription(tr("unpin_analysis","Открепить панель анализа"));unpinAnalysis.setTooltipText(tr("unpin_analysis","Открепить панель анализа"));unpinAnalysis.setTextSize(23);panelHeader.addView(unpinAnalysis,new LinearLayout.LayoutParams(dp(44),-1));
        if(competitive){
            scorePreview=label("",12,MUTED);scorePreview.setGravity(Gravity.CENTER);side.addView(scorePreview);
        }
        ScrollView scroll=new ScrollView(this);info=vertical();scroll.addView(info);side.addView(scroll,new LinearLayout.LayoutParams(-1,0,1));
        detail=label("",13,IVORY);info.addView(detail);
        if(!competitive){
            trainingHelp=label("",13,MUTED);trainingHelp.setPadding(0,dp(8),0,0);info.addView(trainingHelp);
        }
        pickup.panelApply=pickup.applyButton();info.addView(pickup.panelApply,0);
        detail.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){if(hintDetail!=null)hintDetail.setText(SuitGlyph.text(s.toString()));}
            public void afterTextChanged(android.text.Editable e){}
        });
        updateAnalysisPanel();
        applyResponsiveLayout();
        if(!competitive||!restoreSession())fresh(false);
    }
    void fresh(boolean rotate){
        sessionReady=true;awaitingResume=false;
        modernBotPolicy=true;
        autoForced=getSharedPreferences("table",0).getBoolean("auto_forced",true);
        autoEquivalent=getSharedPreferences("table",0).getBoolean("auto_equivalent",false);
        readAutoAdvicePreference(getSharedPreferences("table",0));
        revealUnplayed=getSharedPreferences("table",0).getBoolean("reveal_unplayed_"+profile,false);
        cancelDecisions();auto=false;paused=false;hold=false;finishedRecorded=false;usedAuto=false;usedHint=false;usedReplay=false;if(rotate)leader=(leader+1)%3;else if(competitive&&dealNumber==0)leader=rng.nextInt(3);
        if(rotate&&model!=null&&done()){
            if(raspas())streak=Math.min(2,streak+1);
            else if(mode!=5&&model.optJSONObject("settlement")!=null&&model.optJSONObject("settlement").optJSONArray("pool").optInt(declarer())>0)streak=0;
        }
        initialMountain=mountain.clone();
        adviceLog=new JSONArray();adviceLogTruncated=false;
        dealNumber++;practiceAuction=false;practiceRaspasStart=false;auction.clear();defence.clear();declared=-1;
        seed=rng.nextLong();analysis=rng.nextLong();mode=-1;discard=selected=0;path.clear();branches.clear();detail.setText("");load();
    }
    int[] ints(ArrayList<Integer> a){return a.stream().mapToInt(Integer::intValue).toArray();}
    int[] moves(){return ints(path);}
    int phase(){return model==null?0:model.optInt("phase");}
    boolean raspas(){return auctionMode()&&model!=null&&model.optBoolean("raspas");}
    int declarer(){return auctionMode()&&model!=null?model.optInt("declarer",-1):0;}
    int handPosition(int seat){if(seat<0||seat>=3)throw new IllegalArgumentException("seat");return (seat-leader+3)%3+1;}
    String handPositionLabel(int seat){return handPosition(seat)+"-я рука";}
    String player(int i){return i==0?tr("you","Вы"):tr("opponent","Соперник")+" "+i;}
    int dealer(){return (leader+2)%3;}
    String boardPlayer(int seat){
        return player(seat)+(dealer()==seat?" · "+tr("deals_cards","Сдаёт"):"");
    }
    String bidName(int b){if(b==-2)return "—";if(b==-1)return tr("pass","Пас");if(b==15)return tr("misere","Мизер");int z=b-(b>15?1:0);int m=BID_SUITS[z%5];return (6+z/5)+" "+(m==4?tr("nt_short","БК"):suits[m]);}
    int bidRank(int l,int m){if(m==5)return 15;int i=0;while(BID_SUITS[i]!=m)i++;return (l-6)*5+i+(l>=9?1:0);}
    boolean allowed(int b){JSONArray a=model.optJSONArray("allowed");if(a!=null)for(int i=0;i<a.length();i++)if(a.optInt(i)==b)return true;return false;}
    JSONObject read(int action)throws JSONException{return new PositionInput(this).read(action,null);}
    void syncModel(){if(auctionMode()){mode=model.optInt("mode",-1);level=model.optInt("level",6);}}
    void load(){try{model=read(0);syncModel();render();saveSession();schedule();}catch(Exception e){busy=false;auto=false;paused=true;android.util.Log.e("PreferansLab","Table state load failed",e);status.setText(tr("error","Ошибка")+": "+e.getMessage());}}
    boolean playing(){return auctionMode()?phase()==2:mode>=0&&Long.bitCount(discard)==2;}
    boolean selecting(){return auctionMode()?phase()==1:mode>=0&&!playing();}
    void say(int b){if(!auctionMode()||busy||auto||next()!=0||phase()!=0||!allowed(b))return;awaitingResume=false;paused=false;auction.add(b);load();}
    void whist(int b){if(!auctionMode()||busy||auto||next()!=0||phase()!=4||!allowed(b))return;awaitingResume=false;paused=false;defence.add(b);load();}
    void declareContract(int bid){
        if(!auctionMode()||busy||auto||next()!=0||phase()!=3||!allowed(bid))return;
        awaitingResume=false;paused=false;declared=bid;load();
    }
    static final String SESSION="competitive_session";
    JSONObject snapshot() throws JSONException {
        JSONObject j=new JSONObject();
        j.put("version",SessionSnapshot.VERSION).put("modernBotPolicy",modernBotPolicy).put("profile",profile).put("streak",streak).put("initialMountain",new JSONArray(initialMountain)).put("seed",seed).put("analysis",analysis).put("leader",leader)
         .put("number",dealNumber).put("declared",declared).put("discard",discard).put("selected",selected)
         .put("open",open).put("revealUnplayed",revealUnplayed).put("recorded",finishedRecorded).put("hint",usedHint).put("autoUsed",usedAuto).put("paused",paused||auto).put("adviceLog",adviceLog).put("adviceLogTruncated",adviceLogTruncated)
         .put("auction",new JSONArray(auction)).put("defence",new JSONArray(defence)).put("path",new JSONArray(path))
         .put("pool",new JSONArray(pool)).put("mountain",new JSONArray(mountain)).put("rounds",rounds);
        JSONArray w=new JSONArray();for(int[] a:whists)w.put(new JSONArray(a));j.put("whists",w);return j;
    }
    void saveSession(){
        if(!competitive||!sessionReady||model==null)return;
        try{
            // One transaction: history and ledger cannot be persisted separately.
            if(!getSharedPreferences(sessionName(),0).edit().putString("state",snapshot().toString()).commit())
                throw new IllegalStateException("commit failed");
            // The score and history are the authority. Rebuild the derived
            // statistics only after the committed snapshot exists.
            if(finishedRecorded&&rounds.length()>0)LabStats.recordRound(this,rounds.optJSONObject(rounds.length()-1));
        }catch(Exception e){android.util.Log.e("PreferansLab","Session save failed",e);
            status.setText(tr("save_failed","Не удалось сохранить раздачу"));}
    }
    // Archive storage is deliberately disjoint from competitive recovery.
    static final String COMPLETED_ARCHIVE=DealArchive.STORE;
    JSONObject completedArchiveEntry() throws JSONException {
        if(!sessionReady||!done()||!finishedRecorded)
            throw new IllegalStateException("Only completed deals can be archived");
        return new JSONObject().put("archiveVersion",1).put("completed",true)
            .put("competitiveOrigin",competitive).put("withAuction",auctionMode())
            .put("fullOpen",openTraining()).put("mode",mode).put("level",level).put("contract",contract())
            .put("sourceRevision",BuildConfig.SOURCE_REVISION)
            .put("snapshot",snapshot());
    }
    void saveCompletedDeal(){
        try{
            new DealArchive(this).save(completedArchiveEntry());
            Toast.makeText(this,tr("archive_saved","Раздача сохранена"),Toast.LENGTH_SHORT).show();
        }catch(Exception e){
            android.util.Log.e("PreferansLab","Completed deal archive failed",e);
            Toast.makeText(this,tr("archive_failed","Не удалось сохранить завершённую раздачу"),Toast.LENGTH_LONG).show();
        }
    }
    static void readList(JSONArray a,ArrayList<Integer> out,int max,int lo,int hi)throws JSONException{
        if(a.length()>max)throw new JSONException("history too long");
        out.clear();for(int i=0;i<a.length();i++){int v=a.getInt(i);if(v<lo||v>hi)throw new JSONException("invalid history");out.add(v);}
    }
    static void readTotals(JSONArray a,int[] out)throws JSONException{
        if(a.length()!=out.length)throw new JSONException("invalid totals");
        for(int i=0;i<out.length;i++){out[i]=a.getInt(i);if(out[i]<0)throw new JSONException("negative total");}
    }
    // Absence is the historical v1 format; a present but malformed flag
    // must not silently change the contract policy on replay.
    static boolean snapshotPolicy(JSONObject j)throws JSONException{
        if(!j.has("modernBotPolicy"))return false;
        Object flag=j.get("modernBotPolicy");
        if(!(flag instanceof Boolean))throw new JSONException("invalid opponent policy flag");
        return (Boolean)flag;
    }
    boolean restoreSession(){
        try{
            String raw=getSharedPreferences(sessionName(),0).getString("state",null);
            if(raw==null){
                java.io.File file=new java.io.File(getApplicationInfo().dataDir,"shared_prefs/"+sessionName()+".xml");
                if(new java.io.File(file.getPath()+".bak").exists()||(file.exists()&&!SessionSnapshot.emptyPreferences(file)))
                    throw new JSONException("missing session record");
                return false;
            }
            JSONObject j=SessionSnapshot.read(raw,profile);
            modernBotPolicy=snapshotPolicy(j);
            streak=j.optInt("streak",0);if(streak<0||streak>2)throw new JSONException("invalid streak");
            if(j.has("initialMountain"))readTotals(j.getJSONArray("initialMountain"),initialMountain);
            seed=j.getLong("seed");analysis=j.getLong("analysis");leader=j.getInt("leader");dealNumber=j.getInt("number");
            declared=j.getInt("declared");discard=j.getLong("discard");selected=j.getLong("selected");
            open=j.getBoolean("open");revealUnplayed=j.optBoolean("revealUnplayed",false);finishedRecorded=j.getBoolean("recorded");usedHint=j.getBoolean("hint");usedAuto=j.getBoolean("autoUsed");
            adviceLog=j.optJSONArray("adviceLog");if(adviceLog==null)adviceLog=new JSONArray();
            if(adviceLog.length()>256)throw new JSONException("invalid advice log");
            for(int i=0;i<adviceLog.length();i++)if(adviceLog.optJSONObject(i)==null)throw new JSONException("invalid advice entry");
            adviceLogTruncated=j.optBoolean("adviceLogTruncated",false);
            if(leader<0||leader>2||dealNumber<1||selected<0||selected>0xffffffffL||Long.bitCount(selected)>2)throw new JSONException("invalid snapshot");
            readList(j.getJSONArray("auction"),auction,60,-1,25);readList(j.getJSONArray("defence"),defence,2,0,1);readList(j.getJSONArray("path"),path,30,0,31);
            readTotals(j.getJSONArray("pool"),pool);readTotals(j.getJSONArray("mountain"),mountain);
            JSONArray w=j.getJSONArray("whists");if(w.length()!=3)throw new JSONException("invalid whists");for(int i=0;i<3;i++)readTotals(w.getJSONArray(i),whists[i]);
            rounds=j.getJSONArray("rounds");
            model=read(0);syncModel();
            if(finishedRecorded!=done())throw new JSONException("ledger completion differs from the replayed game");
            if(finishedRecorded){
                JSONObject last=rounds.getJSONObject(rounds.length()-1);
                if(last.has("id")&&(!last.getString("id").equals(Long.toHexString(seed)+":"+Long.toHexString(analysis))
                   ||last.getInt("bid")!=model.optInt("bid",-1)||last.getInt("declarer")!=declarer()
                   ||last.getBoolean("unplayed")!=model.optBoolean("unplayed")
                   ||last.getInt("whistMask")!=model.optInt("whistMask")
                   ||!last.getJSONArray("tricks").toString().equals(model.getJSONArray("tricks").toString())
                   ||!SessionSnapshot.sameSettlement(last.getJSONObject("settlement"),model.getJSONObject("settlement"))))
                    throw new JSONException("ledger differs from the replayed game");
            }
            if(rounds.length()!=dealNumber-(finishedRecorded?0:1))throw new JSONException("ledger/history count mismatch");
            if((selected&~model.optLong("own"))!=0||(!selecting()&&selected!=0))throw new JSONException("invalid selection");
            cancelDecisions();
            paused=j.getBoolean("paused");
            // Legacy and current unfinished sessions open at the committed position.
            // Rebuilding the UI never queues autoplay, bot turns or analysis.
            awaitingResume=!done();
            sessionReady=true;auto=false;hold=false;render();saveSession();return true;
        }catch(Exception e){
            // Preserve the saved evidence, never replace an unreadable pool silently.
            cancelDecisions();sessionReady=false;awaitingResume=false;auto=false;model=null;
            android.util.Log.w("PreferansLab","Competitive session restoration rejected");
            new AlertDialog.Builder(this).setTitle(tr("restore_failed","Не удалось восстановить пулю"))
                .setMessage(tr("restore_note","Запись сохранена. Можно вернуться в меню или начать новую пулю."))
                .setNegativeButton(tr("menu","Меню"),(d,w)->finish())
                .setPositiveButton(tr("new_pool","Новая пуля"),(d,w)->confirmNewPool()).setCancelable(false).show();
            return true;
        }
    }
    void resetPool(){
        Arrays.fill(pool,0);Arrays.fill(mountain,0);for(int[] a:whists)Arrays.fill(a,0);
        rounds=new JSONArray();dealNumber=0;leader=0;streak=0;model=null;fresh(false);
    }
    void confirmNewPool(){
        new AlertDialog.Builder(this).setTitle(tr("new_pool","Новая пуля"))
          .setMessage(tr("reset_pool_note","Удалить текущую запись и незавершённую раздачу?"))
          .setNegativeButton(tr("cancel","Отмена"),null).setPositiveButton(tr("new_pool","Новая пуля"),(d,w)->resetPool()).show();
    }
    void confirmClosePool(){
        new AlertDialog.Builder(this).setTitle(tr("end_pool","Завершить текущую пулю"))
            .setMessage(tr("end_pool_note","Текущая запись пули будет закрыта. Статистика сыгранных раздач и архив сохранятся."))
            .setNegativeButton(tr("cancel","Отмена"),null)
            .setPositiveButton(tr("end_pool","Завершить текущую пулю"),(d,w)->endPool()).show();
    }
    void endPool(){
        if(!competitive)return;
        if(!getSharedPreferences(sessionName(),0).edit().remove("state").commit()){
            saveSession();
            Toast.makeText(this,tr("save_failed","Не удалось сохранить раздачу"),Toast.LENGTH_LONG).show();
            return;
        }
        cancelDecisions();sessionReady=false;auto=false;paused=true;
        finish();
    }
    void scoreRow(LinearLayout parent,String[] values,boolean header){
        LinearLayout row=new LinearLayout(this);row.setGravity(Gravity.CENTER_VERTICAL);
        row.setBackgroundColor(header?0xff30445c:0xff24364b);
        for(int i=0;i<values.length;i++){
            TextView t=label(values[i],14,header?GOLD:IVORY);t.setGravity(i==0?Gravity.START|Gravity.CENTER_VERTICAL:Gravity.CENTER);
            t.setPadding(dp(6),dp(8),dp(6),dp(8));row.addView(t,new LinearLayout.LayoutParams(0,-2,i==0?1.6f:1f));
        }
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,-2);p.bottomMargin=dp(1);parent.addView(row,p);
    }
    void showLedger(){
        LinearLayout l=vertical();l.setBackgroundColor(NAVY);l.setPadding(dp(12),dp(8),dp(12),dp(8));
        scoreRow(l,new String[]{tr("player","Игрок"),tr("pool","Пуля"),tr("mountain","Гора"),tr("whists_net","Висты ±")},true);
        for(int i=0;i<3;i++){int net=0;for(int j=0;j<3;j++)net+=whists[i][j]-whists[j][i];scoreRow(l,new String[]{player(i),""+pool[i],""+mountain[i],(net>0?"+":"")+net},false);}
        TextView wt=label(tr("directed_whists","Висты: кто на кого"),15,GOLD);wt.setPadding(0,dp(12),0,dp(4));l.addView(wt);
        scoreRow(l,new String[]{"",player(0),player(1),player(2)},true);
        for(int i=0;i<3;i++)scoreRow(l,new String[]{player(i),i==0?"—":""+whists[i][0],i==1?"—":""+whists[i][1],i==2?"—":""+whists[i][2]},false);
        TextView ht=label(tr("pool_history","Запись по раздачам")+" ("+rounds.length()+")",15,GOLD);ht.setPadding(0,dp(12),0,dp(4));l.addView(ht);
        scoreRow(l,new String[]{tr("deal","Раздача"),tr("pool","Пуля"),tr("mountain","Гора")},true);
        for(int i=rounds.length()-1;i>=0;i--){
            JSONObject r=rounds.optJSONObject(i);if(r==null)continue;JSONObject a=r.optJSONObject("settlement");
            if(a!=null)scoreRow(l,new String[]{r.optInt("number")+" · "+r.optString("contract"),triple(a.optJSONArray("pool")),triple(a.optJSONArray("mountain"))},false);
        }
        TextView note=label(tr("ledger_note","Накопительная запись; закрытие и окончательный расчёт пули ещё не реализованы."),12,MUTED);note.setPadding(0,dp(8),0,dp(4));l.addView(note);
        ScrollView scroll=new ScrollView(this);scroll.addView(l);
        new AlertDialog.Builder(this).setTitle(profileName()+" · "+tr("pool_table","Пуля · гора · висты")).setView(scroll)
          .setNeutralButton(tr("new_pool","Новая пуля"),(d,w)->confirmNewPool())
          .setNegativeButton(tr("end_pool_short","Завершить"),(d,w)->confirmClosePool())
          .setPositiveButton(tr("close","Закрыть"),null).show();
    }
    String triple(JSONArray a){return a==null?"—":a.optInt(0)+" / "+a.optInt(1)+" / "+a.optInt(2);}
    void recordCompetitive(){
        if(finishedRecorded)return;
        JSONObject l=model.optJSONObject("settlement");if(l==null)return;
        JSONArray p=l.optJSONArray("pool"),m=l.optJSONArray("mountain"),w=l.optJSONArray("whists");
        if(p==null||m==null||w==null)return;
        try{
            JSONObject row=new JSONObject().put("number",dealNumber).put("contract",contract()).put("settlement",l)
                .put("id",Long.toHexString(seed)+":"+Long.toHexString(analysis)).put("profile",profile).put("bid",model.optInt("bid",-1))
                .put("declarer",declarer()).put("tricks",model.getJSONArray("tricks")).put("unplayed",model.optBoolean("unplayed"))
                .put("whistMask",model.optInt("whistMask")).put("category",usedAuto?"auto":usedHint?"assisted":"manual");
            for(int i=0;i<3;i++){pool[i]+=p.getInt(i);mountain[i]+=m.getInt(i);for(int j=0;j<3;j++)whists[i][j]+=w.getJSONArray(i).getInt(j);}
            rounds.put(row);finishedRecorded=true;
            saveSession();
        }catch(JSONException ex){throw new IllegalStateException(ex);}
    }
    boolean done(){return model!=null&&model.optBoolean("done");}
    int next(){return model.optInt("next",0);}
    String cardName(int c){return ranks[c%8]+suits[c/8];}
    String contract(){if(auctionMode()){if(model==null)return tr("auction","Торговля");if(raspas())return tr("raspas","Распасовка");if(phase()==0)return tr("auction","Торговля")+" · "+bidName(model.optInt("bid",-1));return bidName(model.optInt("bid",-1));}return mode<0?tr("choose","Выбор контракта"):mode==5?tr("misere","Мизер"):level+" "+(mode==4?tr("nt","без козыря"):suits[mode]);}
    int ink(int c){return SuitGlyph.ink(c/8,four);}
    ArrayList<Integer> sorted(long mask,JSONArray source){
        ArrayList<Integer> a=new ArrayList<>();
        if(source!=null)for(int i=0;i<source.length();i++){int c=source.optInt(i,-1);if(c>=0&&c<32&&(mask&(1L<<c))!=0&&!a.contains(c))a.add(c);}
        for(int c=0;c<32;c++)if((mask&(1L<<c))!=0&&!a.contains(c))a.add(c);
        return CardOrder.sort(a,order,grouped,rankMode);
    }
    void render(){
        if(model==null)return;
        String context=competitive?profileName():openTraining()?tr("practice_open_short","Открытые карты"):tr("practice_closed_short","Закрытые карты");
        heading.setText(context+" · "+contract()+"  ·  "+tr("deal","Раздача")+" "+dealNumber);
        desiredActions.clear();
        long own=model.optLong("own");long legal=model.optLong("legal");
        boolean selecting=selecting();boolean turn=playing()&&!done()&&next()==0&&!hold;
        ArrayList<Integer> cards=sorted(own,model.optJSONArray("order"));
        renderHand(cards,legal,selecting,turn);
        board.setContentDescription(player(1)+" · "+handPositionLabel(1)+"; "+player(2)+" · "+handPositionLabel(2)+"; "+player(0)+" · "+handPositionLabel(0));
        board.invalidate();
        if(scorePreview!=null)scorePreview.setText(tr("pool","Пуля")+"  "+pool[0]+"   ·   "+tr("mountain","Гора")+"  "+mountain[0]);
        if(auctionMode()&&phase()==0){
            status.setText(busy?tr("thinking","Расчёт хода…"):next()==0?tr("your_bid","Ваше слово")+" · "+bidName(model.optInt("bid",-1)):player(next())+" · "+tr("auction","Торговля"));
            detail.setText(profileName()+" · "+tr("auction","Торговля")+"\n"+tr("current_bid","Старшая заявка")+": "+bidName(model.optInt("bid",-1))+"\n"+tr("first_hand","Первая рука")+": "+player(leader));
            if(next()==0&&!busy&&!auto){
                addButton("make_bid",tr("make_bid","Сделать заявку"),this::chooseContract);
                int high=model.optInt("bid",-1);
                if(high>=0&&allowed(high))addButton("match_bid",bidName(high)+" "+tr("here","здесь"),()->say(high));
                addButton("pass",tr("pass","Пас"),()->say(-1));
            }
        }else if(auctionMode()&&phase()==3){
            status.setText(tr("declare","Закажите игру"));
            detail.setText(tr("minimum_bid","Не ниже")+": "+bidName(model.optInt("bid"))+"\n"+tr("discard","Снос")+": "+names(discard));
            if(!busy&&!auto)addButton("declare_contract",tr("declare_contract","Заказать контракт"),this::chooseContract);
        }else if(auctionMode()&&phase()==4){
            status.setText(next()==0?tr("your_defence","Вист или пас?"):player(next())+" · "+tr("defence","Защита"));
            detail.setText(player(declarer())+" · "+tr("declarer","Разыгрывающий")+
                (openTraining()?"":"\n"+tr("closed_whist","Вист втемную")));
            if(next()==0&&!busy&&!auto){addButton("whist",tr("whist","Вист"),()->whist(1));addButton("whist_pass",tr("whist_pass","Пас на висте"),()->whist(0));}
        }else if(competitive&&done()){
            recordCompetitive();auto=false;busy=false;hold=false;
            if(scorePreview!=null)scorePreview.setText(tr("pool","Пуля")+"  "+pool[0]+"   ·   "+tr("mountain","Гора")+"  "+mountain[0]);
            int t=declarer()<0?model.optJSONArray("tricks").optInt(0):model.optJSONArray("tricks").optInt(declarer());
            boolean made=model.optBoolean("unplayed")||(mode==5?t==0:t>=level);
            status.setText(raspas()?tr("raspas_done","Распасовка завершена")+" · "+t+" "+tr("tricks","взяток"):player(declarer())+" · "+(made?tr("made","Контракт сыгран"):tr("failed","Контракт не сыгран")));
            JSONObject l=model.optJSONObject("settlement");
            StringBuilder result=new StringBuilder(tr("deal_result","Результат раздачи")+"\n");
            if(l!=null){JSONArray p=l.optJSONArray("pool"),m=l.optJSONArray("mountain");
                for(int i=0;i<3;i++)result.append(player(i)).append(": +").append(p.optInt(i)).append(" / +").append(m.optInt(i)).append('\n');}
            detail.setText(result.toString());
            addButton("save_completed",tr("save_completed","Сохранить раздачу"),this::saveCompletedDeal);
            addButton("new_deal",tr("new_deal","Следующая раздача"),()->fresh(true));
            addButton("history",tr("history","История ходов"),this::history);
        }else if(!competitive&&!practiceAuction&&mode<0){
            status.setText(tr("practice_choose_prompt","Выберите режим тренировки."));
            detail.setText(tr("practice_choose_detail","Выбрать контракт — игра без торговли, вы разыгрывающий.\nТорговля — обычный аукцион.\nПас / Распасовка — тренировка распасовки без торговли."));
            addButton("choose_button",tr("choose_button","Выбрать контракт"),this::chooseContract);
            addButton("auction",tr("auction","Торговля"),()->startPracticeAuction(false));
            addButton("practice_pass",tr("practice_pass","Пас / Распасовка"),()->startPracticeAuction(true));
        }else if(selecting()){
            status.setText(tr("discard_prompt","Выберите две карты в снос")+" ("+Long.bitCount(selected)+"/2)");
            detail.setText(tr("talon","Прикуп")+": "+names(model.optLong("talon"))+"\n"+tr("discard","Снос")+": "+names(selected));
            Button confirm=actionButton("confirm_discard",tr("confirm_discard","Подтвердить снос"),()->{if(selecting()&&!busy&&!auto&&Long.bitCount(selected)==2){awaitingResume=false;paused=false;discard=selected;selected=0;detail.setText("");load();}});confirm.setEnabled(!busy&&!auto&&Long.bitCount(selected)==2);addAction(confirm);
        }else{
            if(done()){
                int n=model.optJSONArray("tricks").optInt(0);
                int taken=declarer()>=0?model.optJSONArray("tricks").optInt(declarer()):n;
                boolean success=model.optBoolean("unplayed")||(mode==5?taken==0:taken>=level);
                status.setText((raspas()?tr("raspas_done","Распасовка завершена"):success?tr("made","Контракт сыгран"):tr("failed","Контракт не сыгран"))+" · "+n+" "+tr("tricks","взяток"));
                if(!finishedRecorded){finishedRecorded=true;
                    String category=usedReplay?"replay":usedAuto?"auto":usedHint?"assisted":"manual";
                    if(practiceAuction)LabStats.practiceAuctionCompleted(this,raspas(),n,category);
                    else LabStats.tableCompleted(this,mode,level,n,openTraining()?"open_"+category:category);
                    if(auto)autoCount++;
                }
                auto=false;busy=false;hold=false;
                detail.setText(tr("deal_result","Результат раздачи")+"\n"+status.getText());
                addButton("save_completed",tr("save_completed","Сохранить раздачу"),this::saveCompletedDeal);
                addButton("new_deal",tr("new_deal","Следующая раздача"),()->fresh(true));
            }else{
                detail.setText(paused&&usedReplay?tr("hindsight","Повтор хода: ранее увиденные карты уже известны игроку."):"");
                status.setText(busy?tr("thinking","Расчёт хода…"):hold?tr("trick_winner","Взятка")+": "+player(model.optInt("lastWinner",0)):next()==0?tr("your_turn","Ваш ход"):tr("opponent_turn","Ход соперника"));
                if(hold&&!auto)addButton("continue",tr("continue","Продолжить"),()->{hold=false;render();schedule();});
            }
            renderReplayActions();
            addButton("history",tr("history","История ходов"),this::history);
        }
        if(turn()!=null){
            addButton("auto",auto?tr("stop","Остановить авто"):tr("auto","Авто"),this::toggleAuto);
            if(!auto&&!busy)addButton("auto_step",tr("auto_step","Шаг"),()->requestAuto(true));
            if(auto)status.append("\n"+(singleAutoStep?tr("auto_step_state","Авто · один ход"):tr("auto_running","Авто выполняется")));
            else if(paused||awaitingResume)status.append("\n"+tr("auto_paused","Пауза"));
            if((paused||awaitingResume)&&!auto&&!playing())
                addButton("resume_preparation",tr("resume","Продолжить"),this::resumePlay);
        }
        finishActions();
        updateReview();
        updateAnalysisPanel();
        if(trainingHelp!=null)trainingHelp.setText(trainingInstructions());
        if(hintTrainingHelp!=null)hintTrainingHelp.setText(trainingInstructions());
        if(currentAutoDecision()&&adviceWanted())presentAutoDecision();
        pickup.refresh();
    }
    String names(long mask){StringBuilder b=new StringBuilder();for(int c:sorted(mask,null))b.append(cardName(c)).append(" ");return b.toString();}
    private Button contractCell(String name,int color,Runnable action){
        Button b=button(name,action);
        b.setText(SuitGlyph.text(name));
        b.setTextSize(17);b.setSingleLine(false);b.setMaxLines(2);b.setEllipsize(null);b.setPadding(dp(2),0,dp(2),0);
        b.setTextColor(color);b.setBackground(bg(IVORY,0xff9d927f,5));
        b.setAutoSizeTextTypeUniformWithConfiguration(11,17,1,android.util.TypedValue.COMPLEX_UNIT_SP);
        return b;
    }
    void chooseContract(){
        if(busy||auto||(contractDialog!=null&&contractDialog.isShowing())||(auctionMode()?(next()!=0||(phase()!=0&&phase()!=3)):mode>=0))return;
        final int[] columns={0,3,2,1,4};
        final int dialogWidth=Math.min(dp(640),Math.max(dp(240),dp(getResources().getConfiguration().screenWidthDp)-dp(24)));
        final int margin=dp(2), padding=dp(12);
        // Put misere beside the first row instead of below a sixth row.
        // On exceptionally short screens the grid remains scrollable.
        final int width=Math.max(dp(24),Math.min(dp(90),(dialogWidth-2*padding-(portraitLayout?10:12)*margin-dp(32))/(portraitLayout?5:6)));
        final int height=dp(44);
        LinearLayout l=vertical();l.setPadding(padding,dp(4),padding,dp(4));
        // The title and labelled grid already explain the task.
        ScrollView scroll=new ScrollView(this);scroll.setId(R.id.contract_scroll);scroll.setFillViewport(false);
        scroll.setVerticalScrollBarEnabled(true);scroll.setScrollbarFadingEnabled(false);scroll.addView(l);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("choose","Выбор контракта"))
            .setView(scroll).setNegativeButton(tr("cancel","Отмена"),null).create();
        Button misere=contractCell(tr("misere","Мизер"),0xff29384b,()->{dialog.dismiss();if(auctionMode()){if(phase()==0)say(15);else declareContract(15);}else{level=6;mode=5;load();}});
        if(auctionMode()){misere.setEnabled(allowed(15));misere.setAlpha(allowed(15)?1f:.38f);}
        for(int n=6;n<=10;n++){
            LinearLayout row=new LinearLayout(this);row.setGravity(Gravity.CENTER);
            l.addView(row,new LinearLayout.LayoutParams(-1,height+2*margin));
            final int tricks=n;
            for(int suit:columns){
                final int contractMode=suit;
                String name=n+" "+(suit==4?tr("nt_short","БК"):suits[suit]);
                int bid=bidRank(tricks,contractMode);
                Button b=contractCell(name,suit==4?0xff29384b:ink(suit*8),()->{dialog.dismiss();if(auctionMode()){if(phase()==0)say(bid);else declareContract(bid);}else{level=tricks;mode=contractMode;load();}});
                if(auctionMode()){b.setEnabled(allowed(bid));b.setAlpha(allowed(bid)?1f:.38f);}
                LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(width,height);
                lp.setMargins(margin,margin,margin,margin);row.addView(b,lp);
            }
            LinearLayout.LayoutParams extra=new LinearLayout.LayoutParams(width,height);
            extra.setMargins(margin,margin,margin,margin);
            // Empty cells keep all five ordinary columns aligned.
            if(!portraitLayout)row.addView(n==6?misere:new View(this),extra);
        }
        if(portraitLayout){LinearLayout.LayoutParams mp=new LinearLayout.LayoutParams(-1,height);mp.setMargins(margin,margin,margin,margin);l.addView(misere,mp);}
        contractDialog=dialog;
        dialog.setOnDismissListener(d->{if(contractDialog==dialog)contractDialog=null;});
        dialog.show();
        if(dialog.getWindow()!=null)dialog.getWindow().setLayout(dialogWidth,-2);
    }
    void tap(int c){
        if(busy||auto||c<0||c>=32||model==null||done()||(model.optLong("own")&(1L<<c))==0)return;
        if(selecting()){long b=1L<<c;if((selected&b)!=0)selected^=b;else if(Long.bitCount(selected)<2)selected|=b;render();saveSession();return;}
        if(playing()&&next()==0&&!hold&&(model.optLong("legal")&(1L<<c))!=0){
            // A new human move after rewinding explicitly resumes normal play.
            if(paused||awaitingResume){awaitingResume=false;paused=false;cancelDecisions();}
            int chosen=equivalentManualCard(c);
            if(chosen>=0&&chosen!=c)logSimpleAdvice("automatic-equivalent",chosen,"Seeded selection within tapped card equivalence class; tapped="+c);
            append(chosen>=0?chosen:c);
        }
    }
    private enum Turn { BID, DISCARD, DECLARE, WHIST, CARD }

    private Turn turn(){
        if(model==null||done())return null;
        if(selecting())return Turn.DISCARD;
        if(playing())return Turn.CARD;
        if(!auctionMode())return null;
        switch(phase()){
            case 0:return Turn.BID;
            case 3:return Turn.DECLARE;
            case 4:return Turn.WHIST;
            default:return null;
        }
    }

    private static final class Decision {
        final Turn turn;
        final int choice;
        final long pair;
        final JSONObject evidence;
        Decision(Turn turn,int choice,long pair,JSONObject evidence){
            this.turn=turn;this.choice=choice;this.pair=pair;this.evidence=evidence;
        }
    }

    // Snapshot the input on the UI thread, then validate the candidate state
    // through the normal replay entry point before publishing a move.
    private static final class PositionInput {
        final long seed,analysis,discard;
        final int leader,mode,samples,declared,profile,streak;
        final int[] auction,defence,path,mountain;
        final boolean withAuction,fullOpen,openMisere,modernPolicy;
        PositionInput(TableActivity table){
            seed=table.seed;analysis=table.analysis;discard=table.discard;
            leader=table.leader;mode=table.mode;samples=table.samples;declared=table.declared;
            profile=table.profile;streak=table.streak;mountain=table.initialMountain.clone();
            auction=table.ints(table.auction);defence=table.ints(table.defence);path=table.moves();
            withAuction=table.auctionMode();fullOpen=table.openTraining();
            openMisere=table.open;modernPolicy=table.modernBotPolicy;
        }
        private static int[] plus(int[] values,int choice){
            int[] next=Arrays.copyOf(values,values.length+1);
            next[values.length]=choice;
            return next;
        }
        JSONObject read(int action,Decision decision)throws JSONException{
            long dead=discard;int bid=declared;
            int[] bids=auction,whists=defence,history=path;
            if(decision!=null)switch(decision.turn){
                case BID:bids=plus(bids,decision.choice);break;
                case DISCARD:dead=decision.pair;break;
                case DECLARE:bid=decision.choice;break;
                case WHIST:whists=plus(whists,decision.choice);break;
                case CARD:history=plus(history,decision.choice);break;
            }
            if(withAuction){
                return new JSONObject(fullOpen
                    ?openTrainingAuctionState(seed,analysis,leader,bids,dead,bid,whists,history,samples,action,profile,streak,mountain)
                    :profileStateVersioned(seed,analysis,leader,bids,dead,bid,whists,history,samples,openMisere,action,profile,streak,mountain,modernPolicy));
            }
            return new JSONObject(fullOpen
                ?openTrainingState(seed,analysis,leader,mode,dead,history,samples,action)
                :state(seed,analysis,leader,mode,dead,history,samples,openMisere,action));
        }
    }

    private static final class DecisionResult {
        final Decision decision;
        final JSONObject nextModel;
        DecisionResult(Decision decision,JSONObject nextModel){
            this.decision=decision;this.nextModel=nextModel;
        }
    }

    private Decision autoDecision;
    private String autoDecisionKey="";
    private Future<?> decisionWork;
    private AtomicBoolean decisionCancellation;

    private void cancelDecisions(){
        epoch++;handler.removeCallbacksAndMessages(null);
        if(decisionCancellation!=null)decisionCancellation.set(true);
        if(decisionWork!=null)decisionWork.cancel(false);
        decisionWork=null;decisionCancellation=null;
        autoDecision=null;autoDecisionKey="";busy=false;singleAutoStep=false;trickPause=null;
        pickup.invalidate();
    }

    void append(int card){
        if(!playing()||done())return;
        Decision decision=new Decision(Turn.CARD,card,0,null);
        try{commitDecision(decision,new PositionInput(this).read(0,decision));}
        catch(Exception e){decisionFailed(e);}
    }

    private void commitDecision(Decision decision,JSONObject nextModel){
        boolean localStep=singleAutoStep;
        boolean continuePickup=auto&&!localStep&&decision.turn==Turn.DISCARD&&auctionMode();
        autoDecision=null;autoDecisionKey="";
        switch(decision.turn){
            case BID:auction.add(decision.choice);break;
            case DISCARD:discard=decision.pair;selected=0;break;
            case DECLARE:declared=decision.choice;break;
            case WHIST:defence.add(decision.choice);break;
            case CARD:
                if(auto&&forcedHumanMove())logSimpleAdvice("automatic-forced",decision.choice,"Exactly one legal card; no strategic choice or solver call.");
                branches.computeIfAbsent(path.toString(),k->new LinkedHashSet<>()).add(decision.choice);
                path.add(decision.choice);break;
        }
        model=nextModel;syncModel();
        if(continuePickup){
            // Carry the evaluated bid forward with the same discard and
            // evidence. A narrower second search can produce a different bid.
            installAutoDecision(new Decision(Turn.DECLARE,decision.choice,decision.pair,decision.evidence));
        }
        if(localStep){
            singleAutoStep=false;auto=false;paused=!done();
        }
        hold=decision.turn==Turn.CARD&&path.size()%3==0&&!done()&&!paused;
        render();saveSession();
        if(hold){
            refreshAdvice();
            scheduleTrickPause();
        }else schedule();
    }

    private void scheduleTrickPause(){
        if(trickPause!=null)handler.removeCallbacks(trickPause);
        int generation=epoch;
        trickPause=()->{
            trickPause=null;
            if(generation!=epoch||!hold||!foreground||paused||isFinishing())return;
            hold=false;render();schedule();
        };
        handler.postDelayed(trickPause,auto?autoTrickDelay():trickDelay);
    }

    void resumePlay(){
        if(!foreground||!sessionReady||done())return;
        cancelDecisions();awaitingResume=false;paused=false;hold=false;
        render();saveSession();schedule();
    }

    static final String AUTO_ACK="competitive_auto_ack_v1";
    void toggleAuto(){
        if(auto)setAuto(false);
        else requestAuto(false);
    }
    private void requestAuto(boolean oneStep){
        if(!foreground||!sessionReady||turn()==null||auto||(autoWarning!=null&&autoWarning.isShowing()))return;
        SharedPreferences prefs=getSharedPreferences("table",0);
        if(!competitive||prefs.getBoolean(AUTO_ACK,false)){beginAuto(oneStep);return;}
        LinearLayout content=vertical();
        content.setPadding(dp(20),dp(12),dp(20),dp(8));
        TextView message=new TextView(this);
        message.setText(tr("competitive_auto_note","Автоматически сыграть текущую раздачу по обычным правилам. Запись войдёт в текущую пулю и будет отмечена как авто, даже если вы продолжите вручную."));
        content.addView(message);
        CheckBox ack=new CheckBox(this);
        ack.setText(tr("competitive_auto_ack","Прочитано, понятно. Больше не показывать."));
        content.addView(ack);
        ScrollView scroll=new ScrollView(this);scroll.addView(content);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("auto","Авто")).setView(scroll)
            .setNegativeButton(tr("cancel","Отмена"),null)
            .setPositiveButton(oneStep?tr("auto_step","Шаг"):tr("auto","Авто"),null).show();
        autoWarning=dialog;
        dialog.setOnDismissListener(d->{if(autoWarning==dialog)autoWarning=null;schedule();});
        dialog.getButton(AlertDialog.BUTTON_NEGATIVE).setOnClickListener(v->dialog.dismiss());
        final int generation=epoch;
        final String key=decisionKey();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(dialog.isShowing()&&foreground&&generation==epoch&&key.equals(decisionKey())){
                beginAuto(oneStep);
                if(auto&&ack.isChecked())prefs.edit().putBoolean(AUTO_ACK,true).apply();
            }
            dialog.dismiss();
        });
    }

    void setAuto(boolean start){
        if(start){beginAuto(false);return;}
        if(!foreground||!sessionReady||turn()==null||auto==start)return;
        cancelDecisions();hold=false;awaitingResume=false;paused=true;auto=false;
        render();saveSession();schedule();
    }
    private void beginAuto(boolean oneStep){
        if(!foreground||!sessionReady||turn()==null||auto)return;
        cancelDecisions();hold=false;awaitingResume=false;paused=false;auto=true;singleAutoStep=oneStep;
        if(hintDialog!=null)hintDialog.dismiss();
        usedAuto=true;
        render();saveSession();schedule();
    }

    boolean autoResourcePaused(){
        if(!auto||!LabApplication.resources.read().pauseAuto())return false;
        setAuto(false);
        String warning=tr("resource_pause","Авто приостановлено: перегрев или нехватка памяти. Продолжите после восстановления ресурсов.");
        detail.setText(warning);status.setText(tr("resource_pause_short","Авто приостановлено · нагрузка"));
        Toast.makeText(this,warning,Toast.LENGTH_LONG).show();return true;
    }

    private boolean atPosition(int generation,String key){
        return generation==epoch&&foreground&&sessionReady&&!awaitingResume&&!isDestroyed()&&!isFinishing()&&key.equals(decisionKey());
    }

    private void postAtPosition(int delay,Runnable action){
        int generation=epoch;String key=decisionKey();
        handler.postDelayed(()->{if(atPosition(generation,key)&&!paused)action.run();},delay);
    }

    private boolean settingsShowing(){return settingsDialog!=null&&settingsDialog.isShowing();}

    void schedule(){
        if(!foreground||!sessionReady||awaitingResume||model==null||isDestroyed()||isFinishing())return;
        if(!hold)handler.removeCallbacksAndMessages(null);
        if(settingsShowing()||(autoWarning!=null&&autoWarning.isShowing()))return;
        int equivalent=busy||paused?-1:equivalentManualCard();
        if(equivalent>=0){
            if(adviceWanted())detail.setText(SuitGlyph.text(tr("recommended","Рекомендуемый ход")+": "+cardName(equivalent)+"\n"+
                tr("equivalent_move_note","Допустимые карты равноценны по известным картам. Выбор равновероятный.")));
            postAtPosition(250,()->{
                if(auto||!autoEquivalent||busy||hold||settingsShowing())return;
                logSimpleAdvice("automatic-equivalent",equivalent,"Same-suit public rank equivalence; eligible="+
                    Long.toUnsignedString(model.optLong("legal"))+"; seeded uniform selection");
                append(equivalent);
            });
            return;
        }
        refreshAdvice();
        Turn step=turn();
        if(step==null||busy||paused||hold)return;
        if(auto){
            postAtPosition(singleAutoStep?0:autoStepDelay(),()->{
                if(!auto||busy||settingsShowing()||autoResourcePaused())return;
                if(currentAutoDecision())executeAutoDecision(autoDecision);
                else compute(next()==0?1:2);
            });
        }else if(next()!=0){
            postAtPosition(step==Turn.CARD?250:380,()->{if(!busy&&!settingsShowing())compute(2);});
        }else if(step==Turn.CARD&&autoForced&&forcedHumanMove()){
            postAtPosition(250,()->{if(!auto&&autoForced&&!settingsShowing())executeForcedHumanMove();});
        }
    }

    private boolean currentAutoDecision(){
        return auto&&autoDecision!=null&&next()==0&&autoDecision.turn==turn()&&autoDecisionKey.equals(decisionKey());
    }

    private void checkHumanDecision(Decision decision){
        if(next()!=0||decision.turn!=turn())throw new IllegalStateException("Decision no longer applies");
        boolean legal;
        switch(decision.turn){
            case CARD:
                legal=decision.choice>=0&&decision.choice<32&&(model.optLong("legal")&(1L<<decision.choice))!=0;
                break;
            case DISCARD:
                legal=Long.bitCount(decision.pair)==2&&(decision.pair&~model.optLong("own"))==0&&
                    (decision.pair&selected)==selected&&(!auctionMode()||allowed(decision.choice));
                break;
            case DECLARE:
                legal=decision.pair==discard&&allowed(decision.choice);
                break;
            default:
                legal=allowed(decision.choice);
        }
        if(!legal)throw new IllegalStateException("Illegal recommendation");
    }

    private void installAutoDecision(Decision decision){
        checkHumanDecision(decision);
        autoDecision=decision;autoDecisionKey=decisionKey();
        if(decision.turn==Turn.CARD)acceptCardAdvice(decision);
        else if(decision.turn==Turn.DISCARD||decision.turn==Turn.DECLARE){
            try{
                logAdvice(decision.turn==Turn.DISCARD?"auto-discard":"auto-declaration",new JSONObject()
                    .put("recommendedDiscard",decision.pair).put("recommendedBid",decision.choice)
                    .put("worlds",decision.evidence.getInt("worlds")).put("successes",decision.evidence.getInt("successes")));
            }catch(JSONException e){android.util.Log.e("PreferansLab","Pickup audit record failed",e);}
        }else logSimpleAdvice(decision.turn==Turn.BID?"auto-auction":"auto-whist",decision.choice,bidExplanation());
    }

    private String bidExplanation(){
        return tr("bid_heuristic","Предварительная эвристика по собственной руке; не оценка вероятности и не оптимальная стратегия.");
    }

    private void presentAutoDecision(){
        Decision d=autoDecision;
        String action,explanation;
        switch(d.turn){
            case BID:
            case WHIST:
                String choice=d.turn==Turn.WHIST?(d.choice==1?tr("whist","Вист"):tr("pass","Пас")):bidName(d.choice);
                action=tr("bid_recommended","Рекомендуемая заявка")+": "+choice;
                explanation=bidExplanation();break;
            case DISCARD:
            case DECLARE:
                action=d.turn==Turn.DISCARD?tr("recommended_discard","Рекомендуемый снос")+": "+names(d.pair).trim()
                    :tr("recommended_contract","Рекомендуемый контракт")+": "+bidName(d.choice);
                String contract=d.turn==Turn.DISCARD&&auctionMode()?tr("contract","Контракт")+": "+bidName(d.choice)+"\n":"";
                explanation=contract+tr("auto_pickup_successes","Выполнений контракта в выборке")+": "+
                    d.evidence.optInt("successes")+"/"+d.evidence.optInt("worlds")+". "+
                    tr("auto_pickup_explanation","Выбор по доле выполнений в возможных раскладах.");
                break;
            default:
                action=forcedHumanMove()?forcedMessage(d.choice):tr("recommended","Рекомендуемый ход")+": "+cardName(d.choice);
                detail.setText(SuitGlyph.text(autoAdviceMode==ADVICE_FULL?adviceText:action));return;
        }
        detail.setText(SuitGlyph.text(autoAdviceMode==ADVICE_FULL?action+"\n"+explanation:action));
    }

    private void executeAutoDecision(Decision decision){
        try{
            checkHumanDecision(decision);
            PositionInput input=new PositionInput(this);
            runDecision(2,new AtomicBoolean(),()->new DecisionResult(decision,input.read(0,decision)));
        }catch(Exception e){decisionFailed(e);}
    }

    void compute(int action){
        Turn step=turn();
        if(step==null||busy||hold||!foreground||awaitingResume||(action==1&&next()!=0)||autoResourcePaused())return;
        boolean autoplay=auto;
        if(action==1&&step==Turn.CARD&&forcedHumanMove()){
            if(autoplay){
                installAutoDecision(new Decision(step,Long.numberOfTrailingZeros(model.optLong("legal")),0,null));
                render();saveSession();schedule();
            }else if(forcedAdvice()){saveSession();schedule();}
            return;
        }
        try{
            PositionInput input=new PositionInput(this);
            PickupAdvisor.Request pickupInput=action==1&&(step==Turn.DISCARD||step==Turn.DECLARE)?pickup.request():null;
            AtomicBoolean cancel=new AtomicBoolean();
            runDecision(action,cancel,()->{
                Decision decision;
                if(pickupInput!=null){
                    JSONObject evidence=pickupInput.calculate(cancel);
                    if(cancel.get())return null;
                    decision=new Decision(step,evidence.getInt("recommendedBid"),evidence.getLong("recommendedDiscard"),evidence);
                }else{
                    JSONObject evidence=input.read(action,null);
                    decision=new Decision(step,evidence.getInt("recommendation"),0,evidence);
                }
                JSONObject nextModel=action==2&&!cancel.get()?input.read(0,decision):null;
                return new DecisionResult(decision,nextModel);
            });
        }catch(Exception e){decisionFailed(e);}
    }

    private void runDecision(int action,AtomicBoolean cancel,Callable<DecisionResult> calculate){
        int generation=epoch;
        String key=decisionKey();
        boolean autoplay=auto;
        decisionCancellation=cancel;
        busy=true;render();
        DecisionTrace trace=new DecisionTrace(++decisionNumber,action);lastDecision=trace;
        decisionWork=worker.submit(()->{
            DecisionResult result=null;Exception failure=null;
            try{
                if(cancel.get())return;
                trace.nativeStartedNanos=SystemClock.elapsedRealtimeNanos();
                result=calculate.call();
            }catch(Exception e){failure=e;}
            finally{trace.nativeFinishedNanos=SystemClock.elapsedRealtimeNanos();}
            DecisionResult response=result;
            Exception error=failure;
            runOnUiThread(()->{
                trace.callbacks++;
                if(cancel.get()||decisionCancellation!=cancel)return;
                decisionWork=null;decisionCancellation=null;busy=false;
                if(!atPosition(generation,key)||autoplay!=auto){render();schedule();return;}
                if(autoplay&&autoResourcePaused())return;
                try{
                    if(error!=null)throw error;
                    if(response==null)throw new IllegalStateException("Missing decision");
                    trace.accepted++;trace.recommendation=response.decision.choice;
                    if(response.nextModel!=null){
                        commitDecision(response.decision,response.nextModel);
                    }else{
                        if(autoplay)installAutoDecision(response.decision);
                        else acceptCardAdvice(response.decision);
                        render();saveSession();schedule();
                    }
                }catch(Exception e){decisionFailed(e);}
            });
        });
    }

    private void acceptCardAdvice(Decision decision){
        int card=decision.choice;
        JSONObject r=decision.evidence;
        if(r==null){
            rememberAdvice(card,forcedMessage(card)+"\n"+forcedExplanation());
            return;
        }
        int count=r.optInt("analysisCount",0);
        boolean exact=r.optBoolean("analysisExact",false);
        StringBuilder text=new StringBuilder(tr("recommended","Рекомендуемый ход")+": "+cardName(card)+"\n");
        if(count==1&&exact)text.append(tr("one_possible_world","Возможных раскладов: 1")).append(" · ").append(tr("exact_worlds","Все допустимые расклады (точный перебор)")).append("\n\n");
        else if(count>0)text.append(count).append(" · ").append(exact?tr("exact_worlds","Все допустимые расклады (точный перебор)"):tr("sampled_worlds","Случайная выборка раскладов")).append("\n\n");
        JSONArray estimates=r.optJSONArray("analysis");
        if(estimates==null)estimates=new JSONArray();
        if(raspas())text.append(tr("raspas_heuristic","Эвристика распасов, не точный расчёт.")).append('\n');
        for(int i=0;i<estimates.length();i++){
            JSONObject row=estimates.optJSONObject(i);
            text.append(cardName(row.optInt("card"))).append("  ·  ")
                .append(String.format(Locale.ROOT,"%.2f",row.optDouble("mean"))).append(" ").append(tr("expected","вз."));
            if(mode==5&&count>0)text.append(String.format(Locale.ROOT,"  ·  0: %.0f%%",100.0*row.optInt("zero")/count));
            text.append('\n');
        }
        if(count==1&&exact)text.append("\n").append(tr("known_world_note","Допустимый расклад единственный. Неопределённости в распределении карт нет; результат зависит от дальнейшей игры."));
        else if(count>0)text.append("\n").append(exact?tr("exact_estimate_note","Перебраны все допустимые расклады с равными весами; дальнейшая игра может отличаться от расчётной."):tr("estimate_note","Оценка по выборке возможных раскладов; дальнейшая игра может отличаться от расчётной."));
        rememberAdvice(card,text.toString());
        try{logAdvice("card-estimates",new JSONObject().put("recommendation",card).put("worlds",count).put("exact",exact).put("estimates",estimates));}
        catch(JSONException e){android.util.Log.e("PreferansLab","Card audit record failed",e);}
        if(!auto)usedHint=true;
        if(!competitive)LabStats.increment(this,openTraining()?"training/open/analyses":"training/closed/analyses");
    }

    private void decisionFailed(Exception e){
        cancelDecisions();auto=false;paused=true;hold=false;
        android.util.Log.e("PreferansLab","Table decision failed",e);
        render();detail.setText(e.toString());status.setText(tr("error","Ошибка")+": "+e.getMessage());saveSession();
    }
    void rewind(){
        if(competitive||path.isEmpty())return;
        usedReplay=true;cancelDecisions();paused=true;hold=false;auto=false;
        path.remove(path.size()-1);detail.setText(tr("hindsight","Повтор хода: ранее увиденные карты уже известны игроку."));load();
    }
    void replayCard(int card){
        if(competitive||busy||auto)return;
        LinkedHashSet<Integer> choices=branches.get(path.toString());
        if(choices==null||!choices.contains(card))return;
        cancelDecisions();paused=true;hold=false;usedReplay=true;append(card);
        if(!done()&&!adviceWanted())detail.setText(tr("hindsight","Повтор хода: ранее увиденные карты уже известны игроку."));
    }
    void forward(){
        if(competitive||busy||auto)return;
        LinkedHashSet<Integer> set=branches.get(path.toString());if(set==null||set.isEmpty())return;
        Integer[] a=set.toArray(new Integer[0]);
        if(a.length==1){replayCard(a[0]);return;}
        String[] labels=Arrays.stream(a).map(this::cardName).toArray(String[]::new);
        new AlertDialog.Builder(this).setTitle(tr("branches","Варианты")).setItems(labels,(d,i)->replayCard(a[i])).show();
    }
    void history(){StringBuilder s=new StringBuilder();if(auctionMode()&&!auction.isEmpty()){s.append(tr("auction","Торговля")).append(": ");for(int b:auction)s.append(bidName(b)).append(" · ");s.append("\n\n");}for(int i=0;i<path.size();i++){if(i%3==0)s.append(i/3+1).append(". ");s.append(cardName(path.get(i))).append(" ");if(i%3==2)s.append('\n');}new AlertDialog.Builder(this).setTitle(tr("history","История ходов")).setMessage(s.toString()).setPositiveButton(tr("close","Закрыть"),null).show();}
    AlertDialog settingsDialog;
    void settings(){
        if(busy||(settingsDialog!=null&&settingsDialog.isShowing()))return;
        LinearLayout l=vertical();l.setPadding(dp(14),dp(5),dp(14),dp(5));CheckBox grouping=new CheckBox(this);grouping.setText(tr("group","Группировать масти"));grouping.setChecked(grouped);l.addView(grouping);
        Spinner rank=new Spinner(this);rank.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{tr("descending","От туза к семёрке"),tr("ascending","От семёрки к тузу"),tr("dealt","Как сданы")}));rank.setSelection(rankMode);l.addView(rank);
        CheckBox colors=new CheckBox(this);colors.setText(tr("four","Четыре цвета мастей"));colors.setChecked(four);l.addView(colors);
        CheckBox expose=new CheckBox(this);expose.setText(tr("open_defence","Мизер: открытые карты вистующих"));expose.setChecked(open);expose.setEnabled(auctionMode()?phase()==0&&auction.isEmpty():mode<0);l.addView(expose);
        CheckBox forced=new CheckBox(this);
        forced.setText("Автоматически выполнять обязательные ходы");
        forced.setChecked(autoForced);l.addView(forced);
        CheckBox equivalent=new CheckBox(this);equivalent.setId(R.id.settings_equivalent);
        equivalent.setText(tr("auto_equivalent","Автоматически выбирать случайную карту из равноценных"));equivalent.setChecked(autoEquivalent);l.addView(equivalent);
        l.addView(label(tr("auto_advice","Подсказчик в режиме «Авто»"),13,0xff29384b));
        Spinner autoAdvice=new Spinner(this);autoAdvice.setId(R.id.settings_auto_advice);
        autoAdvice.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{
            tr("auto_advice_off","Не показывать"),tr("auto_advice_action","Показывать рекомендуемое действие"),
            tr("auto_advice_full","Показывать рекомендацию с обоснованием")}));
        autoAdvice.setSelection(autoAdviceMode);l.addView(autoAdvice);
        CheckBox showAutoWarning=new CheckBox(this);
        showAutoWarning.setText(tr("show_auto_warning","Показывать предупреждение перед режимом «Авто»"));
        showAutoWarning.setChecked(!getSharedPreferences("table",0).getBoolean(AUTO_ACK,false));
        l.addView(showAutoWarning);
        CheckBox reveal=new CheckBox(this);
        reveal.setText("Показывать расклад без виста (со следующей раздачи)");
        reveal.setChecked(getSharedPreferences("table",0).getBoolean("reveal_unplayed_"+profile,false));
        reveal.setVisibility(competitive?View.VISIBLE:View.GONE);l.addView(reveal);

        ArrayList<String> permutations=new ArrayList<>();ArrayList<String> ids=new ArrayList<>();for(int a=0;a<4;a++)for(int b=0;b<4;b++)for(int c=0;c<4;c++)for(int d=0;d<4;d++)if(a!=b&&a!=c&&a!=d&&b!=c&&b!=d&&c!=d){permutations.add(suits[a]+" "+suits[b]+" "+suits[c]+" "+suits[d]);ids.add(""+a+b+c+d);}
        Spinner suit=new Spinner(this);suit.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,permutations));suit.setSelection(ids.indexOf(""+order[0]+order[1]+order[2]+order[3]));l.addView(suit);
        l.addView(label(tr("analysis_depth","Глубина анализа"),14,0xff29384b));
        Spinner budget=new Spinner(this,Spinner.MODE_DIALOG);budget.setId(R.id.settings_budget);budget.setPrompt(tr("analysis_depth","Глубина анализа"));
        budget.setContentDescription(tr("analysis_depth","Глубина анализа"));
        budget.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,AnalysisBudget.labels(true)));
        budget.setSelection(AnalysisBudget.index(samples));l.addView(budget);
        TextView budgetExplanation=label(AnalysisBudget.explanation(AnalysisBudget.index(samples),true,false),12,0xff52647a);
        l.addView(budgetExplanation);
        budget.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            public void onNothingSelected(AdapterView<?> parent){}
            public void onItemSelected(AdapterView<?> parent,View view,int pos,long id){
                budgetExplanation.setText(AnalysisBudget.explanation(pos,true,false));
            }
        });
        l.addView(label(tr("analysis_depth_note","Для выборочного анализа ходов; в небольших позициях возможен полный перебор. Торговля и распасовка пока используют отдельные алгоритмы."),12,0xff52647a));
        l.addView(label(tr("trick_delay","Пауза после взятки"),13,0xff29384b));Spinner delay=new Spinner(this);delay.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{tr("speed_fast","Быстро · 350 мс"),tr("speed_normal","Обычно · 850 мс"),tr("speed_slow","Медленно · 1500 мс")}));delay.setSelection(trickDelay==350?0:trickDelay==1500?2:1);l.addView(delay);
        l.addView(label(tr("auto_speed","Скорость автоматической игры"),13,0xff29384b));
        Spinner speed=new Spinner(this,Spinner.MODE_DIALOG);speed.setId(R.id.settings_speed);speed.setPrompt(tr("auto_speed","Скорость автоматической игры"));speed.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{tr("auto_fast","Быстро"),tr("auto_normal","Обычно"),tr("auto_slow","Медленно")}));speed.setSelection(autoSpeed);l.addView(speed);
        CheckBox useCustomTiming=new CheckBox(this);
        useCustomTiming.setText(tr("auto_custom_delay","Задать интервал авто"));
        useCustomTiming.setChecked(customAutoDelay!=0);l.addView(useCustomTiming);
        TextView interval=label("",14,0xff29384b);l.addView(interval);
        SeekBar customTiming=new SeekBar(this);
        customTiming.setContentDescription(tr("auto_custom_delay","Задать интервал авто"));
        customTiming.setMax((MAX_AUTO_DELAY-MIN_AUTO_DELAY)/500);
        customTiming.setProgress(Math.round((autoStepDelay()-MIN_AUTO_DELAY)/500f));l.addView(customTiming);
        Runnable showTiming=()->{
            int visibility=useCustomTiming.isChecked()?View.VISIBLE:View.GONE;
            interval.setVisibility(visibility);customTiming.setVisibility(visibility);
            interval.setText(String.format(Locale.getDefault(),"%.1f %s",0.5+customTiming.getProgress()*0.5,tr("seconds_abbr","с")));
        };
        useCustomTiming.setOnCheckedChangeListener((view,checked)->showTiming.run());
        customTiming.setOnSeekBarChangeListener(new SeekBar.OnSeekBarChangeListener(){
            public void onProgressChanged(SeekBar bar,int progress,boolean user){showTiming.run();}
            public void onStartTrackingTouch(SeekBar bar){}
            public void onStopTrackingTouch(SeekBar bar){}
        });
        showTiming.run();
        l.addView(label(tr("table_skin","Оформление стола"),13,0xff29384b));Spinner surface=new Spinner(this,Spinner.MODE_DIALOG);surface.setId(R.id.settings_surface);surface.setPrompt(tr("table_skin","Оформление стола"));surface.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{tr("green","Зелёный"),tr("blue","Синий"),tr("wine","Бордовый")}));int[] palette={0xff164936,0xff22465f,0xff633641};surface.setSelection(felt==palette[1]?1:felt==palette[2]?2:0);l.addView(surface);
        TextView buildIdentity=label("Preferans Lab "+BuildConfig.VERSION_NAME+"\nRevision: "+BuildConfig.SOURCE_REVISION,12,0xff52647a);
        buildIdentity.setId(R.id.settings_build_identity);buildIdentity.setTextIsSelectable(true);l.addView(buildIdentity);
        ScrollView scroll=new ScrollView(this);scroll.setId(R.id.settings_scroll);scroll.addView(l);
        AlertDialog dialog=new AlertDialog.Builder(this).setTitle(tr("settings","Настройки")).setView(scroll).setPositiveButton(tr("save","Сохранить"),(d,w)->{
            int previousTrickDelay=autoTrickDelay();
            grouped=grouping.isChecked();rankMode=rank.getSelectedItemPosition();four=colors.isChecked();open=expose.isChecked();String id=ids.get(suit.getSelectedItemPosition());for(int i=0;i<4;i++)order[i]=id.charAt(i)-'0';samples=AnalysisBudget.count(budget.getSelectedItemPosition());felt=palette[surface.getSelectedItemPosition()];trickDelay=new int[]{350,850,1500}[delay.getSelectedItemPosition()];autoSpeed=speed.getSelectedItemPosition();
            customAutoDelay=useCustomTiming.isChecked()?MIN_AUTO_DELAY+500*customTiming.getProgress():0;
            getSharedPreferences("table",0).edit().putBoolean("grouped",grouped).putInt("rankMode",rankMode).putBoolean("four",four).putBoolean("open",open).putString("suits",id).putInt("samples",samples).putInt("felt",felt).putInt("trickDelay",trickDelay).putInt("auto_speed",autoSpeed).putInt("auto_delay_ms",customAutoDelay).apply();
            autoAdviceMode=autoAdvice.getSelectedItemPosition();autoForced=forced.isChecked();autoEquivalent=equivalent.isChecked();
            getSharedPreferences("table",0).edit().putInt(AUTO_ADVICE_MODE,autoAdviceMode)
                .putBoolean("auto_forced",autoForced).putBoolean("auto_equivalent",autoEquivalent)
                .putBoolean(AUTO_ACK,!showAutoWarning.isChecked()).apply();
            if(competitive)getSharedPreferences("table",0).edit().putBoolean("reveal_unplayed_"+profile,reveal.isChecked()).apply();
            android.util.Log.i("PreferansLab","Table settings saved: samples="+samples+", autoSpeed="+autoSpeed+", felt="+Integer.toHexString(felt));
            load();
            if(auto&&hold&&previousTrickDelay!=autoTrickDelay())scheduleTrickPause();
        }).setNegativeButton(tr("cancel","Отмена"),null).create();
        settingsDialog=dialog;
        dialog.setOnDismissListener(d->{if(settingsDialog==dialog)settingsDialog=null;schedule();});
        dialog.show();
    }
    @Override protected void onResume(){
        super.onResume();foreground=true;
        // The other mode may have changed shared appearance or speed settings.
        android.content.SharedPreferences prefs=getSharedPreferences("table",0);
        readCardAppearance(prefs);
        autoForced=prefs.getBoolean("auto_forced",true);
        autoEquivalent=prefs.getBoolean("auto_equivalent",false);
        readAutoAdvicePreference(prefs);
        samples=prefs.getInt("samples",samples);felt=prefs.getInt("felt",felt);readAutoTiming(prefs);
        trickDelay=prefs.getInt("trickDelay",trickDelay);pinAnalysis=prefs.getBoolean("pin_analysis",false);
        if(side!=null)updateAnalysisPanel();
        if(sessionReady&&model!=null)render();schedule();
    }
    @Override protected void onPause(){foreground=false;if(autoWarning!=null)autoWarning.dismiss();cancelDecisions();paused|=auto;auto=false;hold=false;saveSession();super.onPause();}
    @Override protected void onDestroy(){foreground=false;cancelDecisions();pickup.destroy();if(contractDialog!=null){contractDialog.dismiss();contractDialog=null;}if(hintDialog!=null){hintDialog.dismiss();hintDialog=null;}if(settingsDialog!=null){settingsDialog.dismiss();settingsDialog=null;}worker.shutdownNow();super.onDestroy();}
    void paintCard(Canvas c,RectF r,int card,boolean enabled,boolean chosen){
        Paint p=new Paint(3);p.setColor(card<0?0xff253b5b:IVORY);c.drawRoundRect(r,dp(5),dp(5),p);p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(dp(chosen?3:1));p.setColor(chosen?GOLD:card<0?GOLD:0xff9d927f);c.drawRoundRect(r,dp(5),dp(5),p);p.setStyle(Paint.Style.FILL);
        if(card<0){p.setColor(0xff8292ad);p.setStrokeWidth(dp(1));for(int i=1;i<4;i++)c.drawLine(r.left+r.width()*i/4,r.top+dp(4),r.right-r.width()*i/4,r.bottom-dp(4),p);return;}
        p.setColor(ink(card));p.setTypeface(Typeface.create("serif",Typeface.BOLD));p.setTextAlign(Paint.Align.CENTER);p.setTextSize(r.width()*.39f);c.drawText(ranks[card%8],r.centerX(),r.top+r.height()*.28f,p);SuitGlyph.draw(c,card/8,new RectF(r.left+r.width()*.12f,r.top+r.height()*.34f,r.right-r.width()*.12f,r.top+r.height()*.88f),ink(card));
        if(!enabled){p.setColor(0x550c1724);c.drawRoundRect(r,dp(5),dp(5),p);}
    }
    final class CardButton extends View {
        final int card;boolean selectedCard,active;
        CardButton(int c,boolean s,boolean a){super(TableActivity.this);card=c;selectedCard=s;active=a;setFocusable(true);setClickable(true);}
        void update(boolean s,boolean a){selectedCard=s;active=a;setEnabled(a);setSelected(s);invalidate();}
        @Override public CharSequence getAccessibilityClassName(){return Button.class.getName();}
        @Override protected void onDraw(Canvas c){super.onDraw(c);if(getWidth()<=dp(2)||getHeight()<=dp(8))return;float inset=selectedCard?dp(1):dp(4);paintCard(c,new RectF(dp(1),inset,getWidth()-dp(1),getHeight()-inset),card,active||!playing(),selectedCard);
            if((pickup.highlight&(1L<<card))!=0){
                Paint marker=new Paint(Paint.ANTI_ALIAS_FLAG);marker.setColor(0xffed9b32);marker.setStyle(Paint.Style.STROKE);
                marker.setStrokeWidth(dp(2));marker.setPathEffect(new DashPathEffect(new float[]{dp(4),dp(2)},0));
                c.drawRoundRect(new RectF(dp(3),inset+dp(2),getWidth()-dp(3),getHeight()-inset-dp(2)),dp(4),dp(4),marker);
            }
        }
    }
    final class Board extends View {
        Paint p=new Paint(3);Board(){super(TableActivity.this);}
        void text(Canvas c,String s,float x,float y,float size,int color){p.setColor(color);p.setTypeface(Typeface.create("sans-serif",Typeface.NORMAL));p.setTextSize(size);p.setTextAlign(Paint.Align.CENTER);c.drawText(s,x,y,p);}
        // Position labels are tied to the original first hand, not trick
        // leader. Reserve separate lines with measured glyph bounds.
        float labelSize(float h){return Math.min(dp(13)*getResources().getConfiguration().fontScale,h*.073f);}
        float labelLine(float h){return labelSize(h)*1.30f;}
        float opponentCardsTop(float h){return dp(7)+2*labelLine(h)+dp(3);}
        float opponentCardsHeight(float h){return Math.min(dp(39),h*.20f);}
        float trickTop(float h){return opponentCardsTop(h)+opponentCardsHeight(h)+dp(4);}
        float trickBottom(float h){return Math.max(trickTop(h)+1,h-dp(8)-2*labelLine(h)-dp(4));}
        final RectF[] nameBounds={new RectF(),new RectF(),new RectF()};
        final RectF[] positionBounds={new RectF(),new RectF(),new RectF()};
        final String[] drawnPositions=new String[3];
        void fittedLine(Canvas c,String s,float x,float y,float maxWidth,float line,float size,int color,RectF bounds){
            p.setTypeface(Typeface.create("sans-serif",Typeface.NORMAL));p.setTextSize(size);
            float measured=p.measureText(s);
            if(measured>maxWidth){size*=maxWidth/measured;p.setTextSize(size);}
            Paint.FontMetrics fm=p.getFontMetrics();
            float baseline=y+(line-fm.descent-fm.ascent)/2;
            float half=p.measureText(s)/2;
            bounds.set(x-half,baseline+fm.ascent,x+half,baseline+fm.descent);
            text(c,s,x,baseline,size,color);
        }
        void playerLines(Canvas c,int seat,String name,float x,float y,float maxWidth,float h,int color){
            float line=labelLine(h),size=labelSize(h);
            fittedLine(c,name,x,y,maxWidth,line,size,color,nameBounds[seat]);
            String role=handPositionLabel(seat);drawnPositions[seat]=role;
            fittedLine(c,role,x,y+line,maxWidth,line,size,GOLD,positionBounds[seat]);
        }
        // Only use the public view model; never reconstruct a hidden talon.
        int[] talonCards(){
            if(model==null)return new int[0];
            if(playing()){
                int card=model.optInt("talonCard",-1);
                return raspas()&&card>=0&&card<32?new int[]{card}:new int[0];
            }
            long shown=phase()==0?0:model.optLong("talon");
            int[] cards={-1,-1};
            int n=0;
            for(int i=0;i<32&&n<cards.length;i++)if((shown&(1L<<i))!=0)cards[n++]=i;
            return cards;
        }
        RectF[] talonBounds(int count,float w,float top,float bottom){
            if(count==0)return new RectF[0];
            // Raspas indicator sits beside the trick, not on top of it.
            float space=Math.max(0,bottom-top);
            float maxWidth=count==1?Math.min(dp(45),w*.14f):Math.min(dp(56),w*.24f);
            float labelSpace=Math.min(dp(20),space*.28f);
            float width=Math.min(maxWidth,Math.max(0,space-labelSpace-dp(4))/1.35f);
            float height=width*1.35f,gap=dp(4);
            float center=count==1?w*.095f:w*.5f;
            float x=center-(count*width+(count-1)*gap)/2;
            float y=top+(space-labelSpace-height)/2;
            RectF[] out=new RectF[count];
            for(int i=0;i<count;i++)out[i]=new RectF(x+i*(width+gap),y,x+i*(width+gap)+width,y+height);
            return out;
        }
        void drawTalon(Canvas c,float w,float top,float bottom){
            int[] cards=talonCards();
            if(cards.length==0)return;
            RectF[] bounds=talonBounds(cards.length,w,top,bottom);
            if(bounds[0].width()<=0)return;
            for(int i=0;i<cards.length;i++)paintCard(c,bounds[i],cards[i],true,false);
            float available=cards.length==1?w*.16f:w*.5f;
            String label=tr("talon","Прикуп");
            float size=Math.min(dp(13),Math.max(1,bottom-bounds[0].bottom-dp(3)));
            p.setTypeface(Typeface.create("sans-serif",Typeface.NORMAL));p.setTextSize(size);
            float measured=p.measureText(label);
            if(measured>available)size*=available/measured;
            text(c,label,(bounds[0].left+bounds[bounds.length-1].right)/2,bounds[0].bottom+size+dp(1),size,GOLD);
        }
        @Override protected void onDraw(Canvas c){
            float w=getWidth(),h=getHeight();if(w<1||h<1||model==null)return;
            p.setShader(new RadialGradient(w/2,h/2,Math.max(w,h)*.63f,new int[]{felt,Color.rgb((felt>>16&255)*2/3,(felt>>8&255)*2/3,(felt&255)*2/3)},null,Shader.TileMode.CLAMP));
            c.drawRoundRect(new RectF(dp(2),dp(2),w-dp(2),h-dp(2)),dp(22),dp(22),p);p.setShader(null);p.setStyle(Paint.Style.STROKE);p.setStrokeWidth(dp(1));p.setColor(0xffb2915b);c.drawRoundRect(new RectF(dp(6),dp(6),w-dp(6),h-dp(6)),dp(19),dp(19),p);p.setStyle(Paint.Style.FILL);
            JSONArray remain=model.optJSONArray("remaining"),hands=model.optJSONArray("hands"),tricks=model.optJSONArray("tricks");
            for(int i=1;i<3;i++){float x=w*(i==1?.25f:.75f);int n=remain==null?10:remain.optInt(i);int won=tricks==null?0:tricks.optInt(i);
                String role=auctionMode()&&declarer()==i&&phase()!=0?" · "+tr("declarer_short","Играет"):auctionMode()&&phase()>=2&&(model.optInt("whistMask")&(1<<i))!=0?" · "+tr("whist","Вист"):"";
                if(auctionMode()&&phase()==0){JSONArray calls=model.optJSONArray("calls");role=" · "+bidName(calls==null?-2:calls.optInt(i,-2));}
                String name=boardPlayer(i)+role+"  ·  "+won;
                playerLines(c,i,name,x,dp(7),w*.46f,h,next()==i&&!done()?GOLD:IVORY);
                float cw=Math.min(dp(25),w*.045f),ch=opponentCardsHeight(h),step=cw*(hands!=null&&!hands.isNull(i)?.86f:.57f),xx=x-(n==0?0:(cw+(n-1)*step)/2);
                ArrayList<Integer> visible=hands!=null&&!hands.isNull(i)?sorted(hands.optLong(i),null):null;
                for(int j=0;j<n;j++)paintCard(c,new RectF(xx+j*step,opponentCardsTop(h),xx+j*step+cw,opponentCardsTop(h)+ch),visible==null?-1:visible.get(j),true,false);
            }
            JSONArray table=model.optJSONArray("table");int lead=model.optInt("leader",leader);
            if(playing()&&(hold||done())&&model.optJSONArray("last")!=null){table=model.optJSONArray("last");lead=model.optInt("lastLeader",leader);}
            // Reserve the opponent-card strip and bottom player label before
            // sizing the current trick; no overlap on short landscape screens.
            float top=trickTop(h);
            float bottom=trickBottom(h);
            float ch=Math.min(dp(69),Math.max(1,bottom-top));
            float cw=Math.min(ch/1.35f,w*.18f);ch=cw*1.35f;
            float mid=(top+bottom)/2,stagger=Math.min(dp(12),Math.max(0,(bottom-top-ch)/2));
            if(table!=null)for(int j=0;j<table.length();j++){int s=(lead+j)%3;float x=w*(s==0?.50f:s==1?.28f:.72f);float y=mid+(s==0?stagger:-stagger);paintCard(c,new RectF(x-cw/2,y-ch/2,x+cw/2,y+ch/2),table.optInt(j),true,false);}
            drawTalon(c,w,top,bottom);
            if(playing()&&(table==null||table.length()==0))text(c,tr("trick","Взятка")+" "+Math.min(10,path.size()/3+1)+" / 10",w/2,h*.55f,dp(15),MUTED);
            // Trick winner appears in status, not over the lower name lines.
            String ownRole=auctionMode()&&declarer()==0&&phase()!=0?" · "+tr("declarer_short","Играет"):
                auctionMode()&&phase()>=2&&(model.optInt("whistMask")&1)!=0?" · "+tr("whist","Вист"):"";
            if(auctionMode()&&phase()==0){JSONArray calls=model.optJSONArray("calls");ownRole=" · "+bidName(calls==null?-2:calls.optInt(0,-2));}
            playerLines(c,0,boardPlayer(0)+ownRole+"  ·  "+(tricks==null?0:tricks.optInt(0))+" "+tr("tricks","взяток"),w/2,h-dp(8)-2*labelLine(h),w*.94f,h,turn()!=null&&next()==0?GOLD:IVORY);
        }
    }
}
