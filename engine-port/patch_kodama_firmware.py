#!/usr/bin/env python3
"""Stage Android firmware verification and palette fixes on pinned NX2 source."""
# SPDX-License-Identifier: GPL-3.0-or-later
from pathlib import Path
import sys
import xml.etree.ElementTree as ET


def stage(root):
    main = root / 'src/android/app/src/main'
    java = main / 'java/io/github/zortos293/eden'
    changes = {}
    def replace(path, old, new):
        t = changes.get(path, path.read_text())
        if t.count(old) != 1:
            raise ValueError(f'Unexpected firmware/theme hook: {path}: {old[:80]}')
        changes[path] = t.replace(old, new)

    native = main / 'jni/native.cpp'
    t = native.read_text()
    start = t.index('bool isFirmwarePresent() {')
    end = t.index('jboolean Java_io_github_zortos293_eden_NativeLibrary_gameRequiresFirmware', start)
    replace(native, t[start:end], '''// Read only the installed system-version NCA. The service-level reader may synthesize
// a version archive; that fallback must never be used as proof of installation.
static bool ReadInstalledFirmware(Service::Set::FirmwareVersionFormat& version) {
    const auto* nand = EmulationSession::GetInstance().System().GetFileSystemController().GetSystemNANDContents();
    if (!nand) return false;
    auto nca = nand->GetEntry(0x0100000000000809ULL, FileSys::ContentRecordType::Data);
    if (!nca || nca->GetStatus() != Loader::ResultStatus::Success) return false;
    auto raw = nca->GetRomFS();
    if (!raw) return false;
    auto romfs = FileSys::ExtractRomFS(std::move(raw));
    if (!romfs) return false;
    auto file = romfs->GetFile("file");
    return file && file->GetSize() == sizeof(version) &&
           file->ReadObject(&version) == sizeof(version) && version.major != 0 &&
           version.display_version.front() != '\\0' &&
           std::find(version.display_version.begin(), version.display_version.end(), '\\0') != version.display_version.end();
}

static bool HasReadableMiiEditor() {
    const auto* nand = EmulationSession::GetInstance().System().GetFileSystemController().GetSystemNANDContents();
    if (!nand) return false;
    auto nca = nand->GetEntry(static_cast<u64>(Service::AM::AppletProgramId::MiiEdit),
                              FileSys::ContentRecordType::Program);
    return nca && nca->GetStatus() == Loader::ResultStatus::Success;
}

bool isFirmwarePresent() {
    Service::Set::FirmwareVersionFormat version{};
    return ReadInstalledFirmware(version);
}

jboolean Java_io_github_zortos293_eden_NativeLibrary_isFirmwareAvailable(JNIEnv* env, jclass clazz) {
    return isFirmwarePresent();
}

// 0 = version unreadable/missing; 1 = readable version, missing/unreadable Mii applet;
// 2 = both checks pass. Neither check certifies the entire firmware package.
jint Java_io_github_zortos293_eden_NativeLibrary_kodamaFirmwareStatus(JNIEnv* env, jclass clazz) {
    if (!isFirmwarePresent()) return 0;
    return HasReadableMiiEditor() ? 2 : 1;
}

jstring Java_io_github_zortos293_eden_NativeLibrary_firmwareVersion(JNIEnv* env, jclass clazz) {
    Service::Set::FirmwareVersionFormat version{};
    if (!ReadInstalledFirmware(version)) return Common::Android::ToJString(env, "N/A");
    return Common::Android::ToJString(env, std::string(version.display_version.data()));
}

''')
    replace(java/'NativeLibrary.kt', '    external fun isFirmwareAvailable(): Boolean', '''    external fun isFirmwareAvailable(): Boolean

    /** 0: unreadable/missing version, 1: version readable but Mii applet unavailable, 2: both readable. */
    external fun kodamaFirmwareStatus(): Int''')
    replace(java/'adapters/GameAdapter.kt', '''            if (NativeLibrary.gameRequiresFirmware(game.programId) && !NativeLibrary.isFirmwareAvailable()) {''', '''            val firmwareStatus = if (NativeLibrary.gameRequiresFirmware(game.programId)) {
                NativeLibrary.kodamaFirmwareStatus()
            } else 2
            if (firmwareStatus != 2) {''')
    replace(java/'adapters/GameAdapter.kt', 'activity.getString(R.string.loader_requires_firmware_description),', '''activity.getString(if (firmwareStatus == 1)
                                R.string.kodama_firmware_mii_missing else R.string.kodama_firmware_unreadable),''')
    installer = java/'utils/InstallableActions.kt'
    t = installer.read_text()
    start = t.index('        val filterNCA = FilenameFilter')
    end = t.index('\n        }.apply {\n            onDialogComplete = onComplete', start)
    replace(installer, t[start:end], '''        val firmwarePath = File(NativeConfig.getNandDir() + "/system/Contents/registered/")
        ProgressDialogFragment.newInstance(
            activity,
            R.string.firmware_installing
        ) { progressCallback, _ ->
            try {
                val status = KodamaFirmwareImport.install(firmwarePath, { destination ->
                    FileUtil.unzipToInternalStorage(result.toString(), destination) { max, progress ->
                        if (progressCallback(max, progress)) throw java.io.IOException("Import cancelled")
                        false
                    }
                }, {
                    NativeLibrary.initializeSystem(true)
                    NativeLibrary.kodamaFirmwareStatus()
                })
                homeViewModel.setCheckKeys(true)
                if (status == 2) {
                    activity.getString(R.string.kodama_firmware_verified)
                } else {
                    activity.getString(R.string.kodama_firmware_mii_missing)
                }
            } catch (e: Exception) {
                Log.error("[KodamaFirmware] Import failed: ${e.message}")
                MessageDialogFragment.newInstance(
                    titleId = R.string.firmware_installed_failure,
                    descriptionId = R.string.kodama_firmware_import_failed
                )
            }''')
    # Do not inherit explicit Eden pink button/background colors from its dialog overlay.
    palettes = main/'res/values/kodama_gold_themes.xml'
    tree = ET.fromstring(palettes.read_text())
    for palette in list(tree.findall('style')):
        name = palette.get('name')
        if not name.startswith('KodamaGold'):
            raise ValueError('Unexpected palette')
        colors = {item.get('name'): item.text for item in palette.findall('item')}
        overlay = name+'Dialog'
        button = name+'DialogButton'
        ET.SubElement(palette, 'item', {'name':'materialAlertDialogTheme'}).text='@style/'+overlay
        dialog = ET.SubElement(tree,'style',{'name':overlay,'parent':'ThemeOverlay.Material3.MaterialAlertDialog'})
        values = {'colorPrimary':colors['colorPrimary'], 'colorSecondary':colors['colorSecondary'],
                  'colorSurface':colors['colorSurfaceVariant'], 'colorSurfaceContainerHigh':colors['colorSurfaceVariant'],
                  'colorOnSurface':colors['colorOnSurface'], 'colorOnSurfaceVariant':colors['colorOnSurfaceVariant'],
                  'android:textColorPrimary':colors['colorOnSurface'], 'android:textColorSecondary':colors['colorOnSurfaceVariant'],
                  'android:colorBackground':colors['colorSurfaceVariant']}
        for role in ('Positive','Negative','Neutral'):
            values['buttonBar'+role+'ButtonStyle']='@style/'+button
        for key,value in values.items(): ET.SubElement(dialog,'item',{'name':key}).text=value
        b=ET.SubElement(tree,'style',{'name':button,'parent':'Widget.Material3.Button.TextButton.Dialog'})
        ET.SubElement(b,'item',{'name':'android:textColor'}).text=colors['colorPrimary']
        ET.SubElement(b,'item',{'name':'rippleColor'}).text=colors['colorPrimaryContainer']
    changes[palettes]=ET.tostring(tree,encoding='unicode')+'\n'
    theme=main/'res/values/themes.xml'
    tree=ET.fromstring(theme.read_text())
    starting=tree.find("style[@name='KodamaStartingTheme']")
    if starting is None: raise ValueError('v0.99 starting theme missing')
    ET.SubElement(starting,'item',{'name':'materialAlertDialogTheme'}).text='@style/KodamaGold0Dialog'
    changes[theme]=ET.tostring(tree,encoding='unicode')+'\n'
    strings=main/'res/values/strings.xml'
    # Preserve CDATA in upstream strings, only append new entries.
    replace(strings,'</resources>', '''    <string name="kodama_firmware_unreadable">This game needs firmware components. Kodama could not read the installed system version. Firmware may be absent, incomplete or unreadable with the current keys. You can try launching anyway.</string>
    <string name="kodama_firmware_mii_missing">Kodama can read the installed firmware version, but the Mii Editor component is missing or unreadable. Some games may not work correctly.</string>
    <string name="kodama_firmware_verified">Firmware imported. System version and Mii Editor checks passed.</string>
    <string name="kodama_firmware_import_failed">The import could not be verified. Check that the ZIP contains nonempty NCA files at its root and that the matching keys are installed. The previous firmware is retained or backed up if recovery was needed.</string>
</resources>''')
    helper=java/'utils/KodamaFirmwareImport.kt'
    if helper.exists(): raise ValueError('Firmware helper already exists')
    changes[helper]=(Path(__file__).parent/'firmware/KodamaFirmwareImport.kt').read_text()
    # Preserve original XML formatting and CDATA in themes by changing only its starting style.
    orig=theme.read_text()
    marker='<style name="KodamaStartingTheme"'
    idx=orig.index(marker)
    pos=orig.index('</style>',idx)
    changes[theme]=orig[:pos]+'<item name="materialAlertDialogTheme">@style/KodamaGold0Dialog</item>'+orig[pos:]
    for p,t in changes.items():
        if p.suffix=='.xml': ET.fromstring(t)
    for p,t in changes.items(): p.write_text(t)
    print(f'Kodama firmware and dialog update staged in {len(changes)} files')

if __name__=='__main__':
    if len(sys.argv)!=2: sys.exit('Usage: patch_kodama_firmware.py UPSTREAM_STAGE')
    stage(Path(sys.argv[1]))
