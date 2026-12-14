package org.preferanslab;

import android.app.Activity;
import android.os.Bundle;
import android.view.View;
import android.view.WindowManager;
import android.widget.*;
import android.text.InputType;

public final class MainActivity extends Activity {
    static { System.loadLibrary("preferans_jni"); }
    private static native String runBenchmark(int deals,int samples,int cards,long seed,int trump,boolean misere);
    private EditText field(LinearLayout layout,String label,String initial){
        TextView t=new TextView(this);t.setText(label);layout.addView(t);
        EditText e=new EditText(this);e.setInputType(InputType.TYPE_CLASS_NUMBER);e.setText(initial);layout.addView(e);return e;
    }
    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        ScrollView scroll=new ScrollView(this);LinearLayout l=new LinearLayout(this);l.setOrientation(LinearLayout.VERTICAL);
        int pad=(int)(20*getResources().getDisplayMetrics().density);l.setPadding(pad,pad*2,pad,pad);scroll.addView(l);setContentView(scroll);
        TextView title=new TextView(this);title.setText("Preferans Lab — playable research 0.2");title.setTextSize(24);l.addView(title);
        Button table=new Button(this);table.setText("Учебный стол");l.addView(table);
        table.setOnClickListener(v->startActivity(new android.content.Intent(this,TrainingSetupActivity.class)));
        Button train=new Button(this);train.setText("Play / Training · Игра / тренировка");l.addView(train);train.setOnClickListener(v->startActivity(new android.content.Intent(this,TrainingActivity.class)));
        Button auto=new Button(this);auto.setText("Auto / Авто");l.addView(auto);auto.setOnClickListener(v->startActivity(new android.content.Intent(this,TrainingActivity.class).putExtra("auto",true)));
        Button stats=new Button(this);stats.setText("Personal statistics");l.addView(stats);stats.setOnClickListener(v->new android.app.AlertDialog.Builder(this).setTitle("Personal statistics").setMessage(LabStats.report(this)).setPositiveButton("Close",null).show());
        TextView intro=new TextView(this);intro.setText("Paired card-play experiment: expected tricks vs optimal-move voting. Synthetic endgames, not a full Preferans game.");l.addView(intro);
        EditText deals=field(l,"Deals","10"),samples=field(l,"Samples per move","8"),cards=field(l,"Cards per player (1–10)","3"),seed=field(l,"Random seed","2026");
        Spinner contract=new Spinner(this);contract.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{"Spades","Hearts","Diamonds","Clubs","No trump","Misère"}));contract.setSelection(4);l.addView(contract);
        Button run=new Button(this);run.setText("Run paired benchmark");l.addView(run);
        TextView result=new TextView(this);result.setTextIsSelectable(true);l.addView(result);
        Button copy=new Button(this);copy.setText("Copy JSON result");copy.setEnabled(false);l.addView(copy);
        copy.setOnClickListener(v->{android.content.ClipboardManager c=(android.content.ClipboardManager)getSystemService(CLIPBOARD_SERVICE);c.setPrimaryClip(android.content.ClipData.newPlainText("Preferans benchmark",result.getText()));});
        run.setOnClickListener(v->{
            try{
                int d=Integer.parseInt(deals.getText().toString()),n=Integer.parseInt(samples.getText().toString()),k=Integer.parseInt(cards.getText().toString());long s=Long.parseLong(seed.getText().toString());int mode=contract.getSelectedItemPosition();
                // UI safety limits, not strategic parameters; headless CLI exposes unrestricted counts.
                if(d<1||d>10000||n<1||n>10000||k<1||k>10)throw new IllegalArgumentException("Deals/samples: 1–10000; cards: 1–10");
                run.setEnabled(false);copy.setEnabled(false);result.setText("Calculating on this device…");getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
                new Thread(()->{
                    String out;boolean ok;try{out=runBenchmark(d,n,k,s,Math.min(mode,4),mode==5);ok=true;}catch(Exception e){out=e.toString();ok=false;}
                    final String output=out;final boolean success=ok;
                    runOnUiThread(()->{if(isDestroyed())return;result.setText(output);run.setEnabled(true);copy.setEnabled(success);getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);});
                },"preferans-benchmark").start();
            }catch(Exception e){result.setText(e.getMessage());}
        });
    }
}
