package org.twinswitch;
import java.io.*;
import java.util.*;
public class test_room {
    static void check(boolean v){if(!v)throw new AssertionError();}
    static void reject(int port,byte[] token)throws Exception{try(LocalRoom.Client ignored=new LocalRoom.Client(port,token)){throw new AssertionError("Unexpected admission");}catch(IOException expected){}}
    static void frame(LocalRoom.Client c,int sender,byte[] data)throws Exception{LocalRoom.Frame f=c.receive();check(f.sender==sender&&Arrays.equals(f.payload,data));}
    public static void main(String[] args)throws Exception{
        LocalRoom.roundTrip();
        try(LocalRoom room=new LocalRoom()){
            byte[] code=room.invitation(),wrong=code.clone();wrong[0]^=1;reject(room.port(),wrong);check(Arrays.equals(code,room.invitation()));
            try(LocalRoom.Client a=new LocalRoom.Client(room.port(),code);LocalRoom.Client b=new LocalRoom.Client(room.port(),code);LocalRoom.Client c=new LocalRoom.Client(room.port(),code);LocalRoom.Client d=new LocalRoom.Client(room.port(),code)){
                check(new HashSet<>(Arrays.asList(a.id,b.id,c.id,d.id)).size()==4);reject(room.port(),code);
                byte[] data=new byte[LocalRoom.MAX_PAYLOAD];new Random(4).nextBytes(data);a.send(data);frame(b,a.id,data);frame(c,a.id,data);frame(d,a.id,data);
                byte[] reply={99};b.send(reply);frame(a,b.id,reply);frame(c,b.id,reply);frame(d,b.id,reply);
                try{a.send(new byte[0]);throw new AssertionError();}catch(IllegalArgumentException expected){}
                try{a.send(new byte[LocalRoom.MAX_PAYLOAD+1]);throw new AssertionError();}catch(IllegalArgumentException expected){}
                d.out.writeInt(Integer.MAX_VALUE);d.out.flush();check(d.in.read()==-1);
                a.send(reply);frame(b,a.id,reply);frame(c,a.id,reply);
                try(LocalRoom.Client e=new LocalRoom.Client(room.port(),code)){check(e.id>d.id);e.send(data);frame(a,e.id,data);frame(b,e.id,data);frame(c,e.id,data);}
                room.close();check(a.in.read()==-1);
            }
        }
        System.out.println("PASS private loopback room relay");
    }
}
