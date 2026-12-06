package org.twinswitch;
import java.util.*;
/** Android-independent input normalization and stable four-player slot assignment. */
public final class ControllerInput {
 public enum Kind { XBOX, PLAYSTATION, NINTENDO, GENERIC }
 public static Kind kind(int vendor,String name){
  String n=name==null?"":name.toLowerCase(Locale.ROOT);
  if(vendor==0x045e||n.contains("xbox")||n.contains("x-box"))return Kind.XBOX;
  if(vendor==0x057e||n.contains("joy-con")||n.contains("joy con")||n.contains("switch pro")||n.contains("switch 2 pro")||n.contains("nintendo")||n.equals("pro controller"))return Kind.NINTENDO;
  if(vendor==0x054c||n.contains("dualsense")||n.contains("dualshock"))return Kind.PLAYSTATION;
  return Kind.GENERIC;
 }
 /** Existing slots never move; order only applies to newly available slots. */
 public static int priority(Kind kind){switch(kind){case XBOX:return 0;case NINTENDO:return 1;case GENERIC:return 2;default:return 3;}}
 private static float unit(float v){return Float.isFinite(v)?Math.max(0,Math.min(1,v)):0;}
 public static float stick(float raw,float min,float max,float dead){
  if(!Float.isFinite(raw)||!Float.isFinite(min)||!Float.isFinite(max)||min>=max)return 0;
  float center=min<0&&max>0?0:min+(max-min)/2;
  float v=raw>=center?unit((raw-center)/(max-center)):-unit((center-raw)/(center-min));
  float d=Math.min(.95f,unit(dead));float m=Math.abs(v);return m<=d?0:Math.copySign((m-d)/(1-d),v);
 }
 public static float trigger(float raw,float min,float max){return !Float.isFinite(min)||!Float.isFinite(max)||max<=min?0:unit((raw-min)/(max-min));}
 public static String face(int index,boolean xbox){return (xbox?new String[]{"A","B","X","Y"}:new String[]{"B","A","Y","X"})[index];}
 public static final class Slots {
  private final int[] ids={-1,-1,-1,-1};
  public int connect(int id){if(id<0)return -1;int old=slot(id);if(old>=0)return old;for(int i=0;i<ids.length;i++)if(ids[i]<0){ids[i]=id;return i;}return -1;}
  public int slot(int id){if(id<0)return -1;for(int i=0;i<ids.length;i++)if(ids[i]==id)return i;return -1;}
  public void disconnect(int id){int i=slot(id);if(i>=0)ids[i]=-1;}
  public int count(){int n=0;for(int id:ids)if(id>=0)n++;return n;}
 }
}
