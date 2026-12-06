package org.twinswitch;
import java.util.*;
final class LibraryIndex {
 static final class Entry {
  final String id,title,format; final boolean direct;
  Entry(String id,String title,boolean direct){this.id=id;this.title=title;this.direct=direct;int dot=title.lastIndexOf('.');format=dot<0?"FILE":title.substring(dot+1).toUpperCase(Locale.ROOT);}
 }
 private final List<Entry> entries;
 LibraryIndex(Map<String,String> folder,Map<String,String> direct){
  Map<String,String> combined=new HashMap<>(folder);combined.putAll(direct);
  List<Entry> items=new ArrayList<>();for(Map.Entry<String,String> e:combined.entrySet())if(e.getValue()!=null)items.add(new Entry(e.getKey(),e.getValue(),direct.containsKey(e.getKey())));
  items.sort(Comparator.comparing((Entry e)->e.title,String.CASE_INSENSITIVE_ORDER).thenComparing(e->e.id));entries=Collections.unmodifiableList(items);
 }
 int size(){return entries.size();}
 List<Entry> search(String text,boolean reverse){String q=text.trim().toLowerCase(Locale.ROOT);List<Entry> result=new ArrayList<>();for(Entry e:entries)if(e.title.toLowerCase(Locale.ROOT).contains(q))result.add(e);if(reverse)Collections.reverse(result);return result;}
}
