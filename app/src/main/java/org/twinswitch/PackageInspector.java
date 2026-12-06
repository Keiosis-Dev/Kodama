package org.twinswitch;
import java.io.*;
import java.nio.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
/** Bounded read-only container metadata inspection; no decryption. */
final class PackageInspector {
 static byte[] read(InputStream in,int n)throws IOException {
  byte[] b=new byte[n];int p=0;while(p<n){if(Thread.currentThread().isInterrupted())throw new InterruptedIOException();int r=in.read(b,p,n-p);if(r<=0)throw new EOFException("Truncated metadata");p+=r;}return b;
 }
 static boolean magic(byte[] b,int p,String s){for(int i=0;i<s.length();i++)if(b[p+i]!=(byte)s.charAt(i))return false;return true;}
 static final class Entry {
  final String name; final long offset,length;
  Entry(String name,long offset,long length){this.name=name;this.offset=offset;this.length=length;}
  boolean standalone(){String n=name.toLowerCase(Locale.ROOT);return n.endsWith(".nro")||n.endsWith(".nso");}
 }
 static final class Table {
  final long start; final List<Entry> entries;
  Table(long start,List<Entry> entries){this.start=start;this.entries=Collections.unmodifiableList(entries);}
 }
 static String inspect(InputStream in,long size)throws IOException{
  if(in==null)throw new IOException("File unavailable");
  byte[] h=read(in,16);
  if(!magic(h,0,"PFS0")){
   byte[] tail=read(in,244);
   return magic(tail,240,"HEAD")?"XCI cartridge header recognized. Partitions not validated; game execution unavailable.":"Unrecognized package header.";
  }
  Table table=parsePfs(in,size,h);
  int nca=0,ncz=0,standalone=0;
  for(Entry e:table.entries){String n=e.name.toLowerCase(Locale.ROOT);if(n.endsWith(".nca"))nca++;else if(n.endsWith(".ncz"))ncz++;if(e.standalone())standalone++;}
  int count=table.entries.size();
  return "PFS0 package metadata parsed\nEntries: "+count+"\nNCA: "+nca+" | NCZ: "+ncz+" | Other: "+(count-nca-ncz)+"\nStandalone executable entries: "+standalone+"\n"+(size>=0?"Ranges checked against reported file length.":"File length unavailable; EOF bounds not verified.")+"\nContent not decrypted, decompressed or authenticated. Commercial game execution unavailable.";
 }
 static Table parsePfs(InputStream in,long size,byte[] h)throws IOException{
  if(h.length!=16||!magic(h,0,"PFS0"))throw new IOException("Expected PFS0 package");
  ByteBuffer head=ByteBuffer.wrap(h).order(ByteOrder.LITTLE_ENDIAN);int count=head.getInt(4),strings=head.getInt(8);
  if(count<0||count>4096||strings<0||strings>1048576)throw new IOException("Metadata exceeds inspection limits");
  long start=16L+24L*count+strings;if(size>=0&&start>size)throw new IOException("Metadata exceeds file length");
  ByteBuffer entries=ByteBuffer.wrap(read(in,count*24)).order(ByteOrder.LITTLE_ENDIAN);byte[] names=read(in,strings);
  List<long[]> ranges=new ArrayList<>();Set<String> seen=new HashSet<>();List<Entry> parsed=new ArrayList<>();
  for(int i=0;i<count;i++){
   long off=entries.getLong(),len=entries.getLong();int p=entries.getInt();entries.getInt();
   if(off<0||len<0||off>Long.MAX_VALUE-start||len>Long.MAX_VALUE-start-off||(size>=0&&start+off+len>size))throw new IOException("Invalid entry bounds");
   if(p<0||p>=names.length)throw new IOException("Invalid name offset");int end=p;while(end<names.length&&names[end]!=0&&end-p<=1024)end++;
   if(end==names.length||end==p||end-p>1024)throw new IOException("Invalid entry name");
   String name=StandardCharsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(names,p,end-p)).toString();
   if(name.contains("/")||name.contains("\\")||name.equals(".")||name.equals("..")||!seen.add(name))throw new IOException("Invalid or duplicate name");
   if(len>0)ranges.add(new long[]{off,off+len});parsed.add(new Entry(name,off,len));
  }
  ranges.sort(Comparator.comparingLong(r->r[0]));long end=0;for(long[] r:ranges){if(r[0]<end)throw new IOException("Overlapping entries");end=r[1];}
  return new Table(start,parsed);
 }
 /** Read exactly one explicit standalone executable; never interpret NCA/NCZ payloads. */
 static byte[] readStandalone(InputStream in,long size)throws IOException{
  if(in==null)throw new IOException("File unavailable");
  Table table=parsePfs(in,size,read(in,16));
  Entry selected=null;
  for(Entry e:table.entries)if(e.standalone()){
   if(selected!=null)throw new IOException("Multiple standalone executables; use individual files instead");selected=e;
  }
  if(selected==null)throw new IOException("No standalone NRO/NSO entry; encrypted or compressed game content is unsupported");
  if(selected.length<4||selected.length>ExecutableDiagnostic.MAX_BYTES)throw new IOException("Executable entry outside diagnostic size limit");
  // Sequential providers may not be seekable. Bound the prefix read and detect actual EOF.
  if(selected.offset>32L*1024*1024)throw new IOException("Executable is beyond the 32 MiB diagnostic scan limit");
  byte[] scratch=new byte[16384];long remaining=selected.offset;
  while(remaining>0){if(Thread.currentThread().isInterrupted())throw new InterruptedIOException();int n=in.read(scratch,0,(int)Math.min(remaining,scratch.length));if(n<=0)throw new EOFException("Truncated package prefix");remaining-=n;}
  byte[] payload=read(in,(int)selected.length);
  boolean nro=selected.name.toLowerCase(Locale.ROOT).endsWith(".nro");
  if(nro?(payload.length<20||!magic(payload,16,"NRO0")):!magic(payload,0,"NSO0"))throw new IOException("Executable entry header does not match its name");
  return payload;
 }
}
