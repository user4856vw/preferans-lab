package org.preferanslab;
import android.app.*;
import android.content.*;
import android.os.Bundle;
import android.widget.*;
import org.json.*;
import java.util.*;
public final class WordsActivity extends Activity {
    private final Map<String,String> defaults=new TreeMap<>();
    private EditText editor;
    @Override public void onCreate(Bundle b){
        super.onCreate(b);
        defaults.put("accept","Играть");
        defaults.put("app_subtitle","Розыгрыш · Анализ · Тренировка");
        defaults.put("app_title","Лаборатория преферанса");
        defaults.put("ascending","От семёрки к тузу");
        defaults.put("auto","Авто");
        defaults.put("auto_home","Автоматические эксперименты");
        defaults.put("blue","Синий");
        defaults.put("branches","Варианты");
        defaults.put("cancel","Отмена");
        defaults.put("choose","Выбор контракта");
        defaults.put("choose_button","Выбрать контракт");
        defaults.put("contract_grid_prompt","Выберите число взяток и козырь");
        defaults.put("nt_short","БК");
        defaults.put("choose_prompt","Выберите контракт. Вы — разыгрывающий.");
        defaults.put("close","Закрыть");
        defaults.put("confirm_discard","Подтвердить снос");
        defaults.put("continue","Продолжить");
        defaults.put("deal","Раздача");
        defaults.put("dealt","Как сданы");
        defaults.put("descending","От туза к семёрке");
        defaults.put("discard","Снос");
        defaults.put("discard_prompt","Выберите две карты в снос");
        defaults.put("error","Ошибка");
        defaults.put("estimate_note","Оценка по возможным раскладам, не гарантия.");
        defaults.put("expected","вз.");
        defaults.put("failed","Контракт не сыгран");
        defaults.put("fixed","Учебная раздача без торговли. Выберите игру, затем получите прикуп.");
        defaults.put("four","Четыре цвета мастей");
        defaults.put("green","Зелёный");
        defaults.put("group","Группировать масти");
        defaults.put("hindsight","Повтор хода: ранее увиденные карты уже известны игроку.");
        defaults.put("hint","Показать подсказку");
        defaults.put("history","История ходов");
        defaults.put("hold","Взятка завершена");
        defaults.put("kibitzer","Подсказчик");
        defaults.put("made","Контракт сыгран");
        defaults.put("menu","Меню");
        defaults.put("misere","Мизер");
        defaults.put("new_deal","Следующая раздача");
        defaults.put("nt","Без козыря");
        defaults.put("open_defence","Мизер: открытые карты вистующих");
        defaults.put("opponent","Соперник");
        defaults.put("opponent_turn","Ход соперника");
        defaults.put("play_table","Игровой стол");
        defaults.put("preview_note","0.4.1 · Сочи: сохранение раздачи и записи. Экспериментальные соперники; окончательный расчёт пули в разработке.");
        defaults.put("recommended","Рекомендуемый ход");
        defaults.put("research","Исследовательская консоль");
        defaults.put("samples","раскладов");
        defaults.put("save","Сохранить");
        defaults.put("settings","Настройки");
        defaults.put("stats","Статистика");
        defaults.put("stop","Остановить авто");
        defaults.put("talon","Прикуп");
        defaults.put("thinking","Расчёт хода…");
        defaults.put("training","Тренировка с открытыми и закрытыми картами");
        defaults.put("trick","Взятка");
        defaults.put("tricks","взяток");
        defaults.put("wine","Бордовый");
        defaults.put("words","Язык и термины");
        defaults.put("you","Вы");
        defaults.put("your_turn","Ваш ход");
        defaults.put("pool_table","Пуля · гора · висты");
        defaults.put("pass","Пас");
        defaults.put("save_failed","Не удалось сохранить раздачу");
        defaults.put("restore_failed","Не удалось восстановить пулю");
        defaults.put("restore_note","Запись сохранена. Можно вернуться в меню или начать новую пулю.");
        defaults.put("new_pool","Новая пуля");
        defaults.put("reset_pool_note","Удалить текущую запись и незавершённую раздачу?");
        defaults.put("player","Игрок");
        defaults.put("pool","Пуля");
        defaults.put("mountain","Гора");
        defaults.put("whists_net","Висты ±");
        defaults.put("directed_whists","Висты: кто на кого");
        defaults.put("pool_history","Запись по раздачам");
        defaults.put("ledger_note","Накопительная запись; закрытие и окончательный расчёт пули ещё не реализованы.");
        defaults.put("auction","Торговля");
        defaults.put("raspas","Распасовка");
        defaults.put("your_bid","Ваше слово");
        defaults.put("sochi_profile","Сочи · торговля");
        defaults.put("current_bid","Старшая заявка");
        defaults.put("first_hand","Первая рука");
        defaults.put("make_bid","Сделать заявку");
        defaults.put("here","здесь");
        defaults.put("declare","Закажите игру");
        defaults.put("minimum_bid","Не ниже");
        defaults.put("declare_contract","Заказать контракт");
        defaults.put("your_defence","Вист или пас?");
        defaults.put("defence","Защита");
        defaults.put("declarer","Разыгрывающий");
        defaults.put("closed_whist","Вист втемную");
        defaults.put("whist","Вист");
        defaults.put("whist_pass","Пас на висте");
        defaults.put("raspas_done","Распасовка завершена");
        defaults.put("deal_result","Результат раздачи");
        defaults.put("raspas_heuristic","Эвристика распасов, не точный расчёт.");
        defaults.put("declarer_short","Играет");
        defaults.put("practice_table","Учебный стол");
        LinearLayout l=new LinearLayout(this);l.setOrientation(1);l.setPadding(16,16,16,16);setContentView(l);
        TextView t=new TextView(this);t.setText("Редактируйте значения, не меняя ключи. JSON можно копировать и переносить между устройствами. / Edit values, keep keys.");l.addView(t);
        editor=new EditText(this);editor.setGravity(android.view.Gravity.TOP);editor.setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_FLAG_MULTI_LINE|android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);editor.setTextSize(13);l.addView(editor,new LinearLayout.LayoutParams(-1,0,1));
        show(false);
        Button reset=new Button(this);reset.setText("По умолчанию / Defaults");reset.setOnClickListener(v->show(true));l.addView(reset);
        Button save=new Button(this);save.setText("Сохранить / Save");save.setOnClickListener(v->save());l.addView(save);
    }
    void show(boolean reset){
        JSONObject j=new JSONObject();try{for(Map.Entry<String,String> e:defaults.entrySet())j.put(e.getKey(),reset?e.getValue():getSharedPreferences("words",0).getString(e.getKey(),e.getValue()));editor.setText(j.toString(2));}catch(JSONException ex){throw new IllegalStateException(ex);}
    }
    void save(){
        try{
            JSONObject j=new JSONObject(editor.getText().toString());
            Iterator<String> keys=j.keys();while(keys.hasNext()){String k=keys.next();if(!defaults.containsKey(k)||!(j.get(k) instanceof String))throw new IllegalArgumentException("Invalid key or value: "+k);}
            SharedPreferences.Editor p=getSharedPreferences("words",0).edit().clear();
            for(String k:defaults.keySet())if(j.has(k))p.putString(k,j.getString(k));p.apply();setResult(RESULT_OK);finish();
        }catch(Exception e){new AlertDialog.Builder(this).setMessage(e.getMessage()).setPositiveButton("OK",null).show();}
    }
}
