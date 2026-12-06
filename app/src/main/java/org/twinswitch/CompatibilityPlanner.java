package org.twinswitch;
import java.util.*;
/** Pure policy: candidates are not proof of driver availability or game compatibility. */
public final class CompatibilityPlanner {
 public static final String STOCK="stock-balanced", SAFE="stock-safe", TURNIP="turnip-balanced", TURNIP_SAFE="turnip-safe";
 public static List<String> candidates(boolean automatic, boolean turnipAvailable, String lastGood, String manual) {
  List<String> allowed=new ArrayList<>(Arrays.asList(STOCK,SAFE));
  if(turnipAvailable) allowed.addAll(Arrays.asList(TURNIP,TURNIP_SAFE));
  if(!automatic) return Collections.singletonList(allowed.contains(manual)?manual:STOCK);
  LinkedHashSet<String> ordered=new LinkedHashSet<>();
  if(allowed.contains(lastGood))ordered.add(lastGood);
  ordered.add(STOCK); if(turnipAvailable)ordered.add(TURNIP); ordered.add(SAFE); if(turnipAvailable)ordered.add(TURNIP_SAFE);
  return new ArrayList<>(ordered);
 }
 public static boolean mayRetry(String failure, int attempted, int total){return attempted>=1 && attempted<total && ("driver_init".equals(failure)||"device_lost".equals(failure)||"shader_failure".equals(failure));}
 public static boolean mayRemember(boolean realGame, boolean cleanExit, long renderedFrames, long elapsedSeconds){return realGame&&cleanExit&&renderedFrames>=300&&elapsedSeconds>=60;}
 public static String label(String p){switch(p){case STOCK:return "System Vulkan / balanced";case SAFE:return "System Vulkan / conservative";case TURNIP:return "Turnip Vulkan / balanced";case TURNIP_SAFE:return "Turnip Vulkan / conservative";default:return "Unknown";}}
}
