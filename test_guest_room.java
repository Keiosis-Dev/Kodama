package org.twinswitch;
public class test_guest_room {
 public static void main(String[] args)throws Exception{
  System.load(args[0]);GuestRoomDiagnostic.roundTrip();GuestRoomDiagnostic.synchronize();
  if(GuestRoomDiagnostic.guestPacket(null,0)!=null||GuestRoomDiagnostic.guestPacket(new byte[0],0)!=null||GuestRoomDiagnostic.guestPacket(new byte[4097],0)!=null||GuestRoomDiagnostic.guestPacket(new byte[]{1},-1)!=null)throw new AssertionError();
  System.out.println("PASS guest IPC / JNI / loopback relay integration");
 }
}
