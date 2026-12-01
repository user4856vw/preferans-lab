package org.preferanslab;

import android.app.Activity;
import android.os.Bundle;
import android.widget.*;
import android.view.View;
import org.json.*;
import java.util.*;
import java.security.SecureRandom;

public final class TrainingActivity extends Activity {
    static {System.loadLibrary("preferans_jni");}
    private static native String position(long seed,long analysisSeed,int cards,int trump,boolean misere,int viewer,boolean open,int[] path,int samples,int action);
    static String card(int c){return new String[]{"A","K","Q","J","10","9","8","7"}[c%8]+new String[]{"♠","♥","♦","♣"}[c/8];}
    static String hand(long h){StringBuilder s=new StringBuilder();for(int c=0;c<32;c++)if((h&(1L<<c))!=0)s.append(card(c)).append("  ");return s.toString();}
    private static final class Node {
        final Node parent;final int card;final LinkedHashMap<Integer,Node> children=new LinkedHashMap<>();
        boolean counted;Node(Node p,int c){parent=p;card=c;}
        int[] path(){ArrayList<Integer> a=new ArrayList<>();for(Node n=this;n.parent!=null;n=n.parent)a.add(n.card);Collections.reverse(a);return a.stream().mapToInt(Integer::intValue).toArray();}
    }
    private Node node;private long seed,analysisSeed;private int cards,mode,viewer,samples;private boolean open,busy,automatic;private int autoDeals,autoLimit;private boolean autoExperiment;private Button autoToggle;private EditText limitInput;
    private LinearLayout area;private TextView msg;private Button start;private final SecureRandom random=new SecureRandom();
    private void count(String k){LabStats.increment(this,(autoExperiment?"auto/":open?"training/open/":"training/closed/")+k);}
    private Button button(LinearLayout l,String text,View.OnClickListener action){Button b=new Button(this);b.setText(text);b.setOnClickListener(action);l.addView(b);return b;}
    private Spinner choices(LinearLayout l,String[] labels,int selected){Spinner s=new Spinner(this);s.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,labels));s.setSelection(selected);l.addView(s);return s;}
    private void append(int c){Node parent=node;node=parent.children.computeIfAbsent(c,k->new Node(parent,k));count("moves");render();}
    private JSONObject read(int action,int[] path)throws Exception{return new JSONObject(position(seed,analysisSeed,cards,Math.min(mode,4),mode==5,viewer,open,path,samples,action));}
    @Override public void onCreate(Bundle b){
        super.onCreate(b);ScrollView sc=new ScrollView(this);LinearLayout l=new LinearLayout(this);l.setOrientation(1);l.setPadding(24,36,24,24);sc.addView(l);setContentView(sc);
        TextView title=new TextView(this);title.setText("Training · replay and variations");title.setTextSize(22);l.addView(title);
        Spinner visibility=choices(l,new String[]{"Closed cards · normal training","Open cards · double dummy"},0);
        Spinner seat=choices(l,new String[]{"Play declarer (seat 1)","Play defender (seat 2)","Play defender (seat 3)"},0);
        EditText seedInput=new EditText(this);seedInput.setSingleLine();seedInput.setInputType(2);seedInput.setText("2026");seedInput.setHint("Open-card seed only");l.addView(seedInput);
        Spinner countInput=choices(l,new String[]{"1 card","2 cards","3 cards","4 cards","5 cards","6 cards","7 cards","8 cards","9 cards","10 cards"},9);
        Spinner contract=choices(l,new String[]{"Spades","Hearts","Diamonds","Clubs","No trump","Misère"},5);
        TextView budgetTitle=new TextView(this);budgetTitle.setText("Analysis depth");budgetTitle.setTextSize(16);l.addView(budgetTitle);
        Spinner sampling=choices(l,AnalysisBudget.labels(false),AnalysisBudget.DEFAULT_INDEX);sampling.setContentDescription("Analysis depth");
        TextView budgetExplanation=new TextView(this);budgetExplanation.setText(AnalysisBudget.explanation(AnalysisBudget.DEFAULT_INDEX,false,false));l.addView(budgetExplanation);
        sampling.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            public void onNothingSelected(AdapterView<?> p){}
            public void onItemSelected(AdapterView<?> p,View v,int pos,long id){budgetExplanation.setText(AnalysisBudget.explanation(pos,false,visibility.getSelectedItemPosition()==1));}
        });
        visibility.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            public void onNothingSelected(AdapterView<?> p){}
            public void onItemSelected(AdapterView<?> p,View v,int pos,long id){
                seedInput.setEnabled(pos==1);seat.setEnabled(pos==0);sampling.setEnabled(pos==0);
                budgetExplanation.setText(AnalysisBudget.explanation(sampling.getSelectedItemPosition(),false,pos==1));
            }
        });
        start=button(l,"New training deal",v->{if(busy)return;try{
            boolean isOpen=visibility.getSelectedItemPosition()==1;
            long newSeed=isOpen?Long.parseLong(seedInput.getText().toString()):random.nextLong();
            open=isOpen;seed=newSeed;analysisSeed=random.nextLong();viewer=seat.getSelectedItemPosition();
            cards=countInput.getSelectedItemPosition()+1;mode=contract.getSelectedItemPosition();samples=AnalysisBudget.count(sampling.getSelectedItemPosition());
            automatic=false;autoExperiment=false;autoDeals=0;getWindow().clearFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);node=new Node(null,-1);count("sessions");render();
        }catch(Exception e){msg.setText(e.getMessage());}});
        limitInput=new EditText(this);limitInput.setInputType(2);limitInput.setText("10");limitInput.setHint("Auto deals");l.addView(limitInput);
        autoToggle=button(l,"Auto / Stop",v->{if(automatic){automatic=false;getWindow().clearFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);if(!busy)render();return;}
            if(busy||node==null||open)return;
            try{autoLimit=Integer.parseInt(limitInput.getText().toString());if(autoLimit<1||autoLimit>10000)throw new IllegalArgumentException("Auto deals: 1–10000");
            autoExperiment=true;autoDeals=0;seed=random.nextLong();analysisSeed=random.nextLong();node=new Node(null,-1);automatic=true;count("sessions");
            getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);render();
            }catch(Exception e){msg.setText(e.getMessage());}});
        msg=new TextView(this);l.addView(msg);area=new LinearLayout(this);area.setOrientation(1);l.addView(area);
        if(getIntent().getBooleanExtra("auto",false))start.performClick();
    }
    private void render(){
        area.removeAllViews();msg.setText("");
        try{
            JSONObject p=read(0,node.path());JSONArray hands=p.getJSONArray("hands"),table=p.getJSONArray("table"),remaining=p.getJSONArray("remaining");
            TextView t=new TextView(this);StringBuilder s=new StringBuilder(open?"OPEN CARDS · perfect information\n":"CLOSED CARDS · only legitimate information\n");
            s.append("Declarer: seat 1 · tricks: ").append(p.getInt("taken")).append("\nNext: seat ").append(p.getInt("next")+1).append('\n');
            for(int i=0;i<3;i++){s.append("Seat ").append(i+1).append(": ");if(hands.isNull(i))s.append(remaining.getInt(i)).append(" concealed");else s.append(hand(hands.getLong(i)));s.append('\n');}
            s.append("Known out-of-play: ").append(hand(p.getLong("knownDead"))).append("\nTable: ");for(int i=0;i<table.length();i++)s.append(card(table.getInt(i))).append(' ');
            s.append("\nLine: ");for(int c:node.path())s.append(card(c)).append(' ');t.setText(s);t.setTextIsSelectable(true);area.addView(t);
            Button undo=button(area,"Back one card",v->{if(!busy&&node.parent!=null){node=node.parent;count("rewinds");render();}});undo.setEnabled(node.parent!=null&&!automatic);
            if(!automatic&&!node.children.isEmpty()){
                TextView branches=new TextView(this);branches.setText("Previously explored continuations (hindsight)");area.addView(branches);
                for(Node child:node.children.values())button(area,"Replay "+card(child.card),v->{if(!busy){node=child;render();}});
            }
            if(p.getBoolean("finished")){if(!node.counted){node.counted=true;count("completed variations");if(autoExperiment&&automatic){LabStats.completed(this,mode,p.getInt("taken"));autoDeals++;}}if(automatic&&autoDeals<autoLimit){Node done=node;area.post(()->{if(!automatic||isDestroyed()||node!=done)return;seed=random.nextLong();analysisSeed=random.nextLong();node=new Node(null,-1);count("sessions");render();});}else if(automatic){automatic=false;getWindow().clearFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);msg.setText("Auto completed: "+autoDeals);}return;}
            if(automatic){msg.setText("Auto: "+autoDeals+"/"+autoLimit);Node current=node;area.post(()->{if(automatic&&!isDestroyed()&&node==current)calculate(3);});return;}
            if(!open&&p.getInt("next")!=viewer){button(area,"Play next opponent card",v->calculate(2));return;}
            long legal=p.getLong("legal");
            button(area,open?"Evaluate legal cards · exact double dummy":"Evaluate legal cards · sampled concealed hands",v->calculate(1));
            HorizontalScrollView strip=new HorizontalScrollView(this);LinearLayout row=new LinearLayout(this);strip.addView(row);area.addView(strip);
            for(int c=0;c<32;c++)if((legal&(1L<<c))!=0){final int x=c;Button b=button(row,card(x),v->{if(!busy)append(x);});b.setTextSize(22);b.setText(SuitGlyph.text(card(x)));b.setTextColor(SuitGlyph.ink(c/8,getSharedPreferences("table",0).getBoolean("four",true)));b.setBackgroundColor(0xfffaf7ed);LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams((int)(64*getResources().getDisplayMetrics().density),(int)(88*getResources().getDisplayMetrics().density));lp.setMargins(4,4,4,4);b.setLayoutParams(lp);}
        }catch(Exception e){msg.setText(e.toString());}
    }
    @Override protected void onDestroy(){automatic=false;super.onDestroy();}
    private void calculate(int action){
        if(busy)return;
        if(action==3&&automatic&&LabApplication.resources.read().pauseAuto()){
            automatic=false;getWindow().clearFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);render();msg.setText("Auto stopped: thermal or memory pressure. Restart after resources recover.");return;
        }
        busy=true;start.setEnabled(false);for(int i=0;i<area.getChildCount();i++)area.getChildAt(i).setEnabled(false);
        Node target=node;int[] path=node.path();msg.setText("Calculating…");
        new Thread(()->{
            String result="";Integer move=null;
            try{
                JSONObject p=read(action,path);
                if(action==2||action==3){move=p.getInt("botCard");}
                else{
                    JSONArray a=p.getJSONArray("analysis");StringBuilder s=new StringBuilder(open?"Exact total declarer tricks:\n":"Sampled double-dummy continuation estimates; not guaranteed outcomes.\n");
                    if(!open&&p.optInt("recommended",-1)>=0)s.append("Recommended / Подсказчик: ").append(card(p.getInt("recommended"))).append("\n");
                    for(int i=0;i<a.length();i++){JSONObject x=a.getJSONObject(i);s.append(card(x.getInt("card"))).append(": ").append(String.format(Locale.ROOT,"%.2f",x.getDouble("mean"))).append(" total tricks");
                        if(!open){s.append(String.format(Locale.ROOT," · votes %d/%d",x.getInt("votes"),samples));if(mode==5)s.append(String.format(Locale.ROOT," · zero %.1f%%",100.0*x.getInt("zero")/samples));}s.append('\n');}
                    result=s.toString();
                }
            }catch(Exception e){result=e.toString();}
            final String output=result;final Integer bot=move;runOnUiThread(()->{
                if(isDestroyed())return;busy=false;start.setEnabled(true);
                if(node!=target)return;
                if(action==3&&!automatic){render();return;}
                if(bot!=null){append(bot);return;}
                if(action==3){automatic=false;getWindow().clearFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);}render();if(action==1)count("analyses");msg.setText(output);
            });
        },"training-analysis").start();
    }
}
