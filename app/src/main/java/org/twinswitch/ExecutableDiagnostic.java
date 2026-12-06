package org.twinswitch;
import java.io.ByteArrayOutputStream;
import java.io.InputStream;
import java.io.IOException;
final class ExecutableDiagnostic {
    static final int MAX_BYTES=8*1024*1024;
    private ExecutableDiagnostic() {}
    static native String runNative(byte[] bytes);
    static native String runWithSave(byte[] bytes, byte[] initial, byte[][] output);
    static byte[] readBounded(InputStream in) throws IOException {
        if(in==null)throw new IOException("File unavailable");
        ByteArrayOutputStream result=new ByteArrayOutputStream();
        byte[] chunk=new byte[16384];
        while(true){
            if(Thread.currentThread().isInterrupted())throw new IOException("Cancelled");
            int n=in.read(chunk,0,Math.min(chunk.length,MAX_BYTES-result.size()+1));
            if(n<0)return result.toByteArray();
            if(n==0)throw new IOException("File provider returned no data");
            if(n>MAX_BYTES-result.size())throw new IOException("File exceeds 8 MiB diagnostic limit");
            result.write(chunk,0,n);
        }
    }
}
