package org.twinswitch;
import java.io.IOException;
import java.util.Arrays;
final class GuestRoomDiagnostic {
 static native byte[] guestPacket(byte[] data,int sender);
 static void roundTrip() throws IOException {
  try(LocalRoom room=new LocalRoom();LocalRoom.Client a=new LocalRoom.Client(room.port(),room.invitation());LocalRoom.Client b=new LocalRoom.Client(room.port(),room.invitation())){
   exchange(a,b,new byte[]{0,1,-1,42});byte[] max=new byte[LocalRoom.MAX_PAYLOAD];for(int i=0;i<max.length;i++)max[i]=(byte)i;exchange(b,a,max);
  }
 }
 static void synchronize() throws IOException {
  try(LocalRoom room=new LocalRoom();LocalRoom.Client a=new LocalRoom.Client(room.port(),room.invitation());LocalRoom.Client b=new LocalRoom.Client(room.port(),room.invitation());LocalRoom.Client c=new LocalRoom.Client(room.port(),room.invitation());LocalRoom.Client d=new LocalRoom.Client(room.port(),room.invitation())){
   LocalRoom.Client[] peers={a,b,c,d};int[] ids={a.id,b.id,c.id,d.id};FrameSync[] barriers=new FrameSync[4];
   for(int i=0;i<4;i++)barriers[i]=new FrameSync(ids);
   // Deliver future frame first: no peer may advance until frame zero is complete.
   for(int frame=1;frame>=0;frame--){
    for(int i=0;i<4;i++){
     byte[] data=new FrameSync.Input(frame,i+1,(short)(i*100),(short)-i).encode();
     byte[] outgoing=guestPacket(data,0);if(!Arrays.equals(data,outgoing))throw new IOException("Input bridge mismatch");
     peers[i].send(outgoing);
     for(int j=0;j<4;j++){
      byte[] incoming=data;
      if(j!=i){LocalRoom.Frame f=peers[j].receive();if(f.sender!=ids[i])throw new IOException("Sender mismatch");incoming=guestPacket(f.payload,f.sender);}
      if(barriers[j].submit(ids[i],incoming)!=FrameSync.Result.ACCEPTED)throw new IOException("Input rejected");
     }
    }
    if(frame==1)for(FrameSync barrier:barriers)if(barrier.poll()!=null)throw new IOException("Skipped frame");
   }
   for(FrameSync barrier:barriers){
    for(int frame=0;frame<2;frame++){
     java.util.Map<Integer,FrameSync.Input> batch=barrier.poll();if(batch==null||batch.size()!=4)throw new IOException("Missing synchronized frame");
     for(int i=0;i<4;i++)if(!new FrameSync.Input(frame,i+1,(short)(i*100),(short)-i).same(batch.get(ids[i])))throw new IOException("Input mismatch");
    }
    if(barrier.nextFrame()!=2||barrier.poll()!=null)throw new IOException("Frame counter mismatch");
   }
  }
 }
 private static void exchange(LocalRoom.Client from,LocalRoom.Client to,byte[] original)throws IOException{
  byte[] outbound=guestPacket(original,0);if(!Arrays.equals(original,outbound))throw new IOException("Guest send mismatch");from.send(outbound);LocalRoom.Frame f=to.receive();if(f.sender!=from.id||!Arrays.equals(original,guestPacket(f.payload,f.sender)))throw new IOException("Guest receive mismatch");
 }
}
