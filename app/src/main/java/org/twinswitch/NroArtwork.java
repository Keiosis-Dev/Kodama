package org.twinswitch;

import java.io.*;
import java.nio.*;
import java.nio.charset.StandardCharsets;
import java.util.Arrays;

/** Read-only optional homebrew ASET metadata. No executable or RomFS loading. */
final class NroArtwork {
    static final long MAX_PREFIX = 64L * 1024 * 1024;
    static final int MAX_ICON = 512 * 1024;
    static final int NACP_SIZE = 0x4000;
    final String title;
    final byte[] jpeg;
    private NroArtwork(String title, byte[] jpeg) { this.title=title; this.jpeg=jpeg; }
    interface Source { byte[] read(long offset, int count) throws IOException; }
    static NroArtwork read(Source src, long length) throws IOException {
        byte[] h=src.read(0,0x80);
        if(!magic(h,0x10,"NRO0")||le(h).getInt(0x14)!=0) throw new IOException("Invalid NRO header");
        long base=Integer.toUnsignedLong(le(h).getInt(0x18));
        if(base<0x80||base>MAX_PREFIX) throw new IOException("Asset header outside inspection limit");
        if(length==base) return new NroArtwork("",null);
        checkRange(base,0x38,length);
        byte[] a=src.read(base,0x38);
        if(!magic(a,0,"ASET")||le(a).getInt(4)!=0) throw new IOException("Invalid asset header");
        ByteBuffer b=le(a);
        long io=b.getLong(8),is=b.getLong(16),no=b.getLong(24),ns=b.getLong(32);
        validate(base,io,is,MAX_ICON,length);validate(base,no,ns,NACP_SIZE,length);
        if(ns!=0&&ns!=NACP_SIZE)throw new IOException("Invalid NACP size");
        if(is>0&&ns>0&&io<no+ns&&no<io+is)throw new IOException("Overlapping assets");
        byte[] icon=is==0?null:src.read(base+io,(int)is);
        if(icon!=null&&(icon.length<4||(icon[0]&255)!=255||(icon[1]&255)!=216))icon=null;
        String title="";
        if(ns>0){byte[] nacp=src.read(base+no,(int)ns);for(int lang=0;lang<16;lang++){int p=lang*0x300,end=p;while(end<p+0x200&&nacp[end]!=0)end++;String candidate=StandardCharsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(nacp,p,end-p)).toString().replaceAll("[\\p{Cntrl}]"," ").trim();if(!candidate.isEmpty()){title=candidate;break;}}}
        return new NroArtwork(title,icon);
    }
    private static void validate(long base,long off,long count,int limit,long length)throws IOException{
        if(count==0)return;
        if(off<0x38||count<0||count>limit||off>MAX_PREFIX||base>MAX_PREFIX-off||count>MAX_PREFIX-base-off)throw new IOException("Asset outside inspection limits");
        checkRange(base+off,count,length);
    }
    private static void checkRange(long offset,long count,long length)throws IOException{
        if(offset<0||count<0||offset>MAX_PREFIX||count>MAX_PREFIX-offset||(length>=0&&(offset>length||count>length-offset)))throw new IOException("Truncated or oversized asset");
    }
    private static ByteBuffer le(byte[] b){return ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN);}
    private static boolean magic(byte[] b,int p,String s){return Arrays.equals(Arrays.copyOfRange(b,p,p+4),s.getBytes(StandardCharsets.US_ASCII));}
}
