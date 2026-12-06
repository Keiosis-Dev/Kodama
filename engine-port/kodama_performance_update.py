#!/usr/bin/env python3
"""Kodama v0.61: add launch RAM gate, optional sustained performance and setup help.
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
    public static final long MIN_GAME = 6 * GIB;
    public static final long MIN_RESERVE = 2 * GIB;
    public static final long MAX_GAME = 8 * GIB;
    private KodamaMemoryPolicy() {}
    public static long budget(long total, long available, long threshold, boolean low) {
        if (low || total <= 0 || available < 0 || available > total || threshold < 0 || threshold > total) return 0;
        long reserve = Math.max(MIN_RESERVE, threshold);
        long fraction = available - available / 4 - (available % 4 == 0 ? 0 : 1);
        long budget = Math.min(MAX_GAME, Math.min(fraction, Math.max(0, available - reserve)));
        return budget >= MIN_GAME ? budget : 0;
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
        if (b >= KodamaMemoryPolicy.MIN_GAME) return true;
        String available = m == null ? "unknown" : String.format(Locale.US,"%.1f GiB",m.availMem/(double)KodamaMemoryPolicy.GIB);
        Toast.makeText(c,"Not enough available RAM for Kodama's 6 GiB game budget. Available: " + available + ". Close other apps and retry.",Toast.LENGTH_LONG).show();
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
            "\nEstimated game budget: " + (b == 0 ? "below minimum" : String.format(Locale.US,"%.1f GiB",b/(double)KodamaMemoryPolicy.GIB)) +
            "\nMinimum: 6 GiB; Android reserve: at least 2 GiB." +
            "\nSustained performance: " + (supported(c)?(sustained(c)?"On":"Off"):"Not supported by Android on this device") +
            "\nThis is a launch estimate, not a native memory limit. No continuous monitoring.";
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
            .setItems(new String[]{"Gold theme","Performance & memory","Switch 1 / Switch 2 setup resources"},(d,i)->{
                if(i==0) KodamaAppearance.choose(a);
                else if(i==1) performance(a);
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

def stage(root):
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
    def test_memory_policy(self):
        with tempfile.TemporaryDirectory() as d:
            p=pathlib.Path(d); (p/'KodamaMemoryPolicy.java').write_text(POLICY)
            (p/'Test.java').write_text('''import org.kodama.ui.KodamaMemoryPolicy; public class Test { public static void main(String[] x) { long g=1L<<30; for(int a=0;a<=16;a++){long b=KodamaMemoryPolicy.budget(16*g,a*g,g,false); if(a<8 ? b!=0 : b<6*g || b>8*g || b>a*g-2*g) throw new AssertionError(a+":"+b);} if(KodamaMemoryPolicy.budget(16*g,10*g,5*g,false)!=0 || KodamaMemoryPolicy.budget(16*g,12*g,g,true)!=0 || KodamaMemoryPolicy.budget(16*g,17*g,g,false)!=0)throw new AssertionError(); if(KodamaMemoryPolicy.budget(16*g,10*g,g,false)!=15*g/2)throw new AssertionError(); }}''')
            subprocess.run(['javac','-d',str(p),str(p/'KodamaMemoryPolicy.java'),str(p/'Test.java')],check=True); subprocess.run(['java','-cp',str(p),'Test'],check=True)

if __name__=='__main__':
    parser=argparse.ArgumentParser(); parser.add_argument('--test',action='store_true'); parser.add_argument('--stage',type=pathlib.Path); args=parser.parse_args()
    try:
        if args.test: unittest.main(argv=[sys.argv[0]])
        elif args.stage: stage(args.stage.resolve())
        else: install(pathlib.Path.cwd())
    except (ValueError,OSError) as e: sys.exit(str(e))
