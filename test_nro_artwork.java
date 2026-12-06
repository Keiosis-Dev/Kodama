package org.twinswitch;
import java.nio.*;import java.nio.charset.StandardCharsets;import java.io.*;import java.util.*;
public class test_nro_artwork {
 static void check(boolean ok){if(!ok)throw new AssertionError();}
 static void magic(byte[] b,int p,String s){System.arraycopy(s.getBytes(StandardCharsets.US_ASCII),0,b,p,4);}
 static NroArtwork read(byte[] b)throws IOException{return NroArtwork.read((p,n)->{if(p<0||p+n>b.length)throw new EOFException();return Arrays.copyOfRange(b,(int)p,(int)p+n);},b.length);}
 static void bad(byte[] b)throws Exception{try{read(b);throw new AssertionError("accepted malformed metadata");}catch(IOException expected){}}
 public static void main(String[] args)throws Exception{
  int base=128,icon=56,nacp=64;byte[] b=new byte[base+nacp+0x4000];ByteBuffer w=ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN);
  magic(b,16,"NRO0");w.putInt(24,base);magic(b,base,"ASET");w.putLong(base+8,icon).putLong(base+16,4).putLong(base+24,nacp).putLong(base+32,0x4000);
  b[base+icon]=(byte)255;b[base+icon+1]=(byte)216;b[base+icon+2]=(byte)255;b[base+icon+3]=(byte)217;
  byte[] t="Kodama homebrew".getBytes(StandardCharsets.UTF_8);System.arraycopy(t,0,b,base+nacp,t.length);
  NroArtwork a=read(b);check(a.title.equals("Kodama homebrew")&&a.jpeg.length==4);
  check(read(Arrays.copyOf(b,base)).jpeg==null);bad(Arrays.copyOf(b,b.length-1));
  w.putLong(base+8,Long.MAX_VALUE);bad(b);w.putLong(base+8,nacp);bad(b);w.putLong(base+8,icon);
  w.putLong(base+16, NroArtwork.MAX_ICON+1);bad(b);w.putLong(base+16,4);
  b[base+icon]=0;check(read(b).jpeg==null);w.putLong(base+16,0);check(read(b).title.equals("Kodama homebrew"));
  w.putLong(base+32,1);bad(b);w.putLong(base+32,0);check(read(b).title.isEmpty());
  w.putInt(24,-1);bad(b);
  System.out.println("PASS NRO artwork metadata, empty assets, truncated ranges, overlap and size limits");
 }
}
