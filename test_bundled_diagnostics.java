package org.twinswitch;
import java.io.*;
import java.nio.file.*;
import java.util.Arrays;
public class test_bundled_diagnostics {
 static void check(boolean ok){if(!ok)throw new AssertionError();}
 public static void main(String[] args)throws Exception {
  System.load(args[0]);
  Path root=Paths.get("app/src/main/assets");
  for(String name:new String[]{"kodama_compiled_test.nro","kodama_package_test.nsp"})
   check(Arrays.equals(Files.readAllBytes(root.resolve("diagnostics").resolve(name)),Files.readAllBytes(Paths.get("samples",name))));
  String r=BundledDiagnostics.run(p->Files.newInputStream(root.resolve(p)),ExecutableDiagnostic::runNative);
  check(r.startsWith("PASS: kodama_compiled_test.nro")&&r.contains("\n\nPASS: kodama_package_test.nsp")&&!r.contains("FAIL:"));
  String missing=BundledDiagnostics.run(p->{if(p.endsWith(".nro"))throw new IOException("missing");return Files.newInputStream(root.resolve(p));},ExecutableDiagnostic::runNative);
  check(missing.startsWith("FAIL:")&&missing.contains("\n\nPASS: kodama_package_test.nsp"));
  String incorrect=BundledDiagnostics.run(p->Files.newInputStream(root.resolve(p)),b->"Guest halted\nCompleted instructions: 47\nX0: 0x2d0\n");
  check(incorrect.startsWith("FAIL:")&&incorrect.contains("\n\nFAIL:"));
  System.out.println("PASS bundled compiled NRO and package via JNI, independent error reporting");
 }
}
