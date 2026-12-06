package org.twinswitch;
import java.io.*;
import java.net.*;
import java.security.*;
import java.util.*;
import java.util.concurrent.*;

/** Loopback-only diagnostic relay. Not a console wireless protocol or online service. */
final class LocalRoom implements Closeable {
    static final int MAGIC=0x4a565231, MAX_PAYLOAD=4096, MAX_MEMBERS=4, TIMEOUT=3000;
    private final byte[] token=new byte[16];
    private final ServerSocket listener;
    private final Object lock=new Object();
    private final Set<Socket> sockets=new HashSet<>();
    private final Map<Integer,Peer> peers=new HashMap<>();
    private final ThreadPoolExecutor workers=new ThreadPoolExecutor(0,8,30,TimeUnit.SECONDS,new SynchronousQueue<>());
    private boolean closed;
    private int nextId=1;
    LocalRoom() throws IOException {
        new SecureRandom().nextBytes(token);
        listener=new ServerSocket();
        try { listener.bind(new InetSocketAddress(InetAddress.getLoopbackAddress(),0),8); }
        catch(IOException e){listener.close();throw e;}
        new Thread(this::acceptLoop,"Kodama-room-accept").start();
    }
    int port(){return listener.getLocalPort();}
    byte[] invitation(){return token.clone();}
    private void acceptLoop(){
        try {while(true){
            Socket s=listener.accept();
            synchronized(lock){
                if(closed){quiet(s);return;}
                sockets.add(s);
                try {workers.execute(()->serve(s));}
                catch(RejectedExecutionException e){sockets.remove(s);quiet(s);}
            }
        }}catch(IOException e){close();}
    }
    private static final class Peer {
        final int id; final Socket socket; final DataOutputStream out;
        Peer(int id,Socket socket,DataOutputStream out){this.id=id;this.socket=socket;this.out=out;}
        synchronized void deliver(int from,byte[] data)throws IOException{out.writeInt(from);out.writeInt(data.length);out.write(data);out.flush();}
    }
    private void serve(Socket s){
        Peer peer=null;
        try {
            s.setSoTimeout(TIMEOUT);s.setTcpNoDelay(true);
            DataInputStream in=new DataInputStream(s.getInputStream());DataOutputStream out=new DataOutputStream(s.getOutputStream());
            int magic=in.readInt();byte[] provided=new byte[16];in.readFully(provided);
            synchronized(lock){
                if(closed||magic!=MAGIC||!MessageDigest.isEqual(token,provided)||peers.size()>=MAX_MEMBERS||nextId==Integer.MAX_VALUE){out.writeInt(0);out.flush();return;}
                int id=nextId++;out.writeInt(id);out.flush();peer=new Peer(id,s,out);peers.put(id,peer);
            }
            while(true){
                int length=in.readInt();if(length<1||length>MAX_PAYLOAD)throw new IOException("Invalid frame");
                byte[] data=new byte[length];in.readFully(data);
                List<Peer> targets;synchronized(lock){targets=new ArrayList<>(peers.values());}
                for(Peer target:targets)if(target!=peer){try{target.deliver(peer.id,data);}catch(IOException e){quiet(target.socket);}}
            }
        }catch(IOException ignored){}finally{
            synchronized(lock){if(peer!=null)peers.remove(peer.id);sockets.remove(s);}quiet(s);
        }
    }
    private static void quiet(Closeable c){try{c.close();}catch(IOException ignored){}}
    @Override public void close(){synchronized(lock){if(closed)return;closed=true;quiet(listener);for(Socket s:sockets)quiet(s);sockets.clear();peers.clear();workers.shutdownNow();}}
    static final class Frame {
        final int sender;final byte[] payload;
        Frame(int sender,byte[] payload){this.sender=sender;this.payload=payload;}
    }
    static final class Client implements Closeable {
        final Socket socket;final DataInputStream in;final DataOutputStream out;final int id;
        Client(int port,byte[] invitation)throws IOException{
            if(invitation.length!=16)throw new IllegalArgumentException("Invalid invitation");socket=new Socket();
            try{socket.connect(new InetSocketAddress(InetAddress.getLoopbackAddress(),port),TIMEOUT);socket.setSoTimeout(TIMEOUT);socket.setTcpNoDelay(true);
                in=new DataInputStream(socket.getInputStream());out=new DataOutputStream(socket.getOutputStream());out.writeInt(MAGIC);out.write(invitation);out.flush();id=in.readInt();if(id<=0)throw new IOException("Room rejected connection");
            }catch(IOException|RuntimeException e){quiet(socket);throw e;}
        }
        synchronized void send(byte[] data)throws IOException{if(data.length<1||data.length>MAX_PAYLOAD)throw new IllegalArgumentException("Invalid frame");out.writeInt(data.length);out.write(data);out.flush();}
        Frame receive()throws IOException{int from=in.readInt(),length=in.readInt();if(from<=0||length<1||length>MAX_PAYLOAD)throw new IOException("Invalid relay frame");byte[] data=new byte[length];in.readFully(data);return new Frame(from,data);}
        @Override public void close(){quiet(socket);}
    }
    static void roundTrip()throws IOException{
        try(LocalRoom room=new LocalRoom();Client a=new Client(room.port(),room.invitation());Client b=new Client(room.port(),room.invitation())){
            byte[] ping={0,1,-1,42};a.send(ping);Frame got=b.receive();if(got.sender!=a.id||!Arrays.equals(ping,got.payload))throw new IOException("Forward mismatch");
            b.send(ping);got=a.receive();if(got.sender!=b.id||!Arrays.equals(ping,got.payload))throw new IOException("Return mismatch");
        }
    }
}
