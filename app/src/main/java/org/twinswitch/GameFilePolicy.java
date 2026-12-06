package org.twinswitch;
import java.util.Locale;
final class GameFilePolicy {
    private GameFilePolicy() {}
    static boolean supported(String name) {
        if (name == null) return false;
        String lower = name.toLowerCase(Locale.ROOT);
        int dot = lower.lastIndexOf('.');
        if (dot <= 0) return false;
        switch (lower.substring(dot)) {
            case ".xci": case ".nsp": case ".nsz": case ".xcz": case ".nro": case ".nso": return true;
            default: return false;
        }
    }
}
