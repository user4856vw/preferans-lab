package org.preferanslab;

// Keep the user-facing descriptions separate from the unchanged engine budgets.
final class AnalysisBudget {
    private static final int[] COUNTS={8,32,128};
    static final int DEFAULT_INDEX=1;
    private AnalysisBudget(){}
    static int index(int count){for(int i=0;i<COUNTS.length;i++)if(COUNTS[i]==count)return i;return DEFAULT_INDEX;}
    static int count(int index){return COUNTS[index];}
    static String[] labels(boolean russian){
        return russian?new String[]{"Быстрый анализ","Сбалансированный (рекомендуется)","Углублённый анализ"}
                      :new String[]{"Quick analysis","Balanced (recommended)","Extended analysis"};
    }
    static String explanation(int index,boolean russian,boolean exact){
        if(exact)return russian?"При открытых картах используется точный расчёт. Размер выборки не применяется."
                               :"Open cards use exact double-dummy analysis; the sample budget does not apply.";
        String n=Integer.toString(count(index));
        if(russian){
            String tradeoff=new String[]{"Меньше вычислений, но оценка может быть менее устойчивой.","Компромисс между временем расчёта и устойчивостью оценки.","Больше вычислений и выше нагрузка на устройство."}[index];
            return "При закрытых картах: "+n+" случайных выборок возможных раскладов для выборочного расчёта. "+tradeoff+" Более глубокий анализ не гарантирует лучшего хода.";
        }
        String tradeoff=new String[]{"Less computation, but estimates may be less stable.","A compromise between computation time and estimate stability.","More computation and device load."}[index];
        return "Closed-card analysis: "+n+" random samples of possible deals. "+tradeoff+" More samples do not guarantee a better move.";
    }
}
