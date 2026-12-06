package org.twinswitch;

import java.io.*;
import java.nio.file.*;
import java.util.*;

/** Local identities only. The default profile retains the pre-profile save paths. */
final class PlayerProfiles {
    static final String DEFAULT = "default";
    static final int MAX_PROFILES = 16;
    private static final int MAGIC = 0x4b505231;
    private final File root, registry;
    private Map<String,String> names;
    private String active;

    PlayerProfiles(File root) throws IOException {
        this.root = Objects.requireNonNull(root);
        registry = new File(root, "player-profiles-v1");
        if (!registry.exists()) {
            if (new File(root,"profiles").exists()) throw new IOException("Profile registry missing; existing profile storage retained");
            names = new LinkedHashMap<>(); names.put(DEFAULT, "Player 1"); active = DEFAULT;
            persist(names, active);
        } else {
            try (DataInputStream in = new DataInputStream(new BufferedInputStream(new FileInputStream(registry)))) {
                if (in.readInt() != MAGIC) throw new IOException("Invalid profile registry");
                active = in.readUTF(); int count = in.readInt();
                if (count < 1 || count > MAX_PROFILES) throw new IOException("Invalid profile count");
                names = new LinkedHashMap<>();
                for (int i=0; i<count; i++) {
                    String id = in.readUTF(), name = in.readUTF();
                    if (!validId(id) || !validName(name) || names.put(id,name)!=null) throw new IOException("Invalid profile entry");
                }
                if (!names.containsKey(DEFAULT) || !names.containsKey(active) || in.read()!=-1) throw new IOException("Invalid profile registry");
            }
        }
    }
    private static boolean validId(String id) { return DEFAULT.equals(id) || id.matches("[0-9a-f]{32}"); }
    private static boolean validName(String name) { return name != null && !name.trim().isEmpty() && name.length()<=32 && name.chars().noneMatch(Character::isISOControl); }
    synchronized String activeId() { return active; }
    synchronized String activeName() { return names.get(active); }
    synchronized Map<String,String> list() { return Collections.unmodifiableMap(new LinkedHashMap<>(names)); }
    synchronized void select(String id) throws IOException {
        if (!names.containsKey(id)) throw new IOException("Unknown profile");
        if (active.equals(id)) return;
        persist(names,id); active=id;
    }
    synchronized String create(String name) throws IOException {
        if (!validName(name)) throw new IOException("Use a name of 1–32 characters without control characters");
        name=name.trim();
        if (names.size()>=MAX_PROFILES) throw new IOException("Profile limit reached");
        for (String existing:names.values()) if(existing.equalsIgnoreCase(name)) throw new IOException("That name is already in use");
        String id;
        do { id=UUID.randomUUID().toString().replace("-", ""); } while(names.containsKey(id) || new File(new File(root,"profiles"),id).exists());
        Map<String,String> next=new LinkedHashMap<>(names);next.put(id,name);
        persist(next,id);names=next;active=id;return id;
    }
    synchronized LocalGameStore store(String id) {
        if (!names.containsKey(id)) throw new IllegalArgumentException("Unknown profile");
        return new LocalGameStore(DEFAULT.equals(id)?root:new File(new File(root,"profiles"),id));
    }
    synchronized LocalGameStore activeStore() { return store(active); }
    private void persist(Map<String,String> next,String selected) throws IOException {
        if (!root.isDirectory() && !root.mkdirs() && !root.isDirectory()) throw new IOException("Profile storage unavailable");
        File temp=File.createTempFile("profiles-", ".tmp",root);
        try {
            try (FileOutputStream raw=new FileOutputStream(temp);DataOutputStream out=new DataOutputStream(raw)) {
                out.writeInt(MAGIC);out.writeUTF(selected);out.writeInt(next.size());
                for(Map.Entry<String,String> p:next.entrySet()){out.writeUTF(p.getKey());out.writeUTF(p.getValue());}
                out.flush();raw.getFD().sync();
            }
            Files.move(temp.toPath(),registry.toPath(),StandardCopyOption.ATOMIC_MOVE,StandardCopyOption.REPLACE_EXISTING);
        } finally { Files.deleteIfExists(temp.toPath()); }
    }
}
