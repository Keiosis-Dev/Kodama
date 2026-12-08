#!/usr/bin/env python3
"""Correct the system splash and resume palette on staged, pinned Android source.
SPDX-License-Identifier: GPL-3.0-or-later
"""
from pathlib import Path
import sys, re, xml.etree.ElementTree as ET

def stage(root):
    main=root/'src/android/app/src/main'; res=main/'res'
    theme=res/'values/themes.xml'; palettes=res/'values/kodama_gold_themes.xml'
    helper=main/'java/io/github/zortos293/eden/utils/ThemeHelper.kt'
    changes={}
    def change(p, old, new):
        t=changes.get(p,p.read_text())
        if t.count(old)!=1: raise ValueError(f'Unexpected hook in {p}: {old}')
        changes[p]=t.replace(old,new)
    change(theme,'<item name="windowSplashScreenBackground">@color/eden_background</item>', '<item name="windowSplashScreenBackground">#080808</item>')
    change(theme,'<item name="windowSplashScreenAnimatedIcon">@drawable/ic_eden_splash</item>', '<item name="windowSplashScreenAnimatedIcon">@mipmap/kodama_launcher</item>')
    change(theme,'<item name="postSplashScreenTheme">@style/Theme.EdenNX2.Main</item>', '<item name="postSplashScreenTheme">@style/KodamaStartingTheme</item>')
    tree=ET.fromstring(palettes.read_text()); gold=tree.find("style[@name='KodamaGold0']")
    if gold is None: raise ValueError('Kodama palette missing')
    base=ET.Element('style',{'name':'KodamaStartingTheme','parent':'Theme.Eden.Main'})
    for item in gold: base.append(ET.fromstring(ET.tostring(item)))
    # XML theme can be selected before Activity.onCreate and before preferences load.
    change(theme,'</resources>',ET.tostring(base,encoding='unicode')+'\n</resources>')
    # MainActivity tracks the final theme resource. Don't reapply the base palette on every resume.
    change(helper,'''        val currentTheme = (activity as ThemeProvider).themeId
        setTheme(activity)
        if (currentTheme != (activity as ThemeProvider).themeId) {
            activity.recreate()
        }''','''        val selected = org.kodama.ui.KodamaAppearance.style(activity)
        if ((activity as ThemeProvider).themeId != selected) {
            activity.recreate()
        }''')
    # Explicit drawable bypassed theme attributes and used day/night Eden background.
    layouts=list(res.glob('layout*/activity_main.xml'))
    if not layouts: raise ValueError('Main layouts missing')
    for p in layouts:
        change(p,'android:background="@drawable/eden_background_gradient"','android:background="?attr/colorSurface"')
    for p,t in changes.items():
        if p.suffix=='.xml': ET.fromstring(t)
    for p,t in changes.items(): p.write_text(t)
    print(f'Kodama v0.99 splash, resume and main background staged in {len(changes)} files')

if __name__=='__main__':
    if len(sys.argv)!=2: sys.exit('Usage: patch_kodama_resume.py UPSTREAM_STAGE')
    stage(Path(sys.argv[1]))
