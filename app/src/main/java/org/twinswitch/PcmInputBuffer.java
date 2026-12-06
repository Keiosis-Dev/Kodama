package org.twinswitch;
import java.util.Arrays;
/** Bounded mono PCM16 queue. Oldest samples are discarded on overrun. */
final class PcmInputBuffer {
 private final short[] data; private int head,count; private long dropped;
 PcmInputBuffer(int capacity){if(capacity<=0||capacity>192000)throw new IllegalArgumentException("capacity");data=new short[capacity];}
 private static void check(short[] a,int off,int len){if(off<0||len<0||off>a.length||len>a.length-off)throw new IndexOutOfBoundsException();}
 synchronized void write(short[] a,int off,int len){check(a,off,len);for(int i=0;i<len;i++){if(count==data.length){data[head]=a[off+i];head=(head+1)%data.length;dropped++;}else{data[(head+count)%data.length]=a[off+i];count++;}}}
 /** Return real sample count; zero-fill underrun. */
 synchronized int read(short[] a,int off,int len){check(a,off,len);int n=Math.min(count,len);for(int i=0;i<n;i++){a[off+i]=data[head];data[head]=0;head=(head+1)%data.length;}count-=n;Arrays.fill(a,off+n,off+len,(short)0);return n;}
 synchronized int available(){return count;}
 synchronized long dropped(){return dropped;}
 synchronized void clear(){Arrays.fill(data,(short)0);head=count=0;dropped=0;}
}
