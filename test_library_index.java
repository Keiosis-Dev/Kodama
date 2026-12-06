package org.twinswitch;
import java.util.*;
public class test_library_index {
 static void check(boolean b){if(!b)throw new AssertionError();}
 public static void main(String[] args){Map<String,String> f=new HashMap<>(),d=new HashMap<>();f.put("a","Zelda.nsp");f.put("b","alpha.xci");f.put("c","Zelda.nsp");d.put("a","Zelda.nsp");d.put("d","Mario.nro");LibraryIndex i=new LibraryIndex(f,d);check(i.size()==4);check(i.search("",false).get(0).id.equals("b"));check(i.search(" ZELDA ",false).size()==2);check(i.search("zelda",true).get(0).id.equals("c"));check(i.search("zelda",false).get(0).direct);check(!i.search("zelda",false).get(1).direct);check(i.search("not here",false).isEmpty());for(int j=0;j<10000;j++)f.put("g"+j,"Game "+j+".nsp");check(new LibraryIndex(f,d).search("game",false).size()==10000);System.out.println("Library index tests passed");}
}
