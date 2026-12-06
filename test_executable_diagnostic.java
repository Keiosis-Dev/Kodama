package org.twinswitch;
import java.io.*;
public class test_executable_diagnostic {
 static void check(boolean b){if(!b)throw new AssertionError();}
 static void reject(InputStream in)throws Exception{try{ExecutableDiagnostic.readBounded(in);throw new AssertionError();}catch(IOException expected){}}
 static void put(byte[] f,int p,int n){for(int i=0;i<4;i++)f[p+i]=(byte)(n>>>(8*i));}
 public static void main(String[] args)throws Exception{
  System.load(args[0]);
  byte[] f=new byte[0xa0];put(f,0,0x14000020);put(f,0x10,0x304f524e);put(f,0x18,0xa0);put(f,0x24,0x90);put(f,0x28,0x90);put(f,0x2c,8);put(f,0x30,0x98);put(f,0x34,8);put(f,0x38,16);put(f,0x80,0xd2800540);put(f,0x84,0x91000c00);put(f,0x88,0xd40000e1);
  check(java.util.Arrays.equals(f,ExecutableDiagnostic.readBounded(new ByteArrayInputStream(f))));
  String s=ExecutableDiagnostic.runNative(f);check(s.startsWith("Guest halted")&&s.contains("X0: 0x2d"));
  check(ExecutableDiagnostic.runNative(new byte[0]).startsWith("Loader rejected"));check(ExecutableDiagnostic.runNative(null).contains("No executable"));
  check(ExecutableDiagnostic.readBounded(new ByteArrayInputStream(new byte[ExecutableDiagnostic.MAX_BYTES])).length==ExecutableDiagnostic.MAX_BYTES);
  reject(new ByteArrayInputStream(new byte[ExecutableDiagnostic.MAX_BYTES+1]));reject(null);
  Thread.currentThread().interrupt();reject(new ByteArrayInputStream(f));Thread.interrupted();
  check(ExecutableDiagnostic.runNative(new byte[ExecutableDiagnostic.MAX_BYTES+1]).contains("size limit"));
  System.out.println("PASS bounded file read and executable JNI diagnostic");
 }
}
