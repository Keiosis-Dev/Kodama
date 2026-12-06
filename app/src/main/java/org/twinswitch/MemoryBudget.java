package org.twinswitch;
import java.util.Locale;
/** Host RAM preflight. A budget is a ceiling, not a reservation. */
public final class MemoryBudget {
 public static final long GIB=1L<<30, MIN_GAME=6*GIB, MAX_GAME=8*GIB, MIN_RESERVE=2*GIB;
 private MemoryBudget(){}
 public static final class Plan {
  public final long total,available,reserve,budget; public final boolean lowMemory,known;
  private Plan(long t,long a,long r,long b,boolean l,boolean k){total=t;available=a;reserve=r;budget=b;lowMemory=l;known=k;}
  public boolean gameAllowed(){return known&&!lowMemory&&budget>=MIN_GAME;}
  public long gameLimit(){return gameAllowed()?budget:0;}
  public String description(){
   if(!known)return "Game memory preflight unavailable; launch blocked by policy.";
   String base=String.format(Locale.US,"RAM: %.2f GiB total / %.2f GiB available\nAndroid headroom: at least %.2f GiB\nMinimum game budget: 6 GiB",(double)total/GIB,(double)available/GIB,(double)reserve/GIB);
   if(lowMemory)return base+"\nGame memory preflight: blocked by Android low-memory status.";
   if(!gameAllowed())return base+"\nGame memory preflight: blocked; insufficient RAM for a 6 GiB budget. Close other apps and recheck.";
   return base+String.format(Locale.US,"\nGame memory preflight: %.2f GiB ceiling (not preallocated; gameplay not implemented).",(double)budget/GIB);
  }
 }
 public static Plan assess(long total,long available,long threshold,boolean low){
  if(total<=0||available<0||threshold<0||available>total||threshold>total)return new Plan(0,0,MIN_RESERVE,0,low,false);
  long reserve=Math.max(MIN_RESERVE,threshold), fraction=available-available/4-(available%4==0?0:1);
  return new Plan(total,available,reserve,Math.min(MAX_GAME,Math.min(fraction,Math.max(0L,available-reserve))),low,true);
 }
}
