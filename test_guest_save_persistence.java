package org.twinswitch;
import java.io.*;
import java.nio.file.*;
import java.util.*;
public class test_guest_save_persistence {
 static void check(boolean b){if(!b)throw new AssertionError();}
 static void expectFailure(Throwing action)throws Exception{try{action.run();throw new AssertionError("Expected failure");}catch(IOException expected){}}
 interface Throwing{void run()throws Exception;}
 public static void main(String[] args)throws Exception{
  System.load(args[0]);Path root=Files.createTempDirectory("kodama-guest-save");
  try{
   byte[] program=Files.readAllBytes(Paths.get("samples/kodama_save_test.nro"));
   LocalGameStore store=new LocalGameStore(root.toFile());
   String id="content://game/first";
   check(store.runGuestSave(id,program,ExecutableDiagnostic::runWithSave).contains("X0: 0x1\n"));
   LocalGameStore reopened=new LocalGameStore(root.toFile());
   String result=reopened.runGuestSave(id,program,ExecutableDiagnostic::runWithSave);check(result.contains("X0: 0x2\n")&&result.contains("loaded 8 bytes"));
   check(reopened.runGuestSave("content://game/second",program,ExecutableDiagnostic::runWithSave).contains("X0: 0x1\n"));
   byte[] changed=program.clone();changed[changed.length-1]=1;
   check(reopened.runGuestSave(id,changed,ExecutableDiagnostic::runWithSave).contains("X0: 0x1\n"));
   expectFailure(()->reopened.runGuestSave(id,program,(p,s,o)->{o[0]=new byte[]{99};return "Execution stopped\n";}));
   expectFailure(()->reopened.runGuestSave(id,program,(p,s,o)->{o[0]=new byte[LocalGameStore.MAX_GUEST_SAVE+1];return "Guest halted\n";}));
   try{expectFailure(()->reopened.runGuestSave(id,program,(p,s,o)->{String r=ExecutableDiagnostic.runWithSave(p,s,o);Thread.currentThread().interrupt();return r;}));}finally{Thread.interrupted();}
   check(reopened.runGuestSave(id,program,ExecutableDiagnostic::runWithSave).contains("X0: 0x3\n"));
   reopened.importSave(id,new ByteArrayInputStream(new byte[]{42}));ByteArrayOutputStream backup=new ByteArrayOutputStream();reopened.exportSave(id,backup);check(Arrays.equals(backup.toByteArray(),new byte[]{42}));
   check(reopened.runGuestSave(id,program,ExecutableDiagnostic::runWithSave).contains("X0: 0x4\n"));
   byte[][] output={new byte[]{12}};check(ExecutableDiagnostic.runWithSave(program,new byte[LocalGameStore.MAX_GUEST_SAVE+1],output).contains("limit")&&output[0]==null);
   check(!ExecutableDiagnostic.runNative(program).startsWith("Guest halted"));
   System.out.println("PASS native guest counter persisted across store reopen, isolation, cancellation and failed commit rollback");
  }finally{try(java.util.stream.Stream<Path> paths=Files.walk(root)){for(Path p:(Iterable<Path>)paths.sorted(Comparator.reverseOrder())::iterator)Files.deleteIfExists(p);}}
 }
}
