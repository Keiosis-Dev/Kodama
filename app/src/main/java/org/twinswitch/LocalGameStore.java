package org.twinswitch;

import java.io.*;
import java.nio.file.*;
import java.nio.charset.StandardCharsets;
import java.security.*;
import java.util.*;

/** App-private storage. URI identity is provisional until title IDs are supported. */
final class LocalGameStore {
    static final int MAX_ENTRIES = 2000;
    static final long MAX_SAVE_BYTES = 64L * 1024 * 1024;
    private final File root;
    LocalGameStore(File root) { this.root = Objects.requireNonNull(root); }
    static String key(String identity) {
        try {
            byte[] hash = MessageDigest.getInstance("SHA-256").digest(Objects.requireNonNull(identity).getBytes(StandardCharsets.UTF_8));
            StringBuilder out = new StringBuilder(64);
            for (byte b : hash) out.append(Character.forDigit((b & 255) >>> 4, 16)).append(Character.forDigit(b & 15, 16));
            return out.toString();
        } catch (NoSuchAlgorithmException impossible) { throw new AssertionError(impossible); }
    }
    private File file(String kind, String identity) { return new File(new File(root, kind), key(identity)); }
    private interface Writer { void write(OutputStream out) throws IOException; }
    private static void atomic(File target, Writer writer) throws IOException {
        File dir = target.getParentFile();
        if (!dir.isDirectory() && !dir.mkdirs() && !dir.isDirectory()) throw new IOException("Storage unavailable");
        File temp = File.createTempFile("pending-", ".tmp", dir);
        try {
            try (FileOutputStream out = new FileOutputStream(temp)) { writer.write(out); out.flush(); out.getFD().sync(); }
            if (Thread.currentThread().isInterrupted()) throw new InterruptedIOException("Cancelled before commit");
            Files.move(temp.toPath(), target.toPath(), StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING);
        } finally { Files.deleteIfExists(temp.toPath()); }
    }
    void writeLibrary(String folder, Map<String,String> games) throws IOException {
        if (games.size() > MAX_ENTRIES) throw new IOException("Too many entries");
        atomic(file("library", folder), raw -> {
            DataOutputStream out = new DataOutputStream(raw);
            out.writeInt(0x4b4c4231); out.writeInt(games.size());
            for (Map.Entry<String,String> item : new TreeMap<>(games).entrySet()) {
                if (item.getKey().isEmpty() || !GameFilePolicy.supported(item.getValue())) throw new IOException("Invalid library entry");
                out.writeUTF(item.getKey()); out.writeUTF(item.getValue());
            }
            out.flush();
        });
    }
    Map<String,String> readLibrary(String folder) throws IOException {
        File src = file("library", folder);
        Map<String,String> result = new TreeMap<>();
        if (!src.exists()) return result;
        try (DataInputStream in = new DataInputStream(new BufferedInputStream(new FileInputStream(src)))) {
            if (in.readInt() != 0x4b4c4231) throw new IOException("Invalid cache");
            int count = in.readInt(); if (count < 0 || count > MAX_ENTRIES) throw new IOException("Invalid cache size");
            for (int i=0;i<count;i++) {
                String id=in.readUTF(), name=in.readUTF();
                if(id.isEmpty() || !GameFilePolicy.supported(name) || result.put(id,name)!=null) throw new IOException("Invalid cache entry");
            }
            if(in.read()!=-1) throw new IOException("Trailing cache data");
        }
        return result;
    }
    void forgetLibrary(String folder) throws IOException { Files.deleteIfExists(file("library",folder).toPath()); }
    boolean hasSave(String game) { return file("save-backups",game).isFile(); }
    long saveSize(String game) { return file("save-backups",game).length(); }
    void importSave(String game, InputStream source) throws IOException {
        if(source==null) throw new IOException("No input stream");
        atomic(file("save-backups",game), out -> { if(copy(source,out,MAX_SAVE_BYTES)==0) throw new IOException("Empty backup"); });
    }
    void exportSave(String game, OutputStream target) throws IOException {
        if(target==null) throw new IOException("No output stream");
        try(InputStream in=new FileInputStream(file("save-backups",game))) { copy(in,target,MAX_SAVE_BYTES); target.flush(); }
    }
    static final int MAX_GUEST_SAVE = 1024 * 1024;
    private static final Object GUEST_SAVE_LOCK = new Object();
    // Separate from imported opaque backups; bind to both URI and executable content.
    private File guestSaveFile(String kind, String game, byte[] executable) {
        try {
            byte[] digest=MessageDigest.getInstance("SHA-256").digest(executable);
            return file(kind,key(game)+":"+Base64.getEncoder().encodeToString(digest));
        } catch(NoSuchAlgorithmException impossible){throw new AssertionError(impossible);}
    }
    private static final int SAVE_MAGIC = 0x4b535632;
    private static byte[] digest(byte[] data) {
        try { return MessageDigest.getInstance("SHA-256").digest(data); }
        catch (NoSuchAlgorithmException impossible) { throw new AssertionError(impossible); }
    }
    private static byte[] readChecked(File file) throws IOException {
        try (DataInputStream in = new DataInputStream(new BufferedInputStream(new FileInputStream(file)))) {
            if (in.readInt() != SAVE_MAGIC) throw new IOException("Invalid save header");
            int size = in.readInt();
            if (size <= 0 || size > MAX_GUEST_SAVE) throw new IOException("Invalid save size");
            byte[] hash = new byte[32], data = new byte[size];
            in.readFully(hash); in.readFully(data);
            if (in.read() != -1 || !MessageDigest.isEqual(hash,digest(data))) throw new IOException("Save integrity check failed");
            return data;
        }
    }
    private static void writeChecked(File file, byte[] data) throws IOException {
        atomic(file, raw -> {
            DataOutputStream out = new DataOutputStream(raw);
            out.writeInt(SAVE_MAGIC); out.writeInt(data.length); out.write(digest(data)); out.write(data); out.flush();
        });
    }
    interface GuestRunner { String run(byte[] executable, byte[] initial, byte[][] updated); }
    String runGuestSave(String game,byte[] executable,GuestRunner runner) throws IOException {
        synchronized(GUEST_SAVE_LOCK) {
            if(Thread.currentThread().isInterrupted())throw new InterruptedIOException("Cancelled");
            File target=guestSaveFile("guest-saves-v2",game,executable);
            File previous=guestSaveFile("guest-saves-previous",game,executable);
            File legacy=guestSaveFile("guest-saves",game,executable);
            byte[] initial=new byte[0]; String notice="";
            if(target.exists() || previous.exists()) {
                try { initial=readChecked(target); }
                catch(IOException badCurrent) {
                    try { initial=readChecked(previous); notice="\nWarning: latest guest save unavailable or corrupt; recovered previous valid save.\n"; }
                    catch(IOException badPrevious) { IOException error=new IOException("No valid guest save; files retained, execution refused",badCurrent); error.addSuppressed(badPrevious); throw error; }
                }
            } else if(legacy.exists()) {
                try(InputStream in=new FileInputStream(legacy);ByteArrayOutputStream out=new ByteArrayOutputStream()) {
                    copy(in,out,MAX_GUEST_SAVE);initial=out.toByteArray();
                    if(initial.length==0)throw new IOException("Invalid empty legacy guest save");
                }
                notice="\nLegacy guest save loaded (no original checksum).\n";
            }
            byte[] snapshot=initial.clone();
            byte[][] updated=new byte[1][];String report=runner.run(executable,initial,updated);
            if(Thread.currentThread().isInterrupted())throw new InterruptedIOException("Cancelled; previous save retained");
            if(report==null)throw new IOException("Missing execution result; previous save retained");
            if(updated[0]==null)return report+notice+"\nNo new guest save committed (loaded "+snapshot.length+" bytes).";
            if(!report.startsWith("Guest halted\n")||updated[0].length==0||updated[0].length>MAX_GUEST_SAVE)throw new IOException("Invalid guest save result; previous save retained");
            byte[] data=updated[0].clone();
            if(snapshot.length>0)writeChecked(previous,snapshot);
            writeChecked(target,data);
            return report+notice+"\nGuest save committed: "+data.length+" bytes (loaded "+snapshot.length+" bytes).";
        }
    }
    private static long copy(InputStream in, OutputStream out, long limit) throws IOException {
        byte[] buf=new byte[32768]; long total=0;
        for(int n;(n=in.read(buf))!=-1;) {
            if(Thread.currentThread().isInterrupted()) throw new InterruptedIOException("Cancelled storage transfer");
            if(n==0) { int one=in.read(); if(one==-1) break; if(total==limit) throw new IOException("Storage data exceeds size limit"); out.write(one); total++; continue; }
            if(n>limit-total) throw new IOException("Storage data exceeds size limit"); out.write(buf,0,n); total+=n;
        }
        return total;
    }
}
