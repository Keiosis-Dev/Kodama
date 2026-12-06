package org.twinswitch;
import java.io.*;import java.nio.*;import java.nio.file.*;import java.nio.charset.StandardCharsets;import java.util.Arrays;
public class test_package_boot {
 static void check(boolean b){if(!b)throw new AssertionError();}
 static byte[] pack(String[] names,byte[][] data){
  byte[] strings=(String.join("\0",names)+"\0").getBytes(StandardCharsets.UTF_8);int total=16+24*names.length+strings.length;for(byte[] d:data)total+=d.length;
  ByteBuffer b=ByteBuffer.allocate(total).order(ByteOrder.LITTLE_ENDIAN);b.putInt(0x30534650).putInt(names.length).putInt(strings.length).putInt(0);int offset=0,p=0;
  for(int i=0;i<names.length;i++){b.putLong(offset).putLong(data[i].length).putInt(p).putInt(0);offset+=data[i].length;p+=names[i].getBytes(StandardCharsets.UTF_8).length+1;}b.put(strings);for(byte[] d:data)b.put(d);return b.array();
 }
 static byte[] read(byte[] b,long size)throws IOException{return PackageInspector.readStandalone(new ByteArrayInputStream(b),size);}
 static void bad(byte[] b,long size)throws Exception{try{read(b,size);throw new AssertionError("Accepted malformed package");}catch(IOException expected){}}
 public static void main(String[] args)throws Exception{
  System.load(args[0]);byte[] nro=Files.readAllBytes(Paths.get("samples/kodama_cpu_test.nro"));
  byte[] sample=Files.readAllBytes(Paths.get("samples/kodama_package_test.nsp"));check(Arrays.equals(read(sample,sample.length),nro));
  byte[] f=pack(new String[]{"prefix.dat","test.nro","tail.dat"},new byte[][]{new byte[137],nro,new byte[9]});
  check(Arrays.equals(read(f,f.length),nro));check(Arrays.equals(read(f,-1),nro));String r=ExecutableDiagnostic.runNative(read(f,f.length));check(r.startsWith("Guest halted")&&r.contains("X0: 0x2d"));
  bad(Arrays.copyOf(f,f.length-10),-1);bad(f,f.length-1);
  bad(pack(new String[]{"game.nca"},new byte[][]{nro}),-1);
  bad(pack(new String[]{"a.nro","b.nro"},new byte[][]{nro,nro}),-1);
  bad(pack(new String[]{"test.nso"},new byte[][]{nro}),-1);
  byte[] oversized=pack(new String[]{"test.nro"},new byte[][]{nro});ByteBuffer.wrap(oversized).order(ByteOrder.LITTLE_ENDIAN).putLong(24,ExecutableDiagnostic.MAX_BYTES+1L);bad(oversized,-1);
  byte[] distant=pack(new String[]{"test.nro"},new byte[][]{nro});ByteBuffer.wrap(distant).order(ByteOrder.LITTLE_ENDIAN).putLong(16,32L*1024*1024+1);bad(distant,-1);
  byte[] nso={'N','S','O','0',1,2,3,4};check(Arrays.equals(read(pack(new String[]{"test.nso"},new byte[][]{nso}),-1),nso));
  Thread.currentThread().interrupt();bad(f,-1);Thread.interrupted();
  System.out.println("PASS package entry extraction and native boot (synthetic NRO, X0=45)");
 }
}
