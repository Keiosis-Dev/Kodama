package org.twinswitch;
public class test_memory_budget {
 static final long G=MemoryBudget.GIB;
 static void check(boolean b){if(!b)throw new AssertionError();}
 static MemoryBudget.Plan plan(long a){return MemoryBudget.assess(16*G,a,G,false);}
 public static void main(String[] args){
  check(plan(12*G).gameLimit()==8*G);check(plan(10*G).gameLimit()==15*G/2);check(plan(8*G).gameLimit()==6*G);
  check(!plan(8*G-1).gameAllowed());check(plan(6*G).gameLimit()==0&&plan(4*G).gameLimit()==0);
  check(!MemoryBudget.assess(16*G,12*G,G,true).gameAllowed());check(!MemoryBudget.assess(16*G,8*G,3*G,false).gameAllowed());
  check(MemoryBudget.assess(16*G,9*G,3*G,false).gameLimit()==6*G);
  check(!MemoryBudget.assess(0,0,0,false).known);check(!MemoryBudget.assess(16*G,17*G,G,false).known);check(!MemoryBudget.assess(16*G,-1,G,false).known);
  check(!MemoryBudget.assess(16*G,10*G,-1,false).known);check(!MemoryBudget.assess(6*G,6*G,G,false).gameAllowed());
  check(MemoryBudget.assess(Long.MAX_VALUE,Long.MAX_VALUE,0,false).gameLimit()==8*G);
  for(long a=0;a<=16*G;a+=G/8){MemoryBudget.Plan p=plan(a);if(p.gameAllowed()){check(p.gameLimit()>=6*G&&p.gameLimit()<=8*G);check(p.gameLimit()<=a-p.reserve);}else check(p.gameLimit()==0);}
  check(plan(6*G).description().contains("blocked"));System.out.println("PASS game memory preflight: 6 GiB minimum, dynamic ceiling, Android reserve, low-memory and invalid readings");
 }
}
