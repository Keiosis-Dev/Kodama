package org.twinswitch;
import java.util.*;
public class test_frame_sync {
 static void check(boolean b){if(!b)throw new AssertionError();}
 static byte[] input(int frame,int buttons){return new FrameSync.Input(frame,buttons,Short.MIN_VALUE,Short.MAX_VALUE).encode();}
 public static void main(String[] args){
  FrameSync s=new FrameSync(9,3);
  check(s.submit(9,input(1,1))==FrameSync.Result.ACCEPTED);
  check(s.submit(3,input(1,2))==FrameSync.Result.ACCEPTED&&s.poll()==null);
  check(s.submit(8,input(0,1))==FrameSync.Result.UNKNOWN);
  check(s.submit(9,null)==FrameSync.Result.INVALID);
  check(s.submit(9,new byte[13])==FrameSync.Result.INVALID);
  byte[] negative=input(0,1);negative[0]=(byte)255;check(s.submit(9,negative)==FrameSync.Result.INVALID);
  check(s.submit(9,input(32,1))==FrameSync.Result.TOO_FAR);
  check(s.submit(9,input(0,-1))==FrameSync.Result.ACCEPTED);
  check(s.submit(9,input(0,-1))==FrameSync.Result.DUPLICATE&&s.poll()==null);
  check(s.submit(3,input(0,2))==FrameSync.Result.ACCEPTED);
  Map<Integer,FrameSync.Input> a=s.poll();check(a!=null&&new ArrayList<>(a.keySet()).equals(Arrays.asList(3,9)));
  check(a.get(9).buttons==-1&&a.get(9).x==Short.MIN_VALUE&&a.get(9).y==Short.MAX_VALUE);
  try{a.clear();throw new AssertionError();}catch(UnsupportedOperationException expected){}
  check(s.submit(3,input(0,2))==FrameSync.Result.STALE);
  check(s.poll().get(3).frame==1&&s.nextFrame()==2&&s.poll()==null);
  for(int frame=2;frame<34;frame++)check(s.submit(9,input(frame,4))==FrameSync.Result.ACCEPTED);
  check(s.submit(9,input(34,4))==FrameSync.Result.TOO_FAR);
  check(s.submit(9,input(2,5))==FrameSync.Result.CONFLICT&&s.failed()&&s.poll()==null);
  check(s.submit(3,input(2,4))==FrameSync.Result.CONFLICT);
  try{new FrameSync(1,1);throw new AssertionError();}catch(IllegalArgumentException expected){}
  try{new FrameSync(0,1);throw new AssertionError();}catch(IllegalArgumentException expected){}
  try{new FrameSync(1);throw new AssertionError();}catch(IllegalArgumentException expected){}
  System.out.println("PASS fixed-roster input frame synchronization");
 }
}
