package org.twinswitch;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.*;

/** Fixed-roster input barrier for a local diagnostic, not a console or mod protocol.
 * A single owning thread submits and consumes frames. Sender is supplied by the relay.
 */
final class FrameSync {
    static final int WINDOW=32, WIRE_SIZE=12;
    enum Result { ACCEPTED, DUPLICATE, CONFLICT, STALE, TOO_FAR, UNKNOWN, INVALID }
    static final class Input {
        final int frame,buttons; final short x,y;
        Input(int frame,int buttons,short x,short y){
            if(frame<0)throw new IllegalArgumentException("Negative frame");
            this.frame=frame;this.buttons=buttons;this.x=x;this.y=y;
        }
        byte[] encode(){return ByteBuffer.allocate(WIRE_SIZE).order(ByteOrder.BIG_ENDIAN).putInt(frame).putInt(buttons).putShort(x).putShort(y).array();}
        static Input decode(byte[] data){
            if(data==null||data.length!=WIRE_SIZE)throw new IllegalArgumentException("Wrong input size");
            ByteBuffer b=ByteBuffer.wrap(data).order(ByteOrder.BIG_ENDIAN);
            return new Input(b.getInt(),b.getInt(),b.getShort(),b.getShort());
        }
        boolean same(Input o){return frame==o.frame&&buttons==o.buttons&&x==o.x&&y==o.y;}
    }
    private final SortedSet<Integer> roster=new TreeSet<>();
    private final Map<Integer,Map<Integer,Input>> pending=new HashMap<>();
    private long next;
    private boolean failed;
    FrameSync(int... members){
        if(members==null||members.length<2||members.length>4)throw new IllegalArgumentException("Roster size");
        for(int id:members)if(id<=0||!roster.add(id))throw new IllegalArgumentException("Invalid member");
    }
    Result submit(int sender,byte[] payload){
        if(failed)return Result.CONFLICT;
        if(!roster.contains(sender))return Result.UNKNOWN;
        final Input in;
        try{in=Input.decode(payload);}catch(IllegalArgumentException e){return Result.INVALID;}
        if(in.frame<next)return Result.STALE;
        if((long)in.frame-next>=WINDOW)return Result.TOO_FAR;
        Map<Integer,Input> batch=pending.computeIfAbsent(in.frame,k->new TreeMap<>());
        Input old=batch.get(sender);
        if(old!=null){if(old.same(in))return Result.DUPLICATE;failed=true;pending.clear();return Result.CONFLICT;}
        batch.put(sender,in);return Result.ACCEPTED;
    }
    long nextFrame(){return next;}
    boolean failed(){return failed;}
    /** Returns null until all members supplied the next frame; never skips a gap. */
    Map<Integer,Input> poll(){
        if(failed||next>Integer.MAX_VALUE)return null;
        Map<Integer,Input> batch=pending.get((int)next);
        if(batch==null||batch.size()!=roster.size())return null;
        pending.remove((int)next);next++;
        return Collections.unmodifiableMap(new TreeMap<>(batch));
    }
}
