import org.twinswitch.CompatibilityPlanner;
import java.util.*;
class test_compatibility {
 static void check(boolean b){if(!b)throw new AssertionError();}
 public static void main(String[] args){
  check(CompatibilityPlanner.candidates(true,false,"turnip-balanced",null).equals(Arrays.asList("stock-balanced","stock-safe")));
  check(CompatibilityPlanner.candidates(true,true,"turnip-safe",null).equals(Arrays.asList("turnip-safe","stock-balanced","turnip-balanced","stock-safe")));
  check(CompatibilityPlanner.candidates(false,false,null,"turnip-safe").equals(Arrays.asList("stock-balanced")));
  check(CompatibilityPlanner.candidates(false,true,null,"turnip-safe").equals(Arrays.asList("turnip-safe")));
  check(CompatibilityPlanner.mayRetry("device_lost",1,2));check(!CompatibilityPlanner.mayRetry("device_lost",2,2));check(!CompatibilityPlanner.mayRetry("unsupported_game",1,2));
  check(!CompatibilityPlanner.mayRemember(false,true,1000,100));check(!CompatibilityPlanner.mayRemember(true,false,1000,100));check(!CompatibilityPlanner.mayRemember(true,true,300,59));check(CompatibilityPlanner.mayRemember(true,true,300,60));
  System.out.println("Compatibility policy tests passed");
 }
}
