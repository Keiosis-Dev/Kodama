package org.twinswitch;
import java.io.*;import java.nio.*;import java.nio.charset.StandardCharsets;
public class test_package {
 static byte[] fixture(){byte[] names="a.nca\0b.ncz\0".getBytes(StandardCharsets.UTF_8);ByteBuffer b=ByteBuffer.allocate(16+48+names.length+12).order(ByteOrder.LITTLE_ENDIAN);b.put("PFS0".getBytes(StandardCharsets.US_ASCII)).putInt(2).putInt(names.length).putInt(0);b.putLong(0).putLong(5).putInt(0).putInt(0);b.putLong(5).putLong(7).putInt(6).putInt(0);b.put(names);return b.array();}
 static String check(byte[] b,long size)throws IOException{return PackageInspector.inspect(new ByteArrayInputStream(b),size);}
 static void bad(byte[] b,long size)throws Exception{try{check(b,size);throw new AssertionError("Accepted malformed input");}catch(IOException expected){}}
 static void require(boolean b){if(!b)throw new AssertionError();}
 public static void main(String[] args)throws Exception{
 byte[] f=fixture();require(check(f,f.length).contains("NCA: 1 | NCZ: 1"));require(check(f,-1).contains("length unavailable"));bad(f,f.length-1);bad(java.util.Arrays.copyOf(f,22),-1);
 byte[] x=fixture();ByteBuffer.wrap(x).order(ByteOrder.LITTLE_ENDIAN).putInt(4,Integer.MAX_VALUE);bad(x,-1);
 x=fixture();ByteBuffer.wrap(x).order(ByteOrder.LITTLE_ENDIAN).putLong(40,4);bad(x,-1);
 x=fixture();ByteBuffer.wrap(x).order(ByteOrder.LITTLE_ENDIAN).putLong(16,Long.MAX_VALUE);bad(x,-1);
 x=fixture();ByteBuffer.wrap(x).order(ByteOrder.LITTLE_ENDIAN).putInt(56,0);bad(x,-1);
 x=fixture();x[64]='/';bad(x,-1);x=new byte[260];System.arraycopy("HEAD".getBytes(StandardCharsets.US_ASCII),0,x,256,4);require(check(x,x.length).startsWith("XCI cartridge header"));x[256]=0;require(check(x,x.length).startsWith("Unrecognized"));
 System.out.println("PASS package inspection metadata and malformed input tests");
 }
}
