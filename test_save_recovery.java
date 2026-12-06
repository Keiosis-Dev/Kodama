package org.twinswitch;
import java.io.*;
import java.nio.file.*;
import java.util.*;
public class test_save_recovery {
 static void check(boolean b){if(!b)throw new AssertionError();}
 static Path only(Path dir)throws IOException{try(java.util.stream.Stream<Path> p=Files.list(dir)){return p.findFirst().orElseThrow();}}
 public static void main(String[] args)throws Exception{
  System.load(args[0]); Path root=Files.createTempDirectory("kodama-recovery");
  try{
   byte[] program=Files.readAllBytes(Paths.get("samples/kodama_save_test.nro")); String id="game";
   LocalGameStore s=new LocalGameStore(root.toFile());
   check(s.runGuestSave(id,program,ExecutableDiagnostic::runWithSave).contains("X0: 0x1\n"));
   check(s.runGuestSave(id,program,ExecutableDiagnostic::runWithSave).contains("X0: 0x2\n"));
   Path active=only(root.resolve("guest-saves-v2")), previous=only(root.resolve("guest-saves-previous"));
   byte[] good=Files.readAllBytes(active), bad=good.clone();bad[bad.length-1]^=1;Files.write(active,bad);
   s=new LocalGameStore(root.toFile());String report=s.runGuestSave(id,program,ExecutableDiagnostic::runWithSave);
   check(report.contains("recovered previous valid save")&&report.contains("X0: 0x2\n"));
   check(Arrays.equals(good,Files.readAllBytes(active)));
   Files.write(active,new byte[]{1,2});Files.write(previous,new byte[]{3});
   try{s.runGuestSave(id,program,(p,i,o)->{throw new AssertionError("must not run");});throw new AssertionError("expected failure");}catch(IOException e){check(e.getMessage().contains("No valid guest save"));}
   check(Arrays.equals(Files.readAllBytes(active),new byte[]{1,2})&&Arrays.equals(Files.readAllBytes(previous),new byte[]{3}));
   // Legacy migration keeps original raw file and makes a checked active copy.
   Files.delete(active);Files.delete(previous);Path legacy=root.resolve("guest-saves").resolve(active.getFileName());Files.createDirectories(legacy.getParent());Files.write(legacy,new byte[]{5,0,0,0,0,0,0,0});
   report=s.runGuestSave(id,program,ExecutableDiagnostic::runWithSave);check(report.contains("Legacy guest save loaded")&&report.contains("X0: 0x6\n"));check(Files.readAllBytes(legacy)[0]==5);
   // Interrupted backup import must retain old bytes, even when the source returns data.
   s.importSave(id,new ByteArrayInputStream(new byte[]{42}));
   try{s.importSave(id,new InputStream(){public int read(){Thread.currentThread().interrupt();return 7;}public int read(byte[] b,int off,int len){Thread.currentThread().interrupt();b[off]=7;return 1;}});throw new AssertionError("expected cancellation");}catch(InterruptedIOException expected){}finally{Thread.interrupted();}
   ByteArrayOutputStream out=new ByteArrayOutputStream();s.exportSave(id,out);check(Arrays.equals(out.toByteArray(),new byte[]{42}));
   System.out.println("PASS save checksum, previous-generation recovery, double-corruption refusal, legacy migration, interrupted backup import");
  }finally{try(java.util.stream.Stream<Path> paths=Files.walk(root)){for(Path p:(Iterable<Path>)paths.sorted(Comparator.reverseOrder())::iterator)Files.deleteIfExists(p);}}
 }
}
