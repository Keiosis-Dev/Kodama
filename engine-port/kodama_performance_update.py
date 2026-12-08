#!/usr/bin/env python3
"""Kodama v0.69: native shader index and controller efficiency.
GPL-3.0-or-later. Run from repo root to install, --stage PATH in CI, --test locally.
"""
import argparse, pathlib, re, shutil, subprocess, sys, tempfile, unittest

PKG='org.kodama.ui'
STEP='''      - name: Integrate Kodama performance and setup help
        run: |
          python3 engine-port/kodama_performance_update.py --test
          python3 engine-port/kodama_performance_update.py --stage "$RUNNER_TEMP/kodama-nx2"
'''
POLICY=r'''// SPDX-License-Identifier: GPL-3.0-or-later
package org.kodama.ui;

/** A launch admission estimate, not an allocation or native memory cap. */
public final class KodamaMemoryPolicy {
    public static final long GIB = 1L << 30;
    public static final long PREFERRED_GAME = 6 * GIB;
    public static final long MIN_RESERVE = 2 * GIB;
    public static final long MAX_GAME = 8 * GIB;
    private KodamaMemoryPolicy() {}
    public static long budget(long total, long available, long threshold, boolean low) {
        if (low || total <= 0 || available < 0 || available > total || threshold < 0 || threshold > total) return 0;
        long reserve = Math.max(MIN_RESERVE, threshold);
        long fraction = available - available / 4 - (available % 4 == 0 ? 0 : 1);
        long budget = Math.min(MAX_GAME, Math.min(fraction, Math.max(0, available - reserve)));
        return budget;
    }
    /** Do not confuse an advisory budget with actual emulator allocation. */
    public static boolean valid(long total, long available, long threshold) {
        return total > 0 && available >= 0 && available <= total && threshold >= 0 && threshold <= total;
    }
    public static boolean allowLaunch(long total, long available, long threshold, boolean low) {
        if (low) return false;
        // Unknown readings are not proof that the device cannot run a title.
        if (!valid(total, available, threshold)) return true;
        return available > threshold;
    }
}
'''
PERF=r'''// SPDX-License-Identifier: GPL-3.0-or-later
package org.kodama.ui;

import android.app.Activity;
import android.app.ActivityManager;
import android.content.Context;
import android.content.SharedPreferences;
import android.os.Build;
import android.os.PowerManager;
import android.util.Log;
import android.widget.Toast;
import java.util.Locale;

public final class KodamaPerformance {
    private KodamaPerformance() {}
    private static SharedPreferences prefs(Context c) {
        return c.getSharedPreferences("kodama_performance", Context.MODE_PRIVATE);
    }
    // Samsung S26 Ultra model family; other devices can opt in if supported.
    public static boolean isS26Ultra() {
        return "samsung".equalsIgnoreCase(Build.MANUFACTURER) &&
            (Build.MODEL.toUpperCase(Locale.ROOT).startsWith("SM-S948") ||
             Build.MODEL.toUpperCase(Locale.ROOT).contains("S26 ULTRA"));
    }
    public static boolean supported(Context c) {
        if (Build.VERSION.SDK_INT < 24) return false;
        PowerManager p = (PowerManager)c.getSystemService(Context.POWER_SERVICE);
        return p != null && p.isSustainedPerformanceModeSupported();
    }
    public static boolean sustained(Context c) {
        return supported(c) && prefs(c).getBoolean("sustained",isS26Ultra());
    }
    public static void setSustained(Context c, boolean enabled) {
        prefs(c).edit().putBoolean("sustained",enabled).apply();
    }
    public static boolean automaticGraphics(Context c) {
        return prefs(c).getBoolean("automatic_graphics", isS26Ultra());
    }
    public static void setAutomaticGraphics(Context c, boolean enabled) {
        prefs(c).edit().putBoolean("automatic_graphics", enabled).apply();
    }
    private static ActivityManager.MemoryInfo snapshot(Context c) {
        ActivityManager manager = (ActivityManager)c.getSystemService(Context.ACTIVITY_SERVICE);
        if (manager == null) return null;
        ActivityManager.MemoryInfo info = new ActivityManager.MemoryInfo();
        manager.getMemoryInfo(info);
        return info;
    }
    private static long budget(ActivityManager.MemoryInfo m) {
        return m == null ? 0 : KodamaMemoryPolicy.budget(m.totalMem,m.availMem,m.threshold,m.lowMemory);
    }
    // Called only from ordinary game launch helpers, not every frame or on a timer.
    public static boolean allowLaunch(Context c) {
        ActivityManager.MemoryInfo m = snapshot(c);
        long b = budget(m);
        if (m == null || KodamaMemoryPolicy.allowLaunch(m.totalMem,m.availMem,m.threshold,m.lowMemory)) {
            if (b < KodamaMemoryPolicy.PREFERRED_GAME) Log.i("KodamaRAM", "Launching below preferred 6 GiB estimate: " + b + " bytes");
            return true;
        }
        String available = String.format(Locale.US,"%.1f GiB",m.availMem/(double)KodamaMemoryPolicy.GIB);
        Toast.makeText(c,"Android reports low memory (" + available + " available). Close other apps and retry.",Toast.LENGTH_LONG).show();
        return false;
    }
    // Activity-window hint only; Android retains thermal control. No boost service.
    public static void configureWindow(Activity a) {
        if (Build.VERSION.SDK_INT >= 24 && supported(a)) {
            a.getWindow().setSustainedPerformanceMode(sustained(a));
        }
    }
    public static String summary(Context c) {
        ActivityManager.MemoryInfo m = snapshot(c);
        long b = budget(m);
        String ram = m == null ? "Unavailable" : String.format(Locale.US,"%.1f GiB available of %.1f GiB",m.availMem/(double)KodamaMemoryPolicy.GIB,m.totalMem/(double)KodamaMemoryPolicy.GIB);
        return (isS26Ultra()?"Galaxy S26 Ultra profile":"General Android profile") + "\n" + ram +
            "\nEstimated game budget: " + String.format(Locale.US,"%.1f GiB",b/(double)KodamaMemoryPolicy.GIB) +
            "\nPreferred: 6 GiB. Smaller estimates do not block launches. Actual Android low-memory conditions may block a launch." +
            "\nSustained performance: " + (supported(c)?(sustained(c)?"On":"Off"):"Not supported by Android on this device") +
            "\nAutomatic native graphics / driver recommendations: " + (automaticGraphics(c)?"On":"Off") +
            "\nThis is an advisory launch estimate, not reserved RAM or a native memory limit. No continuous RAM monitoring. Automatic mode preserves native driver choices and allows existing game recommendations when no custom driver is selected; invalid configured packages fall back to system.";
    }
}
'''
HELP=r'''// SPDX-License-Identifier: GPL-3.0-or-later
package org.kodama.ui;

import android.app.Activity;
import android.content.ActivityNotFoundException;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.widget.Toast;
import com.google.android.material.dialog.MaterialAlertDialogBuilder;

public final class KodamaSetupHelp {
    private KodamaSetupHelp() {}
    public static void menu(Context c) {
        Activity a=KodamaAppearance.activity(c);
        if (a==null || a.isFinishing()) return;
        new MaterialAlertDialogBuilder(a).setTitle("Kodama")
            .setItems(new String[]{"Gold theme","Performance & memory","Automatic graphics","Switch 1 / Switch 2 setup resources"},(d,i)->{
                if(i==0) KodamaAppearance.choose(a);
                else if(i==1) performance(a);
                else if(i==2) graphics(a);
                else resources(a);
            }).setNegativeButton(android.R.string.cancel,null).show();
    }
    private static void performance(Activity a) {
        MaterialAlertDialogBuilder b=new MaterialAlertDialogBuilder(a).setTitle("Performance & memory")
            .setMessage(KodamaPerformance.summary(a)+"\n\nSustained mode may reduce peak speed to improve consistency; change takes effect at next game launch.")
            .setNegativeButton(android.R.string.cancel,null);
        if(KodamaPerformance.supported(a)) b.setPositiveButton(KodamaPerformance.sustained(a)?"Use standard mode":"Use sustained mode",(d,w)->KodamaPerformance.setSustained(a,!KodamaPerformance.sustained(a)));
        b.show();
    }
    private static void graphics(Activity a) {
        new MaterialAlertDialogBuilder(a).setTitle("Automatic graphics")
            .setSingleChoiceItems(new String[]{"Automatic — eligible first-launch 720p and driver recommendations","Manual — keep existing graphics settings"}, KodamaPerformance.automaticGraphics(a)?0:1,
                (d,i)->{ KodamaPerformance.setAutomaticGraphics(a,i==0); d.dismiss(); })
            .setNegativeButton(android.R.string.cancel,null).show();
    }
    private static final String[] LABELS={"Switch 1 keys & firmware setup guide","Switch 2 engine setup / compatibility notes","Switch 1 system version information","Switch 2 system version information"};
    private static final String[] URLS={
        "https://github.com/crewmate-nx/eden-nx2/blob/master/docs/user/QuickStart.md",
        "https://github.com/Eden-NX2/Eden-NX2/releases",
        "https://en-americas-support.nintendo.com/app/answers/detail/a_id/22525/",
        "https://en-americas-support.nintendo.com/app/answers/detail/a_id/68473"
    };
    private static void resources(Activity a) {
        new MaterialAlertDialogBuilder(a).setTitle("Setup resources")
            .setItems(LABELS,(d,i)->open(a,URLS[i]))
            .setNeutralButton("What do I need?",(d,w)->new MaterialAlertDialogBuilder(a).setTitle("Keys, firmware and games")
                .setMessage("Use compatible files from your own console where permitted. The guides explain the required files and supported formats. Switch 2 support is experimental and requirements differ by game and engine. Nintendo's pages list console system versions; they do not provide downloadable keys or emulator firmware. Import your existing files using Kodama's normal setup options. Never upload private keys to GitHub.")
                .setPositiveButton("OK",null).show())
            .setNegativeButton(android.R.string.cancel,null).show();
    }
    private static void open(Activity a,String url) {
        try { a.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url))); }
        catch(ActivityNotFoundException e) { Toast.makeText(a,"No browser available",Toast.LENGTH_SHORT).show(); }
    }
}
'''

def stage(root, require_engine=False):
    if require_engine and not (root/'src/android/app/src/main/java/io/github/zortos293/eden/utils/GameEngine.kt').is_file():
        raise ValueError('Missing pinned gameplay engine hook; refusing partial performance staging')
    main=root/'src/android/app/src/main'; java=main/'java'; dest=java/'org/kodama/ui'
    header=dest/'KodamaSettingsHeader.java'; appearance=dest/'KodamaAppearance.java'
    if not header.is_file() or not appearance.is_file(): raise ValueError('Stage v0.60 appearance first')
    files=list(java.rglob('EmulationActivity.kt'))
    if len(files)!=1: raise ValueError('Expected one EmulationActivity.kt; inspect upstream')
    activity=files[0]; src=activity.read_text(); h=header.read_text()
    if 'KodamaPerformance.' in src: raise ValueError('Performance patch already staged')
    # Locate onCreate and its super call, then insert the window hint without changing lifecycle.
    create=list(re.finditer(r'\boverride\s+fun\s+onCreate\s*\(\s*(\w+)\s*:\s*Bundle\?\s*\)\s*\{',src))
    if len(create)!=1: raise ValueError('Cannot identify EmulationActivity.onCreate')
    m=create[0]; supercalls=list(re.finditer(r'(?m)^([ \t]*)super\.onCreate\(\s*'+re.escape(m[1])+r'\s*\)[ \t]*$',src[m.end():]))
    if len(supercalls)!=1: raise ValueError('Cannot identify unique super.onCreate')
    sm=supercalls[0]; pos=m.end()+sm.end()
    src=src[:pos]+'\n'+sm[1]+PKG+'.KodamaPerformance.configureWindow(this)'+src[pos:]
    # Guard ordinary upstream launcher helper(s), before startActivity or other work.
    # Match signatures with an Activity/Context parameter and a Unit/block body only.
    pat=r'\bfun\s+launch\s*\(([^{}]*?)\)\s*(?::\s*Unit\s*)?\{'
    hooks=[]
    for m in re.finditer(pat,src,re.S):
        args=m[1]
        candidates=re.findall(r'(?:^|,)\s*(\w+)\s*:\s*(?:android\.content\.|android\.app\.|androidx\.appcompat\.app\.)?(?:Context|Activity|AppCompatActivity|FragmentActivity)\b(?!\s*\?)',args)
        if len(candidates)!=1: continue
        hooks.append((m.end(),candidates[0]))
    if not hooks: raise ValueError('Cannot identify upstream launch helper with Context/Activity; no unguarded claim of RAM protection')
    for pos,ctx in reversed(hooks):
        src=src[:pos]+'\n            if (!'+PKG+'.KodamaPerformance.allowLaunch('+ctx+')) return\n'+src[pos:]
    old='setOnClickListener(v -> KodamaAppearance.choose(getContext()));'
    if h.count(old)!=1: raise ValueError('Settings header changed; inspect before patching')
    h=h.replace(old,'setOnClickListener(v -> KodamaSetupHelp.menu(getContext()));').replace('Kodama. Change gold theme','Kodama. Theme, performance and setup resources').replace('canvas.drawText("Gold theme",','canvas.drawText("Theme • Setup help",')
    changes={activity:src,header:h,dest/'KodamaMemoryPolicy.java':POLICY,dest/'KodamaPerformance.java':PERF,dest/'KodamaSetupHelp.java':HELP}
    if any(p.exists() for p in list(changes)[2:]): raise ValueError('Already staged helper files')
    for p,text in changes.items(): p.write_text(text)
    notice=root/'KODAMA_PORT_NOTICE.md'
    if notice.exists():
        with notice.open('a') as f: f.write('\nKodama 0.61 adds an ordinary launch-path RAM admission estimate, optional Android sustained-performance window hint and setup help links. Native allocator, driver selection, shader settings and direct external launch paths are unchanged. No device validation yet.\n')
    print('Kodama performance staged: '+str(len(hooks))+' launch helper(s); optional sustained performance; settings resources. Native engine unchanged.')
    if (main/'java/io/github/zortos293/eden/utils/GameEngine.kt').is_file():
        stage_engine(root)


# Integration based on the actual pinned NX2 source archive, not guessed APIs.
ARCHIVE_JAVA=r'''// SPDX-License-Identifier: GPL-3.0-or-later
package org.kodama.ui;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.util.zip.ZipEntry;
import java.util.zip.ZipFile;

/** Cheap launch-time validation of a user-installed driver package, not a GPU compatibility benchmark. */
public final class KodamaDriverArchive {
    private KodamaDriverArchive() {}
    public static boolean usable(File file, String name, String library, int minApi, int api) {
        if (file == null || !file.isFile() || name == null || name.trim().isEmpty() ||
            library == null || !library.matches("[A-Za-z0-9_.+-]+\\.so") || minApi < 0 || minApi > api) return false;
        try (ZipFile zip = new ZipFile(file)) {
            ZipEntry meta = zip.getEntry("meta.json"), lib = zip.getEntry(library);
            if (meta == null || meta.isDirectory() || meta.getSize() <= 0 || meta.getSize() > 500000 ||
                lib == null || lib.isDirectory() || lib.getSize() < 64) return false;
            // ELF64, little endian, AArch64, shared object. Do not execute untrusted code to test it.
            try (InputStream in = zip.getInputStream(lib)) {
                byte[] h = new byte[20]; int off=0;
                while (off<h.length) { int n=in.read(h,off,h.length-off); if(n<=0)return false; off+=n; }
                return h[0]==0x7f && h[1]=='E' && h[2]=='L' && h[3]=='F' && h[4]==2 && h[5]==1 &&
                    h[16]==3 && h[17]==0 && (h[18]&255)==183 && h[19]==0;
            }
        } catch (IOException | RuntimeException ex) { return false; }
    }
}
'''

GRAPHICS_POLICY = '// SPDX-License-Identifier: GPL-3.0-or-later\npackage dev.nxnative.android;\n\n/** Conservative first-start recommendation. Never changes an existing game or profile preset. */\nfinal class KodamaGraphicsPolicy {\n    private KodamaGraphicsPolicy() {}\n    static String initialWindow(String requested, boolean automatic, boolean firstStart,\n                                boolean ownResolution, boolean simpleWindowProfile) {\n        return automatic && firstStart && !ownResolution && simpleWindowProfile && "1920x1080".equals(requested)\n            ? "1280x720" : requested;\n    }\n}\n'

DRIVER_POLICY = r'''// SPDX-License-Identifier: GPL-3.0-or-later
package dev.nxnative.android;

/** Automatic mode delegates to native preferences and the audited upstream recommendation rules. */
final class KodamaDriverPolicy {
    private KodamaDriverPolicy() {}
    static boolean keepNativeSelection(boolean autoDriver, String driverZip) {
        return autoDriver && (driverZip == null || driverZip.isEmpty());
    }
}
'''

def patch_rumble(text):
    def replace(old, new):
        nonlocal text
        if text.count(old)!=1: raise ValueError('Pinned rumble hook changed: '+old[:100])
        text=text.replace(old,new,1)
    replace('    private ScheduledExecutorService ticker;', '    private ScheduledExecutorService ticker;\n    private boolean closed;  // guarded by this')
    replace('        if (muted) return;\n        Vibrator v;\n        synchronized (this) {',
            '        Vibrator v;\n        synchronized (this) {\n            if (muted || closed) return;')
    replace('    private void tick() {', '    private synchronized void tick() {\n        if (closed || muted || ticker == null) return;')
    replace("        }\n    }\n\n    /** The in-game panel's Rumble switch while the game runs: off stops every vibrator at once; on takes the game's next change */",
            "        }\n        // The next host rumble callback restarts the worker. No idle wakeups.\n        boolean active = false;\n        for (Env e : env.values()) {\n            if (e.now > 0 || e.peak > 0 || e.out > 0 || e.amp > 0) { active = true; break; }\n        }\n        if (!active) stopTicker();\n    }\n\n    // Only called with this monitor held. shutdown() cancels future periodic executions;\n    // no blocking join, and the current callback is allowed to return normally.\n    private void stopTicker() {\n        if (ticker != null) { ticker.shutdown(); ticker = null; }\n    }\n\n    /** The in-game panel's Rumble switch while the game runs: off stops every vibrator at once; on takes the game's next change */")
    replace('    void mute(boolean m) { muted = m; if (m) stopAll(); }',
            '    synchronized void mute(boolean m) { muted = m; if (m) stopAll(); }')
    replace('    void stopAll() {', '    synchronized void stopAll() {\n        stopTicker();')
    replace('        for (Vibrator v : all) if (v != null) v.cancel();\n    }\n}',
            '        for (Vibrator v : all) if (v != null) v.cancel();\n    }\n\n    synchronized void close() { closed = true; stopAll(); env.clear(); }\n}')
    # Remove unused motor envelopes on routing changes so an old motor cannot
    # keep running or keep the ticker alive after its last player moves away.
    replace('        synchronized (this) { was = byPlayer.get(player); if (was == v && byPlayer.containsKey(player)) return false; byPlayer.put(player, v); }\n        if (was != null) was.cancel();',
            '        synchronized (this) {\n            if (closed) return false;\n            was = byPlayer.get(player);\n            if (was == v && byPlayer.containsKey(player)) return false;\n            byPlayer.put(player, v);\n            if (was != null && !byPlayer.containsValue(was)) { env.remove(was); was.cancel(); }\n        }')
    # Old executors may have a tick waiting for the monitor when a new one is created.
    # Bind callbacks to their own executor, and ignore any stale tick.
    replace('                ticker.scheduleAtFixedRate(this::tick, 0, TICK_MS, TimeUnit.MILLISECONDS);',
            '                ScheduledExecutorService worker = ticker;\n                worker.scheduleAtFixedRate(() -> tick(worker), 0, TICK_MS, TimeUnit.MILLISECONDS);')
    replace('    private synchronized void tick() {\n        if (closed || muted || ticker == null) return;',
            '    private synchronized void tick(ScheduledExecutorService worker) {\n        if (closed || muted || ticker != worker) return;')
    return text

def patch_pad_poll(text):
    # Keep native player remapping checks while controllers are active, not when idle.
    def edit(old, new):
        nonlocal text
        if text.count(old)!=1: raise ValueError('Native controller polling hook changed: '+old[:100])
        text=text.replace(old,new,1)
    edit('    private final Runnable padPlayers = new Runnable() {', """    private boolean kodamaPadPollNeeded() {
        return started && resumedNow && !stopped && !paused && !pads.isEmpty();
    }

    private void kodamaRefreshPadPoll() {
        ui.removeCallbacks(padPlayers);
        if (kodamaPadPollNeeded()) ui.postDelayed(padPlayers, 1000);
    }

    private final Runnable padPlayers = new Runnable() {""")
    edit('        @Override public void run() {\n            boolean moved = false;\n            for (int id : pads)', '        @Override public void run() {\n            if (!kodamaPadPollNeeded()) return;\n            boolean moved = false;\n            for (int id : pads)')
    edit('            ui.postDelayed(this, 1000);','            if (kodamaPadPollNeeded()) ui.postDelayed(this, 1000);')
    edit('        ui.postDelayed(padPlayers, 1000);\n        java.util.List<PadOrder.Pad> now', '        java.util.List<PadOrder.Pad> now')
    edit('        order.start(now);','        order.start(now);\n        kodamaRefreshPadPoll();')
    edit('        if (pads.remove(id)) controls.setGamepad(!pads.isEmpty());', """        if (pads.remove(id)) {
            padPlayer.remove(id);
            controls.setGamepad(!pads.isEmpty());
            if (rumble != null) rumble.reroute(pads);
            kodamaRefreshPadPoll();
        }""")
    edit('        if (padMotion != null) padMotion.attach(id);','        if (padMotion != null) padMotion.attach(id);\n        kodamaRefreshPadPoll();')
    edit('        paused = true;\n        ui.removeCallbacks(kodamaFpsRun);','        paused = true;\n        ui.removeCallbacks(padPlayers);\n        ui.removeCallbacks(kodamaFpsRun);')
    edit('        Native.lifecycle(5);\n        kodamaRefreshOverlay();','        Native.lifecycle(5);\n        kodamaRefreshPadPoll();\n        kodamaRefreshOverlay();')
    edit('        Native.lifecycle(3);\n        kodamaRefreshOverlay();','        Native.lifecycle(3);\n        kodamaRefreshPadPoll();\n        kodamaRefreshOverlay();')
    edit('        resumedNow = false;\n        ui.removeCallbacks(kodamaFpsRun);','        resumedNow = false;\n        ui.removeCallbacks(padPlayers);\n        ui.removeCallbacks(kodamaFpsRun);')
    edit('    @Override protected void onStop() {\n        ui.removeCallbacks(kodamaFpsRun);','    @Override protected void onStop() {\n        ui.removeCallbacks(padPlayers);\n        ui.removeCallbacks(kodamaFpsRun);')
    return text


def patch_shader_index(text):
    anchor = '    static Set<String> pending(File root) { return pending(root, null); }'
    if text.count(anchor) != 1: raise ValueError('Shader index hook changed')
    return text.replace(anchor, anchor + """

    /** One short-lived view per watcher tick. No metadata is cached across ticks. */
    static final class KodamaSnapshot {
        final Set<String> requested, pending, builtKeys;
        int built, settled;
        KodamaSnapshot(Set<String> requested, boolean verify) {
            this.requested = verify ? requested : null;
            this.pending = verify ? new TreeSet<>(requested) : requested;
            this.builtKeys = verify ? new TreeSet<>() : null;
        }
    }

    static KodamaSnapshot kodamaSnapshot(File root, String version, boolean verify) {
        KodamaSnapshot s = new KodamaSnapshot(requested(root), verify);
        forRows(root, version, (k, st, v) -> {
            boolean ok = "ok".equals(st);
            if (ok) {
                s.built++;
                if (s.builtKeys != null) s.builtKeys.add(k);
            }
            if (version == null || ok || version.equals(v)) {
                s.settled++;
                s.pending.remove(k);
            }
        });
        return s;
    }
""", 1)


def patch_shader_watch(text):
    def edit(old, new):
        nonlocal text
        if text.count(old) != 1: raise ValueError('Shader watcher hook changed: ' + old)
        text = text.replace(old, new, 1)
    edit('java.util.Set<String> pend = LayerPending.pending(root, version);',
         'LayerPending.KodamaSnapshot snapshot = LayerPending.kodamaSnapshot(root, version, kept != null);\n        java.util.Set<String> pend = snapshot.pending;')
    edit('LayerPending.requested(root), LayerPending.builtKeys(root, version)', 'snapshot.requested, snapshot.builtKeys')
    edit('nBuilt = LayerPending.built(root, version);', 'nBuilt = snapshot.built;')
    edit('int s = LayerPending.settled(root, version);', 'int s = snapshot.settled;')
    return text


def stage_engine(root):
    main=root/'src/android/app/src/main'; p=main/'java/io/github/zortos293/eden'; banana=root/'src/android/banana'
    changes={}
    def change(path, old, new):
        text=changes.get(path, path.read_text())
        if text.count(old)!=1: raise ValueError('Pinned engine hook not found or ambiguous: '+str(path)+' : '+old[:100])
        changes[path]=text.replace(old,new,1)
    game=p/'utils/GameEngine.kt'
    change(game,'        if (!usesNative(activity, game)) {','        if (!org.kodama.ui.KodamaPerformance.allowLaunch(activity)) return\n        if (!usesNative(activity, game)) {')
    change(game,'        val driver = StringSetting.DRIVER_PATH.getString(needsGlobal)','        val driver = GpuDriverHelper.kodamaResolveDriverPath(StringSetting.DRIVER_PATH.getString(needsGlobal))')
    helper=p/'utils/GpuDriverHelper.kt'
    change(helper,'    fun getDrivers(): MutableList<Pair<String, GpuDriverMetadata>> {','''    // Check only the configured local package, never download or guess a GPU driver.
    fun kodamaResolveDriverPath(path: String): String {
        if (path.isBlank()) return ""
        val file = File(path)
        val usable = runCatching {
            val meta = ZipFile(file).use { zip ->
                val entry = zip.getEntry(META_JSON_FILENAME)
                if (entry == null || entry.isDirectory || entry.size !in 1L..500000L) GpuDriverMetadata()
                else zip.getInputStream(entry).use { GpuDriverMetadata(it, entry.size) }
            }
            org.kodama.ui.KodamaDriverArchive.usable(file, meta.name, meta.libraryName, meta.minApi, Build.VERSION.SDK_INT)
        }.getOrDefault(false)
        if (!usable) Log.info("[Kodama] Selected driver unavailable or invalid; using system driver for this launch")
        return if (usable) path else ""
    }

    fun getDrivers(): MutableList<Pair<String, GpuDriverMetadata>> {''')
    # Resolve per-game selection without rewriting its preference. Only the emulator path uses this installer.
    vm=p/'model/DriverViewModel.kt'
    old='''        val selectedDriverFile = File(StringSetting.DRIVER_PATH.getString())
        val selectedDriverMetadata = GpuDriverHelper.customDriverSettingData
        if (GpuDriverHelper.installedCustomDriverData == selectedDriverMetadata) {
            setDriverReady()
            return
        }

        viewModelScope.launch {
            withContext(Dispatchers.IO) {
                if (selectedDriverMetadata.name == null) {
                    GpuDriverHelper.installDefaultDriver()
                    setDriverReady()
                    return@withContext
                }

                if (selectedDriverFile.exists()) {
                    GpuDriverHelper.installCustomDriver(selectedDriverFile)
                } else {
                    GpuDriverHelper.installDefaultDriver()
                }
                setDriverReady()
            }
        }'''
    new='''        val configuredPath = StringSetting.DRIVER_PATH.getString()
        viewModelScope.launch {
            val loaded = withContext(Dispatchers.IO) {
                try {
                    val path = if (GpuDriverHelper.supportsCustomDriverLoading())
                        GpuDriverHelper.kodamaResolveDriverPath(configuredPath) else ""
                    val selected = if (path.isEmpty()) GpuDriverMetadata() else GpuDriverHelper.getMetadataFromZip(File(path))
                    if (GpuDriverHelper.installedCustomDriverData != selected) {
                        if (path.isEmpty() || !GpuDriverHelper.installCustomDriver(File(path))) {
                            GpuDriverHelper.installDefaultDriver()
                        }
                    }
                    true
                } catch (e: kotlinx.coroutines.CancellationException) {
                    throw e
                } catch (e: Exception) {
                    android.util.Log.w("Kodama", "Custom driver preparation failed; trying system driver", e)
                    try {
                        GpuDriverHelper.installDefaultDriver()
                        true
                    } catch (cancelled: kotlinx.coroutines.CancellationException) {
                        throw cancelled
                    } catch (failure: Exception) {
                        android.util.Log.e("Kodama", "System driver preparation failed", failure)
                        false
                    }
                }
            }
            if (loaded) {
                val active = GpuDriverHelper.installedCustomDriverData
                val systemTitle = EdenApplication.appContext.getString(R.string.system_gpu_driver)
                _selectedDriverTitle.value = active.name ?: systemTitle
                _selectedDriverVersion.value = active.version ?: NativeLibrary.getVulkanDriverVersion().takeIf { !it.isNullOrEmpty() } ?: systemTitle
                _isDriverReady.value = true
            } else {
                android.widget.Toast.makeText(EdenApplication.appContext, "GPU driver initialization failed. Return to the library and check the driver settings.", android.widget.Toast.LENGTH_LONG).show()
            }
        }'''
    change(vm,old,new)
    # Preserve user-imported files even if a file changes between validation and installation.
    change(helper,'''        val metadata = getMetadataFromZip(driver)
        if (metadata.name == null) {
            driver.delete()
            return false
        }''','''        val metadata = getMetadataFromZip(driver)
        if (metadata.name == null || metadata.minApi > Build.VERSION.SDK_INT) return false''')
    change(helper,'!entry.isDirectory && entry.name.lowercase().contains(".json")','!entry.isDirectory && entry.name == META_JSON_FILENAME')
    # Settings default off, existing explicit user choice remains. Disk shader cache stays enabled.
    settings=main/'jni/android_settings.h'
    change(settings,'show_performance_overlay{linkage, true,','show_performance_overlay{linkage, false,')
    change(settings,'show_soc_overlay{linkage, true,','show_soc_overlay{linkage, false,')
    frag=p/'fragments/EmulationFragment.kt'
    change(frag,'    private fun updateShowStatsOverlay() {','    private fun updateShowStatsOverlay() {\n        perfStatsRunnable?.let { perfStatsUpdateHandler.removeCallbacks(it) }')
    change(frag,'    private fun updateSocOverlay() {','    private fun updateSocOverlay() {\n        socRunnable?.let { socUpdateHandler.removeCallbacks(it) }')
    change(frag,"File(\"/proc/self/statm\").readLines()[0].split(' ')[1].toLong() * 4096 / 1000000", "File(\"/proc/self/statm\").bufferedReader().use { it.readLine() }.split(' ')[1].toLong() * android.system.Os.sysconf(android.system.OsConstants._SC_PAGESIZE) / 1000000")
    # Native gameplay runs in another process. Carry preference on intent; don't poll SharedPreferences.
    launcher=root/'src/android/app/src/mainline/java/io/github/zortos293/eden/banana/BananaLauncher.kt'
    change(launcher,'        HokkaidoBridge.play(activity, plan, themes, app != null && ThemeHelper.isNightMode(app))','''        HokkaidoBridge.play(activity, plan, themes, app != null && ThemeHelper.isNightMode(app),
            org.kodama.ui.KodamaPerformance.sustained(activity))''')
    bridge=banana/'src/main/java/dev/nxnative/android/HokkaidoBridge.java'
    change(bridge,'public static void play(Context c, Plan plan, int[] themes, boolean night) {','public static void play(Context c, Plan plan, int[] themes, boolean night, boolean kodamaSustained) {')
    change(bridge,'.putExtra(EXTRA_THEMES, themes).putExtra(EXTRA_NIGHT, night));','.putExtra(EXTRA_THEMES, themes).putExtra(EXTRA_NIGHT, night)\n                .putExtra("kodama_sustained", kodamaSustained));')
    native=banana/'upstream/main/java/dev/nxnative/android/GameActivity.java'
    change(native,'        super.onCreate(saved);\n        fitOrientation();','''        super.onCreate(saved);
        android.os.PowerManager power = (android.os.PowerManager)getSystemService(POWER_SERVICE);
        if (power != null && power.isSustainedPerformanceModeSupported()) {
            getWindow().setSustainedPerformanceMode(getIntent().getBooleanExtra("kodama_sustained", false));
        }
        fitOrientation();''')
    prefs=banana/'upstream/main/java/dev/nxnative/android/Prefs.java'
    change(prefs,'getBoolean("overlay", true)','getBoolean("overlay", false)')
    # Fix embedded diagnostic provider identity; use actual Context at URI construction instead of changing IDs elsewhere.
    gradle=banana/'build.gradle.kts'
    grad=gradle.read_text()
    if grad.count('com.eden.eden_nx2')!=3: raise ValueError('Unexpected Banana application identity configuration')
    changes[gradle]=grad.replace('com.eden.eden_nx2','org.kodama.emulator')
    # Include selected palette in theme list also passed to Banana's in-game settings.
    theme=p/'utils/ThemeHelper.kt'
    change(theme,'''        return if (BooleanSetting.BLACK_BACKGROUNDS.getBoolean() && isNightMode(activity)) {
            intArrayOf(base, R.style.ThemeOverlay_Eden_Dark)
        } else {
            intArrayOf(base)
        }''','''        val baseThemes = if (BooleanSetting.BLACK_BACKGROUNDS.getBoolean() && isNightMode(activity)) {
            intArrayOf(base, R.style.ThemeOverlay_Eden_Dark)
        } else {
            intArrayOf(base)
        }
        val kodamaTheme = org.kodama.ui.KodamaAppearance.style(activity)
        return if (kodamaTheme != 0) baseThemes + kodamaTheme else baseThemes''')
    changes[main/'java/org/kodama/ui/KodamaDriverArchive.java']=ARCHIVE_JAVA
    # 0.64: carry an explicit first-start policy flag through the native engine interface.
    # A game config file, existing native settings, or a curated preset always wins.
    change(game, 'engine.launch(activity, path, game.title, driver, game.saveDir, window, emulate)',
        'engine.launch(activity, path, game.title, driver, game.saveDir, window, automatic, emulate)')
    change(game, '        val (driver, window) = gameSettings(game, useCustom)',
        '        val automatic = autoGraphics(activity, game)\n        val (driver, window) = gameSettings(game, useCustom)')
    change(game, 'engine.prepareShaders(activity, path, game.title, driver, game.saveDir, window, emulate)',
        'engine.prepareShaders(activity, path, game.title, driver, game.saveDir, window, automatic, emulate)')
    change(game, '        val (driver, window) = gameSettings(game, true)',
        '        val automatic = autoGraphics(activity, game)\n        val (driver, window) = gameSettings(game, true)')
    change(game, '    private fun windowOf(setup: Int): String {',
        '    private fun autoGraphics(context: Context, game: Game): Boolean =\n        org.kodama.ui.KodamaPerformance.automaticGraphics(context) &&\n            !SettingsFile.getCustomSettingsFile(game).exists()\n\n    private fun windowOf(setup: Int): String {')
    iface=p/'utils/NativeEngineUi.kt'
    old='        window: String,\n        emulate: () -> Unit'
    text=iface.read_text()
    if text.count(old)!=2: raise ValueError('Native engine interface changed')
    changes[iface]=text.replace(old,'        window: String,\n        autoGraphics: Boolean,\n        emulate: () -> Unit')
    text=changes[launcher]
    if text.count(old)!=2: raise ValueError('Native launcher signatures changed')
    text=text.replace(old,'        window: String,\n        autoGraphics: Boolean,\n        emulate: () -> Unit')
    for old,new,count in [
        ('        val window: String,\n        val emulate:', '        val window: String,\n        val autoGraphics: Boolean,\n        val emulate:',1),
        ('Start(activity, gamePath, title, driverZip, saveDir, window, emulate)', 'Start(activity, gamePath, title, driverZip, saveDir, window, autoGraphics, emulate)',2),
        ('                                start.window\n','                                start.window,\n                                start.autoGraphics\n',1)]:
        if text.count(old)!=count: raise ValueError('Native launcher hook changed: '+old)
        text=text.replace(old,new)
    changes[launcher]=text
    change(bridge,'String saveDir, String window) throws IOException {','String saveDir, String window, boolean autoGraphics) throws IOException {')
    change(bridge, '            Prefs.gameWindow(c, id, window);',
        '            Profile profile = Profile.of(id);\n'
        '            boolean simpleWindow = profile != null && "window".equals(profile.resolution) && ResPresets.presets(profile).isEmpty();\n'
        '            String chosen = KodamaGraphicsPolicy.initialWindow(window, autoGraphics,\n'
        '                !Prefs.of(c).contains(given), Prefs.ownResolution(c, id), simpleWindow);\n'
        '            if (!autoGraphics || Prefs.of(c).contains(given) || !Prefs.ownResolution(c, id)) {\n'
        '                Prefs.gameWindow(c, id, chosen);\n'
        '            }')
    # 0.65: keep the upstream recommendation path available when no driver was explicitly configured.
    # Carry the raw selection's emptiness independently of resolution automation; an invalid custom
    # archive must still fall back to the system, not unexpectedly choose another custom driver.
    change(game, 'val (driver, window) = gameSettings(game, useCustom)',
        'val (driver, window, defaultDriver) = gameSettings(game, useCustom)')
    change(game, 'val (driver, window) = gameSettings(game, true)',
        'val (driver, window, defaultDriver) = gameSettings(game, true)')
    for method in ('launch', 'prepareShaders'):
        change(game, f'engine.{method}(activity, path, game.title, driver, game.saveDir, window, automatic, emulate)',
            f'engine.{method}(activity, path, game.title, driver, game.saveDir, window, automatic, automatic && defaultDriver, emulate)')
    change(game, 'private fun gameSettings(game: Game, useCustom: Boolean): Pair<String, String>',
        'private fun gameSettings(game: Game, useCustom: Boolean): Triple<String, String, Boolean>')
    change(game, 'val driver = GpuDriverHelper.kodamaResolveDriverPath(StringSetting.DRIVER_PATH.getString(needsGlobal))',
        'val configuredDriver = StringSetting.DRIVER_PATH.getString(needsGlobal)\n        val driver = GpuDriverHelper.kodamaResolveDriverPath(configuredDriver)')
    change(game, 'return driver to window', 'return Triple(driver, window, configuredDriver.isBlank())')
    for path in (iface, launcher):
        text=changes[path]
        old='        autoGraphics: Boolean,\n        emulate: () -> Unit'
        if text.count(old)!=2: raise ValueError('Automatic driver interface hook changed')
        changes[path]=text.replace(old,'        autoGraphics: Boolean,\n        autoDriver: Boolean,\n        emulate: () -> Unit')
    text=changes[launcher]
    for old,new,count in [
        ('        val autoGraphics: Boolean,\n        val emulate:', '        val autoGraphics: Boolean,\n        val autoDriver: Boolean,\n        val emulate:',1),
        ('Start(activity, gamePath, title, driverZip, saveDir, window, autoGraphics, emulate)', 'Start(activity, gamePath, title, driverZip, saveDir, window, autoGraphics, autoDriver, emulate)',2),
        ('                                start.autoGraphics\n','                                start.autoGraphics,\n                                start.autoDriver\n',1)]:
        if text.count(old)!=count: raise ValueError('Automatic driver launch hook changed: '+old)
        text=text.replace(old,new)
    changes[launcher]=text
    change(bridge,'String saveDir, String window, boolean autoGraphics) throws IOException {',
        'String saveDir, String window, boolean autoGraphics, boolean autoDriver) throws IOException {')
    change(bridge, '        if (driverZip == null || driverZip.isEmpty()) {\n            GpuDriver.choice(c, id, GpuDriver.SYSTEM);',
        '        if (driverZip == null || driverZip.isEmpty()) {\n'
        '            if (KodamaDriverPolicy.keepNativeSelection(autoDriver, driverZip)) {\n'
        '                // Keep explicit native picks; absent a pick, upstream matches known driver facts.\n'
        '                GpuDriver.Info selected = GpuDriver.selected(c, id);\n'
        '                driverName = selected == null ? null : selected.dir.getName();\n'
        '                android.util.Log.i("Kodama", "Native driver: " + (driverName == null ? "system" : driverName));\n'
        '            } else {\n'
        '                GpuDriver.choice(c, id, GpuDriver.SYSTEM);\n'
        '            }')
    changes[banana/'src/main/java/dev/nxnative/android/KodamaDriverPolicy.java']=DRIVER_POLICY
    # Catch a driver archive that passed the cheap metadata check but failed actual installation.
    change(bridge, '            driverName = installedDriver(c, new File(driverZip)).dir.getName();\n            GpuDriver.choice(c, id, driverName);', '            try {\n                driverName = installedDriver(c, new File(driverZip)).dir.getName();\n                GpuDriver.choice(c, id, driverName);\n            } catch (IOException | RuntimeException failure) {\n                android.util.Log.w("Kodama", "Native driver installation failed; using system driver", failure);\n                driverName = null;\n                GpuDriver.choice(c, id, GpuDriver.SYSTEM);\n            }')
    changes[banana/'src/main/java/dev/nxnative/android/KodamaGraphicsPolicy.java']=GRAPHICS_POLICY
    # 0.66: the native game previously woke its UI every 500 ms even with stats off.
    # Keep normal diagnostics available, but only schedule their recurring work when visible.
    change(native, '    private void fpsTick() {\n        if (stopped || paused) { ui.postDelayed(this::fpsTick, 2000); return; }',
        '''    private final Runnable kodamaFpsRun = this::fpsTick;

    // Called on lifecycle and overlay preference changes; at most one pending tick.
    void kodamaRefreshOverlay() {
        ui.removeCallbacks(kodamaFpsRun);
        if (!started || stopped) return;
        if (!overlayOn()) {
            // Clear native overlay pixels once even if the game is paused.
            tagBlock.host(null);
            fpsBlock.host(null);
            fps.setVisibility(View.GONE);
            tag.setVisibility(View.GONE);
            return;
        }
        if (!paused && resumedNow) ui.post(kodamaFpsRun);
    }

    private void fpsTick() {
        if (!started || stopped || paused || !resumedNow) return;
        if (!overlayOn()) { kodamaRefreshOverlay(); return; }''')
    # There are two initial scheduling sites plus one recurring scheduling site.
    text=changes[native]
    old='ui.postDelayed(this::fpsTick, 500);'
    if text.count(old)!=3: raise ValueError('Native overlay scheduling hooks changed')
    text=text.replace(old,'ui.postDelayed(kodamaFpsRun, 500);',1)
    text=text.replace(old,'kodamaRefreshOverlay();')
    changes[native]=text
    change(native, '        updateHandle(controls == null || controls.normalVisible());\n    }',
        '        updateHandle(controls == null || controls.normalVisible());\n        kodamaRefreshOverlay();\n    }')
    change(native, '        paused = true;\n        Native.lifecycle(4);',
        '        paused = true;\n        ui.removeCallbacks(kodamaFpsRun);\n        Native.lifecycle(4);')
    change(native, '        Native.lifecycle(5);\n        if (resumedNow)',
        '        Native.lifecycle(5);\n        kodamaRefreshOverlay();\n        if (resumedNow)')
    change(native, '        Native.lifecycle(3);\n        Native.motionRotation',
        '        Native.lifecycle(3);\n        kodamaRefreshOverlay();\n        Native.motionRotation')
    change(native, '        resumedNow = false;\n        if (started)',
        '        resumedNow = false;\n        ui.removeCallbacks(kodamaFpsRun);\n        if (started)')
    change(native, '    @Override protected void onStop() {\n        if (started)',
        '    @Override protected void onStop() {\n        ui.removeCallbacks(kodamaFpsRun);\n        if (started)')
    overlay=banana/'upstream/main/java/dev/nxnative/android/Overlay.java'
    change(overlay, 'master.setOnCheckedChangeListener((v, on) -> { Prefs.overlay(c, on); for (CheckBox b : items) b.setEnabled(on); });',
        'master.setOnCheckedChangeListener((v, on) -> { Prefs.overlay(c, on); for (CheckBox b : items) b.setEnabled(on); if (c instanceof GameActivity) ((GameActivity)c).kodamaRefreshOverlay(); });')
    # 0.67: stop the 40 ms rumble envelope worker once all motors are quiet.
    # Keep the same envelope and motor amplitude mapping; serialize sends and stops
    # so an old tick cannot restart a vibrator after mute or teardown.
    rumble=banana/'upstream/main/java/dev/nxnative/android/Rumble.java'
    changes[rumble]=patch_rumble(rumble.read_text())
    change(native, '        ui.removeCallbacksAndMessages(null);\n        if (rumble != null) rumble.stopAll();',
        '        ui.removeCallbacksAndMessages(null);\n        if (rumble != null) rumble.close();')
    changes[native]=patch_pad_poll(changes[native])
    # 0.69: share a single consistent shader index read per watcher tick.
    shader_index=banana/'upstream/main/java/dev/nxnative/android/LayerPending.java'
    shader_watch=banana/'upstream/main/java/dev/nxnative/android/LayerWatch.java'
    changes[shader_index]=patch_shader_index(shader_index.read_text())
    changes[shader_watch]=patch_shader_watch(shader_watch.read_text())
    change(native, '        layerView.setText(text);',
        '        if (!android.text.TextUtils.equals(layerView.getText(), text)) layerView.setText(text);')

    for path,text in changes.items(): path.write_text(text)
    notice=root/'KODAMA_PORT_NOTICE.md'
    if notice.exists():
        with notice.open('a') as f:
            f.write('\nKodama 0.69 targets the audited upstream revision 54f8579b5fec8a6040b4eae9430fbce941b2a015. Adds launch-time driver archive checks and system fallback, RAM admission on the common engine start path, sustained-performance window hint for both engines, default-off diagnostics, and UI corrections. Adds a conservative first-launch native graphics recommendation for plain window profiles and system fallback if native driver installation fails. Automatic native driver mode preserves existing native picks and enables upstream recommendations when the main app has no custom driver or game configuration. Native diagnostics now stop their recurring overlay callbacks when disabled, paused or backgrounded; re-enable or resume restarts one callback chain. Native rumble worker now shuts down at silence or stop and restarts on demand; activity teardown closes its worker. Controller player polling now stops while no pad is connected or the game is suspended; disconnects also reset stale rumble routes. Shader watcher uses a single request listing and index parse per tick, and avoids redundant label updates. Existing fast-core pinning defaults remain unchanged. No automatic fastest-driver benchmark, native allocator cap or verified performance improvement. Upstream licenses and credits retained.\n')
    print('Kodama 0.69: graphics policy, memory admission, diagnostics, controllers and shader index efficiency staged.')


def install(repo):
    workflow=repo/'.github/workflows/nx2-build.yml'; port=repo/'engine-port'
    if not workflow.is_file() or not (port/'kodama_ui_update.py').is_file(): raise ValueError('Run from the Kodama repository after v0.60 is installed')
    text=workflow.read_text(); anchor='      - name: Preserve source modifications\n'
    for required in ('Integrate Kodama appearance','Compile Kodama Android interface first','Prepare SDL and check Kotlin','glslang-tools','setup-android@v4'):
        if required not in text: raise ValueError('Existing build step missing: '+required+'; no changes made')
    if STEP not in text:
        if text.count(anchor)!=1: raise ValueError('Workflow anchor changed; no changes made')
        text=text.replace(anchor,STEP+anchor,1)
    target=port/'kodama_performance_update.py'
    if pathlib.Path(__file__).resolve()!=target.resolve(): shutil.copy2(__file__,target)
    workflow.write_text(text)
    print('Installed Kodama v0.61 patch. Commit only engine-port/kodama_performance_update.py and .github/workflows/nx2-build.yml.')


class Tests(unittest.TestCase):
    def fixture(self,root):
        java=root/'src/android/app/src/main/java'; dest=java/'org/kodama/ui'; dest.mkdir(parents=True)
        (dest/'KodamaAppearance.java').touch()
        (dest/'KodamaSettingsHeader.java').write_text('setOnClickListener(v -> KodamaAppearance.choose(getContext()));\ncanvas.drawText("Gold theme", x,y,paint);')
        a=java/'EmulationActivity.kt'; a.write_text('class EmulationActivity {\n    override fun onCreate(savedInstanceState: Bundle?) {\n        super.onCreate(savedInstanceState)\n        setup()\n    }\n    companion object {\n        fun launch(context: Context, game: Game) {\n            start(context,game)\n        }\n    }\n}\n'); return a,dest
    def test_stage(self):
        with tempfile.TemporaryDirectory() as d:
            a,p=self.fixture(pathlib.Path(d)); stage(pathlib.Path(d)); text=a.read_text()
            self.assertLess(text.index('allowLaunch(context)'),text.index('start(context,game)'))
            self.assertLess(text.index('super.onCreate'),text.index('configureWindow(this)'))
            self.assertIn('KodamaSetupHelp.menu',(p/'KodamaSettingsHeader.java').read_text())
            self.assertIn('https://en-americas-support.nintendo.com',(p/'KodamaSetupHelp.java').read_text())
    def test_required_engine_hook_missing(self):
        with tempfile.TemporaryDirectory() as d:
            root=pathlib.Path(d); a,p=self.fixture(root); orig=a.read_text()
            with self.assertRaisesRegex(ValueError, 'Missing pinned gameplay engine hook'):
                stage(root, require_engine=True)
            self.assertEqual(a.read_text(),orig)
            self.assertFalse((p/'KodamaPerformance.java').exists())
    def test_missing_hook(self):
        with tempfile.TemporaryDirectory() as d:
            a,p=self.fixture(pathlib.Path(d)); a.write_text(a.read_text().replace('fun launch','fun other')); orig=a.read_text()
            with self.assertRaises(ValueError): stage(pathlib.Path(d))
            self.assertEqual(a.read_text(),orig); self.assertFalse((p/'KodamaPerformance.java').exists())
    def test_install(self):
        with tempfile.TemporaryDirectory() as d:
            root=pathlib.Path(d); (root/'engine-port').mkdir(); (root/'engine-port/kodama_ui_update.py').touch(); (root/'.github/workflows').mkdir(parents=True)
            w=root/'.github/workflows/nx2-build.yml'; orig='      - uses: android-actions/setup-android@v4.0.3\n      - run: sudo apt-get install glslang-tools\n      - name: Integrate Kodama appearance\n      - name: Preserve source modifications\n      - name: Prepare SDL and check Kotlin\n      - name: Compile Kodama Android interface first\n'; w.write_text(orig)
            install(root); install(root); self.assertEqual(w.read_text().replace(STEP,''),orig); self.assertEqual(w.read_text().count(STEP),1)
    def test_driver_archive(self):
        import zipfile
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d); (p/'KodamaDriverArchive.java').write_text(ARCHIVE_JAVA)
            h=bytearray(64); h[:6]=b"\x7fELF\x02\x01"; h[16]=3; h[18]=183
            for name,header,meta in [('good',h,True),('wrong',bytes(64),True),('nometa',h,False)]:
                with zipfile.ZipFile(p/(name+'.zip'),'w') as z:
                    if meta: z.writestr('meta.json','{}')
                    z.writestr('libvulkan.so',header)
            (p/'DriverTest.java').write_text('''import java.io.File; import org.kodama.ui.KodamaDriverArchive;
public class DriverTest { static void check(boolean x){if(!x)throw new AssertionError();}
public static void main(String[] args){File p=new File(args[0]); File good=new File(p,"good.zip");
check(KodamaDriverArchive.usable(good,"Driver","libvulkan.so",33,36));
check(!KodamaDriverArchive.usable(good,"Driver","libvulkan.so",37,36));
check(!KodamaDriverArchive.usable(good,"Driver","../libvulkan.so",33,36));
check(!KodamaDriverArchive.usable(good,"Driver","missing.so",33,36));
check(!KodamaDriverArchive.usable(new File(p,"wrong.zip"),"Driver","libvulkan.so",33,36));
check(!KodamaDriverArchive.usable(new File(p,"nometa.zip"),"Driver","libvulkan.so",33,36));
check(!KodamaDriverArchive.usable(new File(p,"missing.zip"),"Driver","libvulkan.so",33,36));
check(!KodamaDriverArchive.usable(good,null,"libvulkan.so",33,36)); }}''')
            subprocess.run(['javac','-d',str(p),str(p/'KodamaDriverArchive.java'),str(p/'DriverTest.java')],check=True)
            subprocess.run(['java','-cp',str(p),'DriverTest',str(p)],check=True)
    def test_graphics_policy(self):
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d); (p/'KodamaGraphicsPolicy.java').write_text(GRAPHICS_POLICY)
            (p/'GraphicsTest.java').write_text('''package dev.nxnative.android;
public class GraphicsTest {
 public static void main(String[] args) {
  for (String window : new String[]{"1920x1080", "original", "1280x720", "2560x1440", null})
   for(int bits=0;bits<16;bits++) {
    String actual=KodamaGraphicsPolicy.initialWindow(window,(bits&1)!=0,(bits&2)!=0,(bits&4)!=0,(bits&8)!=0);
    String expected=bits==11 && "1920x1080".equals(window)?"1280x720":window;
    if(!java.util.Objects.equals(actual,expected)) throw new AssertionError(bits+":"+window+":"+actual);
   }
 }
}''')
            subprocess.run(['javac','-d',str(p),str(p/'KodamaGraphicsPolicy.java'),str(p/'GraphicsTest.java')],check=True)
            subprocess.run(['java','-cp',str(p),'dev.nxnative.android.GraphicsTest'],check=True)
    def test_native_driver_policy(self):
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d); (p/'KodamaDriverPolicy.java').write_text(DRIVER_POLICY)
            (p/'NativeDriverTest.java').write_text('''package dev.nxnative.android;
public class NativeDriverTest {
 public static void main(String[] args) {
  for (boolean auto : new boolean[]{false,true})
   for (String zip : new String[]{null,"","/driver.zip"," "}) {
    boolean expected=auto&&(zip==null||zip.isEmpty());
    if(KodamaDriverPolicy.keepNativeSelection(auto,zip)!=expected) throw new AssertionError();
   }
 }
}''')
            subprocess.run(['javac','-d',str(p),str(p/'KodamaDriverPolicy.java'),str(p/'NativeDriverTest.java')],check=True)
            subprocess.run(['java','-cp',str(p),'dev.nxnative.android.NativeDriverTest'],check=True)
    def test_shader_hooks(self):
        index = '    static Set<String> pending(File root) { return pending(root, null); }'
        patched = patch_shader_index(index)
        self.assertEqual(patched.count('forRows(root, version,'), 1)
        self.assertIn('s.pending.remove(k)', patched)
        watch = "\n".join(['java.util.Set<String> pend = LayerPending.pending(root, version);',
            'LayerPending.requested(root), LayerPending.builtKeys(root, version)',
            'nBuilt = LayerPending.built(root, version);', 'int s = LayerPending.settled(root, version);'])
        patched = patch_shader_watch(watch)
        self.assertEqual(patched.count('LayerPending.kodamaSnapshot('), 1)
        self.assertIn('snapshot.settled', patched)
        self.assertIn('snapshot.builtKeys', patched)
        with self.assertRaises(ValueError): patch_shader_watch(watch.replace('int s =', 'int other ='))

    def test_memory_policy(self):
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d); (p/'KodamaMemoryPolicy.java').write_text(POLICY)
            (p/'Test.java').write_text('''import org.kodama.ui.KodamaMemoryPolicy; public class Test { public static void main(String[] x) { long g=1L<<30; for(int a=0;a<=16;a++){long b=KodamaMemoryPolicy.budget(16*g,a*g,g,false); long expect=Math.min(8*g,Math.min(3*a*g/4,Math.max(0,a*g-2*g))); if(b!=expect) throw new AssertionError(a+":"+b); if(KodamaMemoryPolicy.allowLaunch(16*g,a*g,g,false)!=(a>1)) throw new AssertionError("admission "+a);} if(KodamaMemoryPolicy.budget(16*g,10*g,5*g,false)!=5*g || KodamaMemoryPolicy.budget(16*g,12*g,g,true)!=0 || KodamaMemoryPolicy.budget(16*g,17*g,g,false)!=0)throw new AssertionError(); if(KodamaMemoryPolicy.budget(16*g,10*g,g,false)!=15*g/2)throw new AssertionError(); if(KodamaMemoryPolicy.allowLaunch(16*g,12*g,g,true) || !KodamaMemoryPolicy.allowLaunch(0,0,0,false) || KodamaMemoryPolicy.allowLaunch(0,0,0,true) || !KodamaMemoryPolicy.allowLaunch(16*g,5*g,g,false)) throw new AssertionError("pressure policy"); }}''')
            subprocess.run(['javac','-d',str(p),str(p/'KodamaMemoryPolicy.java'),str(p/'Test.java')],check=True); subprocess.run(['java','-cp',str(p),'Test'],check=True)

if __name__=='__main__':
    parser=argparse.ArgumentParser(); parser.add_argument('--test',action='store_true'); parser.add_argument('--stage',type=pathlib.Path); args=parser.parse_args()
    try:
        if args.test: unittest.main(argv=[sys.argv[0]])
        elif args.stage: stage(args.stage.resolve(), require_engine=True)
        else: install(pathlib.Path.cwd())
    except (ValueError,OSError) as e: sys.exit(str(e))
