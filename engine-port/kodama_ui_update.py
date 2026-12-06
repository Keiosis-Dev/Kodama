#!/usr/bin/env python3
"""Kodama 0.60: staged upstream Android UI integration. GPL-3.0-or-later.
Run without arguments from the Kodama repository to install the CI patch.
Run --stage PATH after prepare_nx2.py; --test runs local fixture tests.
"""
import argparse
import base64
import pathlib
import re
import shutil
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

A = '{http://schemas.android.com/apk/res/android}'
ET.register_namespace('android', A[1:-1]); ET.register_namespace('app', 'http://schemas.android.com/apk/res-auto'); ET.register_namespace('tools', 'http://schemas.android.com/tools')
PALETTES = [('Metallic Gold','#D4AF37'),('Royal Gold','#FFD700'),('Antique Gold','#B9975B'),('Champagne Gold','#F7E7CE'),('Rose Gold','#B76E79'),('Dark Gold','#996515')]
PACKAGE = 'org.kodama.ui'
MARK = '// Kodama 0.60 appearance integration'
JAVA = r'''// SPDX-License-Identifier: GPL-3.0-or-later
package org.kodama.ui;

import android.app.Activity;
import android.content.Context;
import android.content.ContextWrapper;
import android.content.Intent;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.content.res.Resources;
import android.util.AttributeSet;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.ImageView;
import androidx.appcompat.widget.AppCompatImageView;
import com.google.android.material.dialog.MaterialAlertDialogBuilder;
import java.util.concurrent.atomic.AtomicBoolean;

public final class KodamaAppearance {
    private static final String[] NAMES = {__NAMES__};
    private static final int[] COLORS = {__COLORS__};
    private static final AtomicBoolean SHOWN = new AtomicBoolean(false);
    private KodamaAppearance() {}
    static int selected(Context c) {
        int n = c.getSharedPreferences("kodama_appearance", Context.MODE_PRIVATE).getInt("gold_palette",0);
        return n >= 0 && n < NAMES.length ? n : 0;
    }
    static int accent(Context c) { return COLORS[selected(c)]; }
    public static int style(Context c) {
        int[] styles = {io.github.zortos293.eden.R.style.KodamaGold0, io.github.zortos293.eden.R.style.KodamaGold1,
            io.github.zortos293.eden.R.style.KodamaGold2, io.github.zortos293.eden.R.style.KodamaGold3,
            io.github.zortos293.eden.R.style.KodamaGold4, io.github.zortos293.eden.R.style.KodamaGold5};
        return styles[selected(c)];
    }
    public static void apply(Activity a) {
        int id = style(a);
        if (id != 0) a.getTheme().applyStyle(id, true);
    }
    static Activity activity(Context c) {
        while (c instanceof ContextWrapper) {
            if (c instanceof Activity) return (Activity)c;
            Context next = ((ContextWrapper)c).getBaseContext();
            if (next == c || next == null) break;
            c = next;
        }
        return c instanceof Activity ? (Activity)c : null;
    }
    static void choose(Context c) {
        Activity a = activity(c);
        if (a == null || a.isFinishing()) return;
        new MaterialAlertDialogBuilder(a).setTitle("Gold theme")
            .setSingleChoiceItems(NAMES, selected(a), (dialog, which) -> {
                int old = selected(a);
                if (which >= 0 && which < NAMES.length && which != old) {
                    a.getSharedPreferences("kodama_appearance", Context.MODE_PRIVATE)
                        .edit().putInt("gold_palette",which).apply();
                    dialog.dismiss();
                    a.recreate();
                } else dialog.dismiss();
            }).setNegativeButton(android.R.string.cancel,null).show();
    }
    // One short, local splash per process, only for an ordinary launcher entry.
    public static void startup(Activity a) {
        Intent intent = a.getIntent();
        if (intent == null || !Intent.ACTION_MAIN.equals(intent.getAction()) || a.isFinishing()) return;
        if (!SHOWN.compareAndSet(false,true)) return;
        int image = io.github.zortos293.eden.R.drawable.kodama_startup;
        View content = a.findViewById(android.R.id.content);
        if (image == 0 || !(content instanceof ViewGroup)) return;
        ViewGroup parent = (ViewGroup)content;
        FrameLayout cover = new FrameLayout(a);
        cover.setBackgroundColor(Color.BLACK);
        cover.setClickable(true);
        cover.setFocusable(false);
        ImageView logo = new ImageView(a);
        logo.setImageResource(image);
        logo.setScaleType(ImageView.ScaleType.FIT_CENTER);
        logo.setContentDescription("Kodama");
        cover.addView(logo,new FrameLayout.LayoutParams(-1,-1));
        parent.addView(cover,new ViewGroup.LayoutParams(-1,-1));
        Runnable remove = () -> { if (cover.getParent() == parent) parent.removeView(cover); };
        cover.setOnClickListener(v -> { cover.removeCallbacks(remove); remove.run(); });
        cover.postDelayed(remove,750L);
    }
}
'''
HEADER = r'''// SPDX-License-Identifier: GPL-3.0-or-later
package org.kodama.ui;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.util.AttributeSet;
import androidx.appcompat.widget.AppCompatImageView;

/** Preserves the upstream logo_image ImageView binding while giving it a Kodama wordmark and theme control. */
public final class KodamaSettingsHeader extends AppCompatImageView {
    private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
    public KodamaSettingsHeader(Context c, AttributeSet attrs) {
        super(c,attrs);
        setContentDescription("Kodama. Change gold theme");
        setFocusable(true); setClickable(true);
        setOnClickListener(v -> KodamaAppearance.choose(getContext()));
    }
    @Override protected void onDraw(Canvas canvas) {
        float density = getResources().getDisplayMetrics().density;
        float sp = getResources().getDisplayMetrics().scaledDensity;
        float w = getWidth(), h = getHeight();
        paint.setTextAlign(Paint.Align.CENTER);
        paint.setTypeface(Typeface.create("sans-serif",Typeface.BOLD));
        paint.setColor(KodamaAppearance.accent(getContext()));
        paint.setTextSize(Math.min(30*sp,w/5f));
        float left = w*0.08f, right = w*0.92f, top = h*0.12f, bottom = h*0.88f;
        paint.setStyle(Paint.Style.STROKE); paint.setStrokeWidth((isFocused()?2:1)*density);
        canvas.drawRoundRect(left,top,right,bottom,12*density,12*density,paint);
        paint.setStyle(Paint.Style.FILL);
        paint.setTypeface(Typeface.create("sans-serif",Typeface.NORMAL));
        paint.setTextSize(Math.min(14*sp,w/9f));
        paint.setColor(0xfff7e7ce);
        canvas.drawText("Gold theme",w/2,(top+bottom-paint.ascent()-paint.descent())/2,paint);
    }
}
'''
# PNG wordmark is embedded below, derived from text, not the user's startup artwork.
WORDMARK_B64 = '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'


def close_brace(text, start):
    """Find a Kotlin block end while ignoring ordinary strings/comments."""
    level=0; i=start
    while i<len(text):
        if text.startswith('//',i):
            end=text.find('\n',i); i=len(text) if end<0 else end; continue
        if text.startswith('/*',i):
            depth=1; i+=2
            while depth and i<len(text):
                if text.startswith('/*',i): depth+=1; i+=2
                elif text.startswith('*/',i): depth-=1; i+=2
                else: i+=1
            continue
        if text.startswith('"""',i):
            end=text.find('"""',i+3)
            if end<0: break
            i=end+3; continue
        if text[i] in "\"'":
            q=text[i]; i+=1
            while i<len(text):
                if text[i]=='\\': i+=2; continue
                if text[i]==q: i+=1; break
                i+=1
            continue
        if text[i]=='{': level+=1
        if text[i]=='}':
            level-=1
            if level==0: return i
        i+=1
    raise ValueError('Cannot locate Kotlin function end')


def hook(text, pattern, call):
    matches=list(re.finditer(pattern,text,re.M))
    if len(matches)!=1: raise ValueError('Expected one function for '+call)
    end=close_brace(text,matches[0].end()-1)
    line=text.rfind('\n',0,end)+1
    if text[line:end].strip(): # also works on single-line fixture
        return text[:end]+'\n        '+MARK+'\n        '+call+'\n    '+text[end:]
    indent=text[line:end]
    return text[:line]+indent+'    '+MARK+'\n'+indent+'    '+call+'\n'+text[line:]


def palette_xml(extra_attrs):
    root=ET.Element('resources')
    for i,(_,gold) in enumerate(PALETTES):
        style=ET.SubElement(root,'style',{'name':'KodamaGold'+str(i),'parent':''})
        light='#F7E7CE'; black='#080808'; dark='#17130C'; medium='#272014'
        values={'colorPrimary':gold,'colorOnPrimary':black,'colorPrimaryContainer':medium,'colorOnPrimaryContainer':light,
                'colorSecondary':gold,'colorOnSecondary':black,'colorSecondaryContainer':medium,'colorOnSecondaryContainer':light,
                'colorTertiary':gold,'colorOnTertiary':black,'colorTertiaryContainer':medium,'colorOnTertiaryContainer':light,
                'colorSurface':black,'colorOnSurface':light,'colorOnBackground':light,'colorSurfaceVariant':dark,'colorOnSurfaceVariant':light,
                'colorOutline':gold,'colorOutlineVariant':'#66532C','android:colorBackground':black,'android:windowBackground':black,
                'android:statusBarColor':black,'android:navigationBarColor':black,'android:windowLightStatusBar':'false',
                'android:windowLightNavigationBar':'false','android:colorAccent':gold,'colorControlActivated':gold}
        for name in ('colorSurfaceContainer','colorSurfaceContainerLow','colorSurfaceContainerLowest','colorSurfaceContainerHigh','colorSurfaceContainerHighest','colorSurfaceDim','colorSurfaceBright','colorSurfaceTint'):
            if name in extra_attrs: values[name]=gold if name=='colorSurfaceTint' else (black if name in ('colorSurfaceContainerLowest','colorSurfaceDim') else dark)
        for k,v in values.items(): ET.SubElement(style,'item',{'name':k}).text=v
    return ET.tostring(root,encoding='unicode')+'\n'


def stage(root):
    app=root/'src/android/app'; main=app/'src/main'; res=main/'res'
    if not (res/'drawable-nodpi/kodama_startup.png').is_file(): raise ValueError('Run existing prepare_nx2.py first; startup artwork missing')
    helpers=list((main/'java').rglob('ThemeHelper.kt')); activities=list((main/'java').rglob('MainActivity.kt'))
    if len(helpers)!=1 or len(activities)!=1: raise ValueError('Cannot uniquely find upstream ThemeHelper and MainActivity')
    helper=helpers[0]; activity=activities[0]
    changes={}
    changes[helper]=hook(helper.read_text(),r'\bfun\s+setTheme\s*\(\s*activity\s*:\s*AppCompatActivity\s*\)\s*(?::\s*Unit\s*)?\{',PACKAGE+'.KodamaAppearance.apply(activity)')
    changes[activity]=hook(activity.read_text(),r'\boverride\s+fun\s+onCreate\s*\(\s*\w+\s*:\s*Bundle\?\s*\)\s*\{',PACKAGE+'.KodamaAppearance.startup(this)')
    # Patch only app-facing brand strings; keep copyright, third-party notices and URLs untouched.
    labels=0; settings=0; library=0; attrs=set()
    for resources in app.glob('src/*/res'):
        for f in resources.glob('values*/*.xml'):
            text=f.read_text()
            attrs.update(re.findall(r'<item\s+name="([\w:]+)"',text))
            def brand(m):
                nonlocal labels
                if m.group(2).strip()=='Kodama': return m.group(0)
                labels+=1; return m.group(1)+'Kodama'+m.group(3)
            out=re.sub(r'(<string\s+name="(?:app_name|app_name_mainline|app_name_debug|app_name_chromeos)"[^>]*>)([^<]*)(</string>)',brand,text)
            if out!=text: changes[f]=out
        for f in resources.glob('layout*/*.xml'):
            text=f.read_text(); out=text
            if f.name=='fragment_home_settings.xml':
                tree=ET.fromstring(text, parser=ET.XMLParser(target=ET.TreeBuilder(insert_comments=True)))
                logos=[e for e in tree.iter() if e.get(A+'id','').split('/')[-1]=='logo_image']
                if len(logos)==1:
                    node=logos[0]
                    if not node.tag.endswith('ImageView'): raise ValueError('Settings logo is not an ImageView: '+str(f))
                elif not logos:
                    # Pinned NX2 uses a toolbar and RecyclerView, not an image header.
                    containers=[e for e in tree.iter() if e.get(A+'id','').split('/')[-1]=='linear_layout_settings']
                    toolbars=[e for e in tree.iter() if e.get(A+'id','').split('/')[-1]=='toolbar_home_settings']
                    if len(containers)!=1 or len(toolbars)!=1: raise ValueError('Unknown settings layout: '+str(f))
                    toolbar=toolbars[0]
                    toolbar.set('{http://schemas.android.com/apk/res-auto}title','@string/kodama_brand_name')
                    toolbar.set('{http://schemas.android.com/apk/res-auto}titleCentered','true')
                    toolbar.set('{http://schemas.android.com/apk/res-auto}titleTextColor','?attr/colorPrimary')
                    node=ET.Element(PACKAGE+'.KodamaSettingsHeader',{A+'id':'@+id/kodama_settings_controls',A+'layout_gravity':'center_horizontal'})
                    containers[0].insert(0,node)
                else: raise ValueError('Ambiguous settings logo layout: '+str(f))
                node.tag=PACKAGE+'.KodamaSettingsHeader'
                node.set(A+'layout_width','240dp'); node.set(A+'layout_height','64dp' if not logos else '100dp')
                node.set(A+'layout_marginTop','12dp'); node.set(A+'layout_marginBottom','12dp')
                node.attrib.pop(A+'layout_marginVertical',None)
                node.attrib.pop(A+'src',None); node.attrib.pop('{http://schemas.android.com/apk/res-auto}srcCompat',None)
                out=ET.tostring(tree,encoding='unicode')+'\n'; settings+=1
            else:
                # Only wordmark assets, not third-party logos, game covers or about-page credits.
                if any(key in f.name for key in ('home','games','main','search','toolbar')):
                    out,n=re.subn(r'@drawable/(?:ic_yuzu_title|ic_yuzu_named|ic_eden_title|ic_eden_named)\b','@drawable/kodama_wordmark',out)
                    library+=n
            if f.name=='fragment_games.xml':
                tree=ET.fromstring(out, parser=ET.XMLParser(target=ET.TreeBuilder(insert_comments=True)))
                titles=[e for e in tree.iter() if e.get(A+'id','').split('/')[-1]=='title']
                if len(titles)==1:
                    titles[0].set(A+'text','@string/kodama_brand_name')
                    titles[0].set(A+'textColor','?attr/colorPrimary')
                    titles[0].set(A+'shadowColor','@android:color/transparent')
                    titles[0].set(A+'shadowRadius','0')
                    out=ET.tostring(tree,encoding='unicode')+'\n'
            if out!=text:
                ET.fromstring(out); changes[f]=out
    if not settings: raise ValueError('Expected settings header was not found; inspect upstream layout')
    if not labels and not library: print('NOTE: No old app-name labels or library wordmark references matched; check UI manually.')
    # Override explicit application or launcher activity brand assets, but preserve all intent routes.
    for f in app.glob('src/*/AndroidManifest.xml'):
        text=f.read_text(); tree=ET.fromstring(text)
        application=tree.find('application')
        if application is None: continue
        altered=False
        for e in [application]+list(application):
            if e is not application and (e.tag not in ('activity','activity-alias') or not any(c.get(A+'name') in ('android.intent.category.LAUNCHER','android.intent.category.LEANBACK_LAUNCHER') for c in e.findall('intent-filter/category'))): continue
            for key,val in [('label','@string/kodama_brand_name'),('icon','@mipmap/kodama_launcher'),('roundIcon','@mipmap/kodama_launcher')]:
                if e is application and f.parent.name!='main' and A+key not in e.attrib: continue
                if e.get(A+key)!=val: e.set(A+key,val); altered=True
        if altered:
            # Keep comments and namespace declarations, by modifying just tags in original XML.
            def tags(m):
                tag=m.group(0)
                for k,v in [('label','@string/kodama_brand_name'),('icon','@mipmap/kodama_launcher'),('roundIcon','@mipmap/kodama_launcher')]:
                    tag=re.sub(r'(android:'+k+r'\s*=\s*")[^"]*(")',lambda x:x[1]+v+x[2],tag)
                return tag
            # Only edit existing attributes on application and launcher entry tags. Existing main application is already patched.
            out=re.sub(r'<application\b[^>]*>',tags,text,count=1)
            for e in list(application):
                if e.tag not in ('activity','activity-alias') or not any(c.get(A+'name') in ('android.intent.category.LAUNCHER','android.intent.category.LEANBACK_LAUNCHER') for c in e.findall('intent-filter/category')): continue
                name=e.get(A+'name','')
                out=re.sub(r'<'+e.tag+r'\b[^>]*>',lambda m: tags(m) if re.search(r'android:name\s*=\s*"'+re.escape(name)+r'"',m[0]) else m[0],out)
            ET.fromstring(out)
            if out!=text: changes[f]=out
    changes[res/'values/kodama_gold_themes.xml']=palette_xml(attrs)
    j=main/'java/org/kodama/ui'
    changes[j/'KodamaAppearance.java']=JAVA.replace('__NAMES__',','.join('"'+n+'"' for n,_ in PALETTES)).replace('__COLORS__',','.join('0xff'+c[1:].lower() for _,c in PALETTES))
    changes[j/'KodamaSettingsHeader.java']=HEADER
    wordmark=res/'drawable-nodpi/kodama_wordmark.png'
    for p,s in changes.items():
        if p.suffix=='.xml': ET.fromstring(s)
    if wordmark.exists() or (j/'KodamaAppearance.java').exists(): raise ValueError('Already staged Kodama appearance; use clean checkout')
    for p,s in changes.items(): p.parent.mkdir(parents=True,exist_ok=True); p.write_text(s)
    wordmark.write_bytes(base64.b64decode(WORDMARK_B64))
    notice=root/'KODAMA_PORT_NOTICE.md'
    if notice.exists():
        with notice.open('a') as f: f.write('\nKodama 0.60 stages an Android theme overlay, settings header and startup artwork hook. Existing native engine, license and credits retained. Runtime behavior and gameplay not yet verified.\n')
    print(f'Kodama UI staged: {len(changes)} text files, {settings} settings layouts, {labels} name labels, {library} wordmark references. Native engine unchanged.')


def install(repo):
    workflow=repo/'.github/workflows/nx2-build.yml'
    if not workflow.is_file() or not (repo/'engine-port/prepare_nx2.py').is_file(): raise ValueError('Run from /workspaces/Kodama')
    text=workflow.read_text(); anchor='      - name: Preserve source modifications\n'
    block='      - name: Integrate Kodama appearance\n        run: |\n          python3 engine-port/kodama_ui_update.py --test\n          python3 engine-port/kodama_ui_update.py --stage "$RUNNER_TEMP/kodama-nx2"\n'
    if block not in text:
        if text.count(anchor)!=1: raise ValueError('Workflow anchor changed; inspect workflow')
        text=text.replace(anchor,block+anchor,1)
    # Keep all fixes made in the successful build. Refuse an older workflow rather than silently regress.
    if 'setup-android@v4' not in text or 'glslang-tools' not in text or 'Prepare SDL and check Kotlin' not in text:
        raise ValueError('Successful build fixes not found in local workflow; do not overwrite it')
    preflight_anchor='      - name: Attempt native upstream Android build\n'
    preflight='      - name: Compile Kodama Android interface first\n        run: |\n          cd "$RUNNER_TEMP/kodama-nx2/src/android"\n          bash ./gradlew --no-daemon :app:compileMainlineDebugJavaWithJavac\n'
    if preflight not in text:
        if text.count(preflight_anchor)!=1: raise ValueError('Native build step changed; inspect workflow')
        text=text.replace(preflight_anchor,preflight+preflight_anchor,1)
    target=repo/'engine-port/kodama_ui_update.py'; target.parent.mkdir(exist_ok=True)
    if pathlib.Path(__file__).resolve()!=target.resolve(): shutil.copy2(__file__,target)
    workflow.write_text(text)
    print('Installed the appearance integration in the existing successful workflow. Commit only the workflow and engine-port/kodama_ui_update.py.')


class Tests(unittest.TestCase):
    def fixture(self,root):
        main=root/'src/android/app/src/main'; res=main/'res'; java=main/'java/example'; java.mkdir(parents=True)
        (java/'ThemeHelper.kt').write_text('object ThemeHelper {\n fun setTheme(activity: AppCompatActivity) {\n val x = "}" // }\n if (true) { println(x) }\n }\n}')
        (java/'MainActivity.kt').write_text('class MainActivity {\n override fun onCreate(savedInstanceState: Bundle?) {\n super.onCreate(savedInstanceState)\n }\n}')
        (res/'drawable-nodpi').mkdir(parents=True); (res/'drawable-nodpi/kodama_startup.png').write_bytes(b'fixture')
        (res/'values').mkdir(); (res/'values/strings.xml').write_text('<resources><string name="app_name">Eden NX2</string><string name="credits">Eden Project</string></resources>')
        (res/'layout').mkdir(); (res/'layout/fragment_home_settings.xml').write_text('<LinearLayout xmlns:android="http://schemas.android.com/apk/res/android"><ImageView android:id="@+id/logo_image" android:layout_width="120dp" android:layout_height="120dp" android:src="@drawable/ic_yuzu"/><View android:id="@+id/other"/></LinearLayout>')
        (res/'layout/fragment_home.xml').write_text('<ImageView xmlns:android="http://schemas.android.com/apk/res/android" android:src="@drawable/ic_yuzu_named"/>')
        return main,res,java
    def test_stage(self):
        with tempfile.TemporaryDirectory() as d:
            root=pathlib.Path(d); main,res,java=self.fixture(root); stage(root)
            self.assertIn('KodamaAppearance.apply(activity)',(java/'ThemeHelper.kt').read_text())
            self.assertIn('KodamaAppearance.startup(this)',(java/'MainActivity.kt').read_text())
            self.assertEqual(len(ET.parse(res/'values/kodama_gold_themes.xml').getroot()),6)
            self.assertIn('Eden Project',(res/'values/strings.xml').read_text())
            self.assertIn('KodamaSettingsHeader',(res/'layout/fragment_home_settings.xml').read_text())
            self.assertIn('kodama_wordmark',(res/'layout/fragment_home.xml').read_text())
            self.assertEqual((res/'drawable-nodpi/kodama_startup.png').read_bytes(),b'fixture')
            self.assertTrue((res/'drawable-nodpi/kodama_wordmark.png').read_bytes().startswith(b'\x89PNG'))
            self.assertNotIn('__NAMES__',(main/'java/org/kodama/ui/KodamaAppearance.java').read_text())
    def test_unknown_hook_refused(self):
        with tempfile.TemporaryDirectory() as d:
            root=pathlib.Path(d); main,res,java=self.fixture(root); (java/'ThemeHelper.kt').write_text('unknown')
            with self.assertRaises(ValueError): stage(root)
            self.assertFalse((res/'values/kodama_gold_themes.xml').exists())
    def test_installer_preserves_workflow(self):
        with tempfile.TemporaryDirectory() as d:
            root=pathlib.Path(d); (root/'.github/workflows').mkdir(parents=True); (root/'engine-port').mkdir(); (root/'engine-port/prepare_nx2.py').touch()
            f=root/'.github/workflows/nx2-build.yml'; original='      - uses: android-actions/setup-android@v4.0.3\n      - name: Install shader tools\n        run: sudo apt-get install glslang-tools\n      - name: Preserve source modifications\n      - name: Prepare SDL and check Kotlin\n      - name: Attempt native upstream Android build\n'; f.write_text(original)
            install(root); changed=f.read_text(); self.assertIn('Integrate Kodama appearance',changed); self.assertIn('Prepare SDL and check Kotlin',changed); self.assertIn('glslang-tools',changed); self.assertIn('Compile Kodama Android interface first',changed); install(root); self.assertEqual(f.read_text(),changed)

if __name__=='__main__':
    p=argparse.ArgumentParser(); p.add_argument('--stage',type=pathlib.Path); p.add_argument('--test',action='store_true'); args=p.parse_args()
    try:
        if args.test: unittest.main(argv=[sys.argv[0]])
        elif args.stage: stage(args.stage.resolve())
        else: install(pathlib.Path.cwd())
    except (OSError,ValueError,ET.ParseError) as e: sys.exit(str(e))
