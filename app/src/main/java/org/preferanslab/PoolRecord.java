package org.preferanslab;
import org.json.*;

final class PoolRecord {
    static int[] values(JSONArray a)throws JSONException{
        if(a.length()!=3)throw new JSONException("three seats required");
        return new int[]{a.getInt(0),a.getInt(1),a.getInt(2)};
    }
    static int[][] matrix(JSONArray a)throws JSONException{
        if(a.length()!=3)throw new JSONException("three rows required");
        return new int[][]{values(a.getJSONArray(0)),values(a.getJSONArray(1)),values(a.getJSONArray(2))};
    }
    static PoolLedger.Entry read(JSONObject a)throws JSONException{
        return new PoolLedger.Entry(values(a.getJSONArray("pool")),values(a.getJSONArray("mountain")),matrix(a.getJSONArray("whists")));
    }
    static JSONArray array(int[] a)throws JSONException{return new JSONArray(a);}
    static JSONArray matrix(int[][] a)throws JSONException{
        JSONArray out=new JSONArray();for(int[] row:a)out.put(array(row));return out;
    }
    static JSONObject json(PoolLedger.Entry a)throws JSONException{
        return new JSONObject().put("pool",array(a.pool)).put("mountain",array(a.mountain)).put("whists",matrix(a.whists));
    }
    static JSONObject effective(JSONObject round)throws JSONException{
        return round.has("appliedSettlement")?round.getJSONObject("appliedSettlement"):round.getJSONObject("settlement");
    }
    static void copy(PoolLedger.Entry a,int[] p,int[] m,int[][] w){
        System.arraycopy(a.pool,0,p,0,3);System.arraycopy(a.mountain,0,m,0,3);
        for(int i=0;i<3;i++)System.arraycopy(a.whists[i],0,w[i],0,3);
    }
    static void verify(JSONArray history,PoolLedger.Entry expected)throws JSONException{
        int[] p=new int[3],m=new int[3];int[][] w=new int[3][3];
        for(int n=0;n<history.length();n++){
            JSONObject row=history.getJSONObject(n);
            if(row.getInt("number")!=n+1)throw new JSONException("deal number mismatch");
            PoolLedger.Entry a=read(effective(row));
            for(int i=0;i<3;i++){
                p[i]=Math.addExact(p[i],a.pool[i]);m[i]=Math.addExact(m[i],a.mountain[i]);
                for(int k=0;k<3;k++)w[i][k]=Math.addExact(w[i][k],a.whists[i][k]);
            }
        }
        if(!java.util.Arrays.equals(p,expected.pool)||!java.util.Arrays.equals(m,expected.mountain)||
           !java.util.Arrays.deepEquals(w,expected.whists))throw new JSONException("ledger/history totals mismatch");
    }
    static JSONObject finalResult(int profile,PoolLedger.Entry a)throws JSONException{
        PoolLedger.Result r=PoolLedger.calculate(profile,a);JSONArray rows=new JSONArray();
        for(int i=0;i<3;i++){
            JSONArray pairs=new JSONArray();for(int k=0;k<3;k++)pairs.put(r.pair3[i][k]);
            rows.put(new JSONObject().put("seat",i).put("pool",r.pool3[i]).put("mountain",r.mountain3[i])
                .put("direct",r.direct3[i]).put("total",r.total3[i]).put("pair",pairs));
        }
        return new JSONObject().put("denominator",3).put("rows",rows);
    }
}
