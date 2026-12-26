package org.preferanslab;
class Parity {
 static long state=20261207;
 static int next(int mod){state=(1664525L*state+1013904223L)&0xffffffffL;return (int)(state%mod);}
 static void emit(int[] a){for(int n:a)System.out.print(n+",");}
 static void emit(long[] a){for(long n:a)System.out.print(n+",");}
 static void emit(int[][] a){for(int[] b:a)emit(b);}
 static void emit(long[][] a){for(long[] b:a)emit(b);}
 static void emit(PoolLedger.Entry a){emit(a.pool);emit(a.mountain);emit(a.whists);}
 public static void main(String[] args){
  for(int c=0;c<3;c++)for(int trial=0;trial<500;trial++){
   int target=1+next(50),first=trial%3;
   PoolLedger.Entry prev=PoolLedger.Entry.zero();
   int n=0;
   while(!PoolLedger.closed(c,target,prev.pool)){
    int i=next(3),k=(i+1)%3;int[] p=new int[3],m=new int[3];int[][] w=new int[3][3];
    p[i]=1+next(10);m[k]=next(8);w[k][i]=next(21);
    PoolLedger.Applied a=PoolLedger.apply(c,target,first,prev,new PoolLedger.Entry(p,m,w));
    PoolLedger.Result r=PoolLedger.calculate(c,a.after);
    emit(a.after);emit(a.delta);emit(a.help);emit(a.surplus);emit(r.pool3);emit(r.mountain3);emit(r.direct3);emit(r.total3);emit(r.pair3);
    System.out.println();
    prev=a.after;first=(first+1)%3;
    if(++n>3*target)throw new AssertionError();
   }
  }
 }
}
