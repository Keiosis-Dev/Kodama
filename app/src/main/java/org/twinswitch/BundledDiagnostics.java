package org.twinswitch;

import java.io.InputStream;
import java.io.IOException;

/** Original test fixtures, not games. Individual failures do not skip other checks. */
final class BundledDiagnostics {
    interface Assets { InputStream open(String path) throws IOException; }
    interface Runner { String run(byte[] program); }
    private static String test(Assets assets, Runner runner, String name, boolean packaged, int expectedSteps) {
        try (InputStream in=assets.open("diagnostics/"+name)) {
            byte[] program=packaged?PackageInspector.readStandalone(in,-1):ExecutableDiagnostic.readBounded(in);
            String result=runner.run(program);
            boolean pass=result!=null && result.startsWith("Guest halted\n") &&
                result.contains("\nCompleted instructions: "+expectedSteps+"\n") && result.contains("\nX0: 0x2d\n");
            return (pass?"PASS":"FAIL")+": "+name+"\n"+result;
        } catch(IOException|RuntimeException|LinkageError e) {
            return "FAIL: "+name+"\n"+e.getClass().getSimpleName()+": "+e.getMessage();
        }
    }
    static String run(Assets assets, Runner runner) {
        return test(assets,runner,"kodama_compiled_test.nro",false,47)+"\n\n"+
            test(assets,runner,"kodama_package_test.nsp",true,4);
    }
}
