package org.preferanslab;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.Intent;
import android.os.Bundle;
import android.text.InputType;
import android.text.Editable;
import android.text.TextWatcher;
import android.view.View;
import android.widget.AdapterView;
import android.widget.ArrayAdapter;
import android.widget.Button;
import android.widget.EditText;
import android.widget.GridLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.Spinner;
import android.widget.TextView;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

public final class TrainingSetupActivity extends Activity {
    static final String ARCHIVE_ENTRY = "practice_archive_source";
    private static final String[] MODES = {"♠", "♥", "♦", "♣", "БК", "Мизер", "Распасы"};
    private static final String[] SEATS = {"1", "2", "3"};
    private static final String[] TYPES = {"Случайная раздача", "Редактор расклада", "Литература", "Учебный словарь", "Позиции экспериментов"};
    private final Map<String,View> inputs = new LinkedHashMap<>();
    // Only physical card locations belong to this partition. The ordered
    // prefix refers to cards already counted in the completed-trick field.
    private final Map<EditText,String> cardOwners = new LinkedHashMap<>();
    private LinearLayout root, randomFields, editorFields;
    private ScrollView scroll;
    private TextView rules, feedback;
    private Spinner source, visibility, start, viewer, first, contract, profile, level, count, budget, current, nextActor, whist;
    private EditText seed, played, out, discard, talon, table, prefix;
    private final EditText[] hands=new EditText[3], voids=new EditText[3], tricks=new EditText[3];
    private Button launch, resumePosition, resumeAuction;
    private String archiveEntry;

    static void open(Context context, TrainingScenario scenario) throws JSONException {
        context.startActivity(new Intent(context,TableActivity.class).putExtra(TrainingScenario.EXTRA,scenario.document().toString()));
    }

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        archiveEntry=getIntent().getStringExtra(ARCHIVE_ENTRY);
        scroll=LabUi.scroll(this);
        root=new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        int margin=dp(16);
        root.setPadding(margin,margin,margin,margin);
        scroll.addView(root);
        setContentView(scroll);
        LabUi.heading(root,tr("practice_table","Учебный стол"));
        if(state!=null)scroll.post(()->scroll.scrollTo(0,state.getInt("scroll")));
        if(archiveEntry!=null){
            archiveSetup(state);
            return;
        }
        LinearLayout shortcuts=form(root);
        resumePosition=button(shortcuts,tr("training_continue","Продолжить учебную позицию"),()->load(TrainingScenario.DRAFT));
        resumeAuction=button(shortcuts,tr("training_auction_continue","Продолжить раздачу с торговлей"),()->{
            try{TrainingAuction.read(TrainingScenario.storage(this).getString(TrainingAuction.DRAFT,"")).open(this);}
            catch(JSONException|IllegalArgumentException invalid){fail(invalid);}
        });
        button(shortcuts,tr("training_collections","Мои коллекции"),this::collections);
        button(shortcuts,tr("training_archive_import","Архив и загрузка файла"),()->startActivity(new Intent(this,DealArchiveActivity.class)));
        source=choice(root,"source",l("Источник"),LabTranslations.labels(this,TYPES),0);
        visibility=choice(root,"visibility",l("Карты"),new String[]{l("Закрытые"),l("Открытые")},0);
        viewer=choice(root,"viewer",l("Место игрока"),SEATS,0);
        start=choice(root,"start",l("Начало"),new String[]{l("С розыгрыша"),l("С торговлей")},0);
        randomFields=form(root);
        count=choice(randomFields,"count",l("Карт на руку"),new String[]{"1","2","3","4","5","6","7","8","9","10"},9);
        seed=edit(randomFields,"seed",l("Зерно открытой раздачи"),"");
        seed.setInputType(InputType.TYPE_CLASS_NUMBER|InputType.TYPE_NUMBER_FLAG_SIGNED);
        contract=choice(root,"contract",l("Контракт"),LabTranslations.labels(this,MODES),4);
        level=choice(root,"level",l("Заказано взяток"),new String[]{"6","7","8","9","10"},0);
        profile=choice(root,"profile",l("Конвенция"),new String[]{l("Сочи"),l("Ростов"),l("Ленинград")},0);
        first=choice(root,"first",l("Первая рука"),SEATS,0);
        Spinner declarer=choice(root,"declarer",l("Разыгрывающий"),SEATS,0);
        budget=choice(root,"budget",l("Глубина анализа"),AnalysisBudget.labels(true),AnalysisBudget.DEFAULT_INDEX);

        editorFields=form(root);
        label(editorFields,l("Укажите все 32 карты по одному разу. S, H, D, C — масти. A, K, Q, J, T, 9, 8, 7 — достоинства. Порядок карт на столе, в прикупе и истории важен."),14);
        whist=choice(editorFields,"whist",l("Обязательства защиты"),
            new String[]{l("Не указаны"),l("Без виста"),l("Игрок 1"),l("Игрок 2"),l("Игроки 1 и 2"),l("Игрок 3"),l("Игроки 1 и 3"),l("Игроки 2 и 3")},0);
        current=choice(editorFields,"current",l("Кто вышел в текущую взятку"),SEATS,0);
        nextActor=choice(editorFields,"actor",l("Чей ход"),new String[]{l("Определить по столу"),"1","2","3"},0);
        for(int i=0;i<3;i++)hands[i]=cardField(editorFields,"hand"+i,l("Осталось у игрока ")+(i+1));
        table=cardField(editorFields,"table",l("На столе по порядку"));
        played=cardField(editorFields,"played",l("Разыграно в завершённых взятках"));
        out=cardField(editorFields,"out",l("Открытые карты вне игры"));
        discard=cardField(editorFields,"discard",l("Две карты сноса"));
        talon=cardField(editorFields,"talon",l("Прикуп до торговли или распасов · по порядку"));
        prefix=cardField(editorFields,"prefix",l("История завершённых взяток · по порядку"));
        for(int i=0;i<3;i++){
            tricks[i]=edit(editorFields,"tricks"+i,l("Взятки игрока ")+(i+1),"0");
            tricks[i].setInputType(InputType.TYPE_CLASS_NUMBER);
            voids[i]=edit(editorFields,"voids"+i,l("Публично отсутствующие масти у игрока ")+(i+1),"");
        }
        rules=label(root,"",14);
        feedback=label(root,"",15);
        launch=button(root,tr("training_launch","Открыть стол"),()->{
            try{
                int type=source.getSelectedItemPosition();
                if(type>=2){library(type);return;}
                if(type==1&&!inspectDraft().valid())throw new IllegalArgumentException(l(TrainingEditorDraft.PARTITION));
                boolean exposed=visibility.getSelectedItemPosition()==1;
                int seat=viewer.getSelectedItemPosition(), suit=mode(), convention=profile.getSelectedItemPosition();
                int turns=level.getSelectedItemPosition()+6, opening=first.getSelectedItemPosition();
                int dec=declarer.getSelectedItemPosition(), worlds=AnalysisBudget.count(budget.getSelectedItemPosition());
                if(start.getSelectedItemPosition()==1){
                    launchAuction(type,exposed,seat,convention,opening,worlds);
                }else if(type==0){
                    open(this,TrainingScenario.random(count.getSelectedItemPosition()+1,suit,convention,turns,opening,dec,seat,worlds,
                        exposed,exposed?seed.getText().toString().trim():""));
                }else open(this,edited(exposed,seat,suit,convention,turns,opening,dec));
            }catch(JSONException|IllegalArgumentException failure){fail(failure);}
        });
        restore(state);
        TextWatcher changesToCards=new TextWatcher(){
            @Override public void beforeTextChanged(CharSequence text,int start,int count,int after){}
            @Override public void onTextChanged(CharSequence text,int start,int before,int count){}
            @Override public void afterTextChanged(Editable text){update();}
        };
        for(EditText field:cardOwners.keySet())field.addTextChangedListener(changesToCards);
        prefix.addTextChangedListener(changesToCards);
        for(EditText field:tricks)field.addTextChangedListener(changesToCards);
        for(EditText field:voids)field.addTextChangedListener(changesToCards);
        AdapterView.OnItemSelectedListener changes=new AdapterView.OnItemSelectedListener(){
            @Override public void onItemSelected(AdapterView<?> list,View view,int index,long id){update();}
            @Override public void onNothingSelected(AdapterView<?> list){}
        };
        for(Spinner ui:new Spinner[]{source,visibility,start,count,contract,budget,profile,first,declarer,viewer,level,current,nextActor,whist})ui.setOnItemSelectedListener(changes);
        update();
    }

    private TrainingScenario edited(boolean open,int viewer,int mode,int profile,int level,int first,int declarer) throws JSONException {
        int leader=current.getSelectedItemPosition();
        int[] cards=TrainingScenario.cards(value(table));
        int actor=nextActor.getSelectedItemPosition();
        if(actor>0&&actor-1!=(leader+cards.length)%3)throw new IllegalArgumentException(l("Чей ход не соответствует выходу и картам на столе."));
        JSONObject j=TrainingScenario.empty("editor","user-position",l("Редактор расклада"),mode,profile,level,first,declarer,viewer,
            AnalysisBudget.count(budget.getSelectedItemPosition()),open);
        long[] handMasks=new long[3], absences=new long[3];
        int[] taken=new int[3];
        for(int i=0;i<3;i++){
            handMasks[i]=TrainingScenario.cardMask(value(hands[i]));
            absences[i]=suitMask(value(voids[i]));
            taken[i]=Integer.parseInt(value(tricks[i]));
        }
        int[] talonCards=TrainingScenario.cards(value(talon));
        long scrap=TrainingScenario.cardMask(value(discard));
        if(mode==-1){
            if(scrap!=0)throw new IllegalArgumentException(l("На распасах сноса нет."));
            scrap=TrainingScenario.cardMask(value(talon));
        }else if(talonCards.length>0)throw new IllegalArgumentException(l("Для розыгрыша контракта укажите снос, для торговли — прикуп."));
        j.put("leader",leader).put("whistMask",whist.getSelectedItemPosition()-1).put("hands",new JSONArray(handMasks)).put("voids",new JSONArray(absences))
            .put("tricks",new JSONArray(taken)).put("table",new JSONArray(cards)).put("played",TrainingScenario.cardMask(value(played)))
            .put("out",TrainingScenario.cardMask(value(out))).put("discard",scrap).put("talon",new JSONArray(talonCards))
            .put("prefix",new JSONArray(TrainingScenario.cards(value(prefix)))).put("hindsight",true);
        return TrainingScenario.validate(j);
    }

    private void update(){
        int type=source.getSelectedItemPosition();
        boolean random=type==0, editor=type==1;
        boolean auction=start.getSelectedItemPosition()==1, open=visibility.getSelectedItemPosition()==1;
        boolean shortDeal=random&&count.getSelectedItemPosition()!=9;
        randomFields.setVisibility(random?View.VISIBLE:View.GONE);
        editorFields.setVisibility(editor?View.VISIBLE:View.GONE);
        start.setEnabled(type!=3);
        contract.setEnabled((random||editor)&&!auction);
        level.setEnabled((random||editor)&&!auction&&mode()>=0&&mode()<5);
        profile.setEnabled(random||editor);
        whist.setEnabled(editor&&(!auction||whist.getSelectedItemPosition()!=0));
        current.setEnabled(editor&&!auction);
        nextActor.setEnabled(editor&&(!auction||nextActor.getSelectedItemPosition()!=0));
        first.setEnabled(random||editor);
        inputs.get("declarer").setEnabled((random||editor)&&!auction&&mode()!=-1);
        seed.setEnabled(open);
        String draftProblem=null;
        if(editor){
            TrainingEditorDraft draft=inspectDraft();
            if(!refreshCardOwnership(draft))draftProblem=draft.configuration!=null?l(draft.configuration):l(TrainingEditorDraft.PARTITION);
            else if(draft.complete){
                // Validate all complete drafts using precisely the same
                // native/database-free rule boundary as launch. No separate
                // Java implementation of trick replay or game legality.
                try{
                    if(auction)validateAuctionEditor();
                    else edited(open,viewer.getSelectedItemPosition(),mode(),profile.getSelectedItemPosition(),
                        level.getSelectedItemPosition()+6,first.getSelectedItemPosition(),
                        ((Spinner)inputs.get("declarer")).getSelectedItemPosition());
                }catch(JSONException|IllegalArgumentException invalid){
                    draftProblem=l(TrainingEditorDraft.PARTITION)+" · "+invalid.getMessage();
                }
            }
        }
        launch.setEnabled(!(shortDeal&&(auction||mode()==-1))&&draftProblem==null);
        String explanation=shortDeal&&(auction||mode()==-1)?l("Торговля и распасы требуют по 10 карт и прикуп. Выберите полную раздачу или другой контракт."):
            type>=2?l("Каталог показывает доступные варианты начала для каждого примера."):
            auction?l("Торговля определяет контракт и разыгрывающего. В редакторе для неё нужны три полные руки и прикуп."):
            editor?l("Позиция проверяется перед открытием. Введите историю, чтобы проверить прежние ходы, или укажите известные карты и итог взяток."):"";
        rules.setText(explanation+"\n"+AnalysisBudget.explanation(budget.getSelectedItemPosition(),true,open)+(draftProblem==null?"":"\n"+draftProblem));
    }

    private long[] validateAuctionEditor() {
        if(!inspectDraft().valid())throw new IllegalArgumentException(l(TrainingEditorDraft.PARTITION));
        long[] deal=new long[3];
        for(int i=0;i<3;i++)deal[i]=TrainingScenario.cardMask(value(hands[i]));
        TrainingAuction.validateDeal(deal,TrainingScenario.cards(value(talon)));
        return deal;
    }

    private void launchAuction(int type,boolean open,int viewer,int convention,int first,int worlds) throws JSONException {
        long[] deal=type==1?validateAuctionEditor():null;
        int[] orderedTalon=type==1?TrainingScenario.cards(value(talon)):null;
        TrainingAuction practice=TrainingAuction.create(open,viewer,convention,first,worlds,
            open&&type==0?value(seed):"",deal,orderedTalon);
        practice.open(this);
    }

    private void archiveSetup(Bundle state){
        visibility=choice(root,"visibility",l("Карты"),new String[]{l("Закрытые"),l("Открытые")},1);
        viewer=choice(root,"viewer",l("Место игрока"),SEATS,0);
        budget=choice(root,"budget",l("Глубина анализа"),AnalysisBudget.labels(true),AnalysisBudget.DEFAULT_INDEX);
        start=choice(root,"start",l("Начало"),new String[]{l("С розыгрыша"),l("С торговлей")},0);
        label(root,l("Расклад уже был раскрыт. Оценка по сведениям игрока доступна отдельно от открытого расчёта."),14);
        feedback=label(root,"",15);
        button(root,l("Открыть сохранённую позицию"),()->{
            try{
                DealArchive.Entry entry=new DealArchive(this).read(archiveEntry);
                DealArchive.Replay replay=DealArchive.Replay.fromEntry(entry);
                if(replay==null)throw new IllegalArgumentException(l("Расклад недоступен."));
                if(start.getSelectedItemPosition()==1){
                    TrainingAuction.create(visibility.getSelectedItemPosition()==1,viewer.getSelectedItemPosition(),
                        replay.profile,replay.first,AnalysisBudget.count(budget.getSelectedItemPosition()),"",replay.original,replay.talon)
                        .sourced(TrainingAuction.Source.ARCHIVE,entry.title,entry.id,l("Исходный расклад архива уже раскрывался. Торговля проводится заново.")).open(this);
                    return;
                }
                int dec=Math.max(0,replay.declarer);
                int level=replay.terminal.optInt("level",6);
                if(!entry.contract.isEmpty()&&entry.contract.charAt(0)>='6'&&entry.contract.charAt(0)<='9')
                    level=entry.contract.charAt(0)-'0';
                else if(entry.contract.startsWith("10"))level=10;
                JSONObject j=TrainingScenario.empty("archive",entry.id,entry.title,replay.mode,replay.profile,level,
                    replay.first,dec,viewer.getSelectedItemPosition(),AnalysisBudget.count(budget.getSelectedItemPosition()),visibility.getSelectedItemPosition()==1);
                long talon=0;
                for(int card:replay.talon)talon|=1L<<card;
                j.put("hands",new JSONArray(replay.playing)).put("discard",replay.mode==-1?talon:replay.discard)
                    .put("talon",replay.mode==-1?new JSONArray(replay.talon):new JSONArray()).put("hindsight",true)
                    .put("recorded",new JSONArray(replay.recorded));
                if(replay.mode>=0&&replay.mode<5){
                    JSONObject published=DealArchive.portableFixture(entry);
                    if(published.optInt("whistMask",0)>0)j.put("whistMask",published.optInt("whistMask"));
                }
                if(entry.variation!=null)j.put("cursor",new JSONArray(entry.variation));
                open(this,TrainingScenario.validate(j));
            }catch(JSONException|IllegalArgumentException invalid){fail(invalid);}
        });
        restore(state);
    }

    private void collections(){
        List<String> keys=new ArrayList<>(), titles=new ArrayList<>();
        TrainingScenario.storage(this).getAll().entrySet().stream().filter(e->e.getKey().startsWith("collection:"))
            .sorted(Map.Entry.comparingByKey()).forEach(entry->{
                String label=entry.getKey();
                try{label=new JSONObject((String)entry.getValue()).getString("title");}
                catch(JSONException|ClassCastException ignored){}
                keys.add(entry.getKey());titles.add(label);
            });
        if(keys.isEmpty()){feedback.setText(l("В коллекции пока нет позиций."));return;}
        new AlertDialog.Builder(this).setTitle(l("Мои коллекции")).setItems(titles.toArray(new String[0]),(d,n)->load(keys.get(n)))
            .setNegativeButton(l("Отмена"),null).show();
    }

    private void load(String key){
        try{open(this,TrainingScenario.read(this,key));}
        catch(JSONException|IllegalArgumentException invalid){fail(invalid);}
    }

    private void library(int type){
        try(InputStream input=getAssets().open("training-library.json")){
            JSONArray catalogue=new JSONArray(new String(PortableDeal.read(input),StandardCharsets.UTF_8));
            ArrayList<JSONObject> cases=new ArrayList<>();
            ArrayList<String> labels=new ArrayList<>();
            String kind=type==2?"literature":type==3?"glossary":"experiment";
            for(int i=0;i<catalogue.length();++i){
                JSONObject item=catalogue.getJSONObject(i);
                if(kind.equals(item.getString("source"))){
                    boolean auction=item.has("auction"), play=item.has("hands");
                    cases.add(item);
                    labels.add(item.getString("title")+(auction&&play?l(" · торговля и розыгрыш"):auction?l(" · торговля"):play?"":l(" · без расклада")));
                }
            }
            new AlertDialog.Builder(this).setTitle(TYPES[type]).setItems(labels.toArray(new String[0]),(d,n)->openCase(cases.get(n)))
                .setNegativeButton(l("Отмена"),null).show();
        }catch(Exception invalid){fail(invalid);}
    }

    private void openCase(JSONObject item){
        try{
            openCase(item,start.getSelectedItemPosition()==1);
        }catch(JSONException|IllegalArgumentException invalid){fail(invalid);}
    }

    private void openCase(JSONObject item,boolean auction) throws JSONException {
            int player=viewer.getSelectedItemPosition(), worlds=AnalysisBudget.count(budget.getSelectedItemPosition());
            boolean open=visibility.getSelectedItemPosition()==1;
            if(auction&&item.has("auction")){
                TrainingAuction.cataloguePosition(item,player,worlds,open).open(this);
            }else if(!auction&&item.has("hands")){
                open(this,TrainingScenario.cataloguePosition(item,player,worlds,open));
            }else{
                AlertDialog.Builder details=new AlertDialog.Builder(this).setTitle(item.getString("title"))
                    .setMessage(item.getString("note")).setNegativeButton(l("Закрыть"),null);
                if(item.has("auction")||item.has("hands"))details.setPositiveButton(
                    auction?l("Начать с розыгрыша"):l("Начать с торговли"),(d,n)->{
                        start.setSelection(auction?0:1);
                        try{openCase(item,!auction);}
                        catch(JSONException|IllegalArgumentException invalid){fail(invalid);}
                    });
                details.show();
            }
    }

    private int mode(){int n=contract.getSelectedItemPosition();return n==6?-1:n;}
    private String value(EditText input){return input.getText().toString().trim();}
    private long suitMask(String text){
        try{return TrainingEditorDraft.suitMask(text);}
        catch(IllegalArgumentException invalid){throw new IllegalArgumentException(l(TrainingEditorDraft.SUITS));}
    }

    private String tr(String key,String text){return LabTranslations.word(this,key,text);}
    private String l(String ru){return LabTranslations.label(this,ru);}
    private int dp(int value){return Math.round(value*getResources().getDisplayMetrics().density);}
    private void fail(Exception exception){
        if(feedback!=null){
            feedback.setText(exception.getMessage());
            feedback.announceForAccessibility(feedback.getText());
            scroll.post(()->scroll.fullScroll(View.FOCUS_DOWN));
        }
    }

    private LinearLayout form(LinearLayout container){
        LinearLayout layout=new LinearLayout(this);layout.setOrientation(LinearLayout.VERTICAL);
        container.addView(layout);return layout;
    }

    private TextView label(LinearLayout owner,String title,int size){return LabUi.label(owner,title,size,TableActivity.IVORY);}
    private Button button(LinearLayout owner,String title,Runnable run){return LabUi.button(owner,title,run,false);}

    private Spinner choice(LinearLayout container,String key,String title,String[] values,int defaultIndex){
        TextView caption=label(container,title,15);
        Spinner input=new Spinner(this);
        ArrayAdapter<String> adapter=new ArrayAdapter<String>(this,android.R.layout.simple_spinner_item,values){
            @Override public View getView(int position,View convert,android.view.ViewGroup parent){
                TextView text=(TextView)super.getView(position,convert,parent);
                LabUi.choiceText(text,true);
                return text;
            }
            @Override public View getDropDownView(int index,View old,android.view.ViewGroup parent) {
                TextView text=(TextView)super.getDropDownView(index,old,parent);
                LabUi.choiceText(text,false);
                return text;
            }
        };
        adapter.setDropDownViewResource(android.R.layout.simple_spinner_dropdown_item);
        input.setAdapter(adapter);input.setSelection(defaultIndex);LabUi.associate(caption,input);input.setMinimumHeight(dp(48));
        container.addView(input,new LinearLayout.LayoutParams(-1,-2));inputs.put(key,input);
        return input;
    }

    private EditText edit(LinearLayout container,String key,String title,String initial){
        TextView caption=label(container,title,15);
        EditText text=new EditText(this);text.setTextColor(TableActivity.IVORY);
        text.setText(initial);LabUi.associate(caption,text);text.setSingleLine(true);text.setSelectAllOnFocus(false);
        container.addView(text,new LinearLayout.LayoutParams(-1,-2));
        inputs.put(key,text);return text;
    }

    private EditText cardField(LinearLayout container,String key,String title){
        EditText text=edit(container,key,title,"");
        if(!"prefix".equals(key))cardOwners.put(text,title);
        button(container,l("Выбрать карты · ")+title,()->pickCards(text,title));
        return text;
    }

    private List<EditText> physicalFields(){
        return java.util.Arrays.asList(hands[0],hands[1],hands[2],table,played,out,discard,talon);
    }

    private TrainingEditorDraft inspectDraft(){
        String[] physical={value(hands[0]),value(hands[1]),value(hands[2]),value(table),value(played),value(out),value(discard),value(talon)};
        String[] taken=new String[3],absent=new String[3];
        for(int i=0;i<3;i++){taken[i]=value(tricks[i]);absent[i]=value(voids[i]);}
        return new TrainingEditorDraft(physical,value(prefix),start.getSelectedItemPosition()==1,mode(),
            first.getSelectedItemPosition(),current.getSelectedItemPosition(),nextActor.getSelectedItemPosition(),
            ((Spinner)inputs.get("declarer")).getSelectedItemPosition(),whist.getSelectedItemPosition()-1,taken,absent);
    }

    private String assignedElsewhere(List<EditText> fields,TrainingCardEditor.Inspection inspection,int field,int card){
        StringBuilder text=new StringBuilder();
        for(int i=0;i<fields.size();i++)if(i!=field&&(inspection.masks[i]&(1L<<card))!=0){
            if(text.length()>0)text.append(", ");
            text.append(cardOwners.get(fields.get(i)));
        }
        return text.toString();
    }

    private String draftError(TrainingEditorDraft draft,int field){
        String error=draft.errors[field];
        return error==null?null:l(error)+(TrainingEditorDraft.CAPACITY.equals(error)?draft.limit[field]:"");
    }

    private boolean refreshCardOwnership(TrainingEditorDraft draft){
        List<EditText> fields=physicalFields();
        TrainingCardEditor.Inspection inspection=draft.ownership;
        for(int i=0;i<fields.size();i++){
            EditText field=fields.get(i);
            long conflict=inspection.conflicts(i);
            if(inspection.malformed[i])field.setError(l("Неверная запись карт или повтор в одном поле."));
            else if(conflict!=0){
                int card=Long.numberOfTrailingZeros(conflict);
                field.setError(l("Карта уже назначена: ")+TrainingCardEditor.glyph(card)+" · "+assignedElsewhere(fields,inspection,i,card));
            }else field.setError(draftError(draft,i));
        }
        prefix.setError(draftError(draft,TrainingEditorDraft.HISTORY));
        for(int i=0;i<3;i++){
            tricks[i].setError(draft.trickErrors[i]==null?null:l(draft.trickErrors[i]));
            voids[i].setError(draft.voidErrors[i]==null?null:l(draft.voidErrors[i]));
        }
        return draft.valid();
    }

    private long chosenMask(List<Integer> chosen){
        long mask=0;for(int card:chosen)mask|=1L<<card;return mask;
    }

    private void pickCards(EditText input,String title){
        try{
            List<Integer> chosen=new ArrayList<>();
            for(int card:TrainingScenario.cards(value(input)))chosen.add(card);
            List<EditText> fields=physicalFields();
            int physical=fields.indexOf(input);
            int field=physical<0?TrainingEditorDraft.HISTORY:physical;
            TrainingEditorDraft draft=inspectDraft();
            ScrollView sc=new ScrollView(this);
            GridLayout grid=new GridLayout(this);grid.setColumnCount(4);sc.addView(grid);
            AlertDialog dialog=new AlertDialog.Builder(this).setTitle(title).setView(sc).setNegativeButton(l("Отмена"),null)
                .setPositiveButton(l("Применить"),(d,n)->{
                    if(!draft.canApply(field,chosenMask(chosen)))return;
                    StringBuilder out=new StringBuilder();
                    for(int card:chosen){
                        if(out.length()>0)out.append(' ');
                        out.append("SHDC".charAt(card/8)).append("AKQJT987".charAt(card%8));
                    }
                    input.setText(out.toString());
                }).create();
            android.widget.ToggleButton[] buttons=new android.widget.ToggleButton[32];
            Runnable refresh=()->{
                for(int card=0;card<32;card++)if(buttons[card]!=null){
                    android.widget.ToggleButton button=buttons[card];
                    button.setEnabled(draft.canToggle(field,card,chosen.contains(card),chosen.size()));
                    button.setAlpha(button.isEnabled()?1f:.45f);
                }
                if(dialog.isShowing())dialog.getButton(AlertDialog.BUTTON_POSITIVE).setEnabled(draft.canApply(field,chosenMask(chosen)));
            };
            for(int c=0;c<32;++c){
                int card=c;
                android.widget.ToggleButton b=new android.widget.ToggleButton(this);buttons[c]=b;
                String label=TrainingCardEditor.glyph(c);
                String owner=assignedElsewhere(fields,draft.ownership,physical,card);
                if(field==TrainingEditorDraft.HISTORY){
                    owner="";
                    for(int i=0;i<fields.size();i++)if(i!=TrainingEditorDraft.PLAYED&&(draft.ownership.masks[i]&(1L<<card))!=0)
                        owner+=(owner.isEmpty()?"":", ")+cardOwners.get(fields.get(i));
                }else if(owner.isEmpty()&&field!=TrainingEditorDraft.PLAYED&&(draft.history&(1L<<card))!=0)
                    owner=l("История завершённых взяток · по порядку");
                b.setTextOn(label+" ✓");b.setTextOff(label);
                b.setContentDescription(owner.isEmpty()?label:label+" · "+l("Занята: ")+owner);
                b.setMinWidth(dp(47));b.setMinimumWidth(dp(47));b.setMinHeight(dp(48));
                b.setChecked(chosen.contains(card));
                b.setOnCheckedChangeListener((view,checked)->{
                    if(checked&&!chosen.contains(card)){
                        if(!draft.canToggle(field,card,false,chosen.size())){b.setChecked(false);return;}
                        chosen.add(card);
                    }else if(!checked)chosen.remove(Integer.valueOf(card));
                    refresh.run();
                });
                grid.addView(b);
            }
            dialog.show();refresh.run();
        }catch(IllegalArgumentException invalid){fail(invalid);}
    }

    @Override protected void onResume(){
        super.onResume();
        if(resumePosition!=null){
            resumePosition.setVisibility(TrainingScenario.storage(this).contains(TrainingScenario.DRAFT)?View.VISIBLE:View.GONE);
            resumeAuction.setVisibility(TrainingScenario.storage(this).contains(TrainingAuction.DRAFT)?View.VISIBLE:View.GONE);
        }
    }

    @Override protected void onSaveInstanceState(Bundle state){
        super.onSaveInstanceState(state);
        state.putInt("scroll",scroll.getScrollY());
        for(Map.Entry<String,View> input:inputs.entrySet()){
            View v=input.getValue();
            if(v instanceof Spinner)state.putInt(input.getKey(),((Spinner)v).getSelectedItemPosition());
            else state.putString(input.getKey(),((EditText)v).getText().toString());
        }
    }

    private void restore(Bundle state){
        if(state==null)return;
        for(Map.Entry<String,View> input:inputs.entrySet()){
            if(!state.containsKey(input.getKey()))continue;
            View v=input.getValue();
            if(v instanceof Spinner)((Spinner)v).setSelection(state.getInt(input.getKey()));
            else ((EditText)v).setText(state.getString(input.getKey()));
        }
    }
}
