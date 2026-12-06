package org.twinswitch;
import java.io.*;
import java.nio.file.*;
import java.util.*;

public class test_player_profiles {
 static void check(boolean ok){if(!ok)throw new AssertionError();}
 static void rejected(IOAction a)throws Exception{try{a.run();throw new AssertionError("expected rejection");}catch(IOException expected){}}
 interface IOAction{void run()throws Exception;}
 static byte[] backup(LocalGameStore s,String game)throws IOException{ByteArrayOutputStream out=new ByteArrayOutputStream();s.exportSave(game,out);return out.toByteArray();}
 static void counter(LocalGameStore s,byte[] p,int n)throws Exception{check(s.runGuestSave("same-game",p,ExecutableDiagnostic::runWithSave).contains("X0: 0x"+Integer.toHexString(n)+"\n"));}
 public static void main(String[] args)throws Exception{
  System.load(args[0]);Path root=Files.createTempDirectory("kodama-profiles");
  try{
   LocalGameStore legacy=new LocalGameStore(root.toFile());byte[] p=Files.readAllBytes(Paths.get("samples/kodama_save_test.nro"));
   legacy.importSave("same-game",new ByteArrayInputStream(new byte[]{11}));counter(legacy,p,1);
   legacy.writeLibrary("folder",Collections.singletonMap("same-game","game.nro"));
   PlayerProfiles profiles=new PlayerProfiles(root.toFile());check(profiles.activeId().equals(PlayerProfiles.DEFAULT));check(Arrays.equals(backup(profiles.activeStore(),"same-game"),new byte[]{11}));counter(profiles.activeStore(),p,2);
   LocalGameStore captured=profiles.activeStore();String second=profiles.create("Second player");check(!profiles.activeStore().hasSave("same-game"));counter(profiles.activeStore(),p,1);
   profiles.activeStore().importSave("same-game",new ByteArrayInputStream(new byte[]{22}));
   check(Arrays.equals(backup(captured,"same-game"),new byte[]{11}));counter(captured,p,3);
   final PlayerProfiles initial=profiles;rejected(()->initial.create("SECOND PLAYER"));rejected(()->initial.create(" "));rejected(()->initial.create("bad\nname"));rejected(()->initial.select("../default"));check(initial.activeId().equals(second));
   profiles=new PlayerProfiles(root.toFile());check(profiles.activeId().equals(second));check(profiles.list().size()==2);check(Arrays.equals(backup(profiles.activeStore(),"same-game"),new byte[]{22}));counter(profiles.activeStore(),p,2);
   profiles.select(PlayerProfiles.DEFAULT);counter(profiles.activeStore(),p,4);check(legacy.readLibrary("folder").size()==1);
   profiles.select(second);counter(profiles.activeStore(),p,3);
   // Corrupt current save for second player only, retain its own previous generation.
   Path secondRoot=root.resolve("profiles").resolve(second);Path current;try(java.util.stream.Stream<Path> files=Files.list(secondRoot.resolve("guest-saves-v2"))){current=files.findFirst().orElseThrow();}Files.write(current,new byte[]{1});
   check(profiles.activeStore().runGuestSave("same-game",p,ExecutableDiagnostic::runWithSave).contains("recovered previous valid save"));
   profiles.select(PlayerProfiles.DEFAULT);counter(profiles.activeStore(),p,5);
   Path registry=root.resolve("player-profiles-v1");Files.write(registry,new byte[]{1,2});rejected(()->new PlayerProfiles(root.toFile()));check(Arrays.equals(backup(legacy,"same-game"),new byte[]{11}));check(Arrays.equals(backup(captured,"same-game"),new byte[]{11}));
   System.out.println("PASS local player identities, restart, legacy migration, separate native guest saves, backup isolation, captured ownership, recovery, invalid registry rejection");
  }finally{try(java.util.stream.Stream<Path> paths=Files.walk(root)){for(Path path:(Iterable<Path>)paths.sorted(Comparator.reverseOrder())::iterator)Files.deleteIfExists(path);}}
 }
}
