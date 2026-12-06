package org.twinswitch;
import java.io.*;
import java.nio.file.*;
import java.util.*;
public class test_local_game_store {
 static void check(boolean ok){if(!ok)throw new AssertionError();}
 static void fail(IOAction action)throws Exception{try{action.run();throw new AssertionError("expected failure");}catch(IOException expected){}}
 interface IOAction {void run()throws Exception;}
 static byte[] read(LocalGameStore s,String game)throws Exception{ByteArrayOutputStream out=new ByteArrayOutputStream();s.exportSave(game,out);return out.toByteArray();}
 public static void main(String[] args)throws Exception{
  Path p=Files.createTempDirectory("kodama-store");try{
   String folder="content://tree/primary:Games", a="content://game/a", b="content://game/b";
   LocalGameStore s=new LocalGameStore(p.toFile());Map<String,String> entries=new HashMap<>();entries.put(a,"Same.nsp");entries.put(b,"Same.nsp");
   check(s.readLibrary(folder).isEmpty());s.writeLibrary(folder,entries);s=new LocalGameStore(p.toFile());check(s.readLibrary(folder).equals(entries));check(s.readLibrary("other").isEmpty());
   LocalGameStore store=s;Map<String,String> bad=new HashMap<>(entries);bad.put("bad","not-a-game.txt");fail(()->store.writeLibrary(folder,bad));check(s.readLibrary(folder).equals(entries));
   entries.remove(a);s.writeLibrary(folder,entries);check(s.readLibrary(folder).equals(entries));
   byte[] original={0,1,2,3,-1};s.importSave(a,new ByteArrayInputStream(original));s.importSave(b,new ByteArrayInputStream(new byte[]{9}));
   s=new LocalGameStore(p.toFile());check(s.hasSave(a)&&s.saveSize(a)==5&&Arrays.equals(original,read(s,a)));check(Arrays.equals(new byte[]{9},read(s,b)));
   fail(()->store.importSave(a,new ByteArrayInputStream(new byte[0])));
   fail(()->store.importSave(a,new InputStream(){public int read()throws IOException{throw new IOException("interrupted");}}));
   fail(()->store.importSave(a,new InputStream(){long left=LocalGameStore.MAX_SAVE_BYTES+1;public int read(){if(left==0)return -1;left--;return 1;}public int read(byte[] dest,int off,int len){if(left==0)return -1;int n=(int)Math.min(left,len);Arrays.fill(dest,off,off+n,(byte)1);left-=n;return n;}}));
   check(Arrays.equals(original,read(s,a)));fail(()->store.exportSave("missing",new ByteArrayOutputStream()));
   s.forgetLibrary(folder);check(s.readLibrary(folder).isEmpty());check(Arrays.equals(original,read(s,a)));
   check(LocalGameStore.key("../../escape").matches("[0-9a-f]{64}"));
   s.writeLibrary(folder,entries);Files.write(p.resolve("library").resolve(LocalGameStore.key(folder)),new byte[]{1,2});fail(()->store.readLibrary(folder));
   System.out.println("PASS persistent library, isolated save backups, failed imports, limits, and cache validation");
  }finally{try(java.util.stream.Stream<Path> paths=Files.walk(p)){for(Path f:(Iterable<Path>)paths.sorted(Comparator.reverseOrder())::iterator)Files.delete(f);}}
 }
}
