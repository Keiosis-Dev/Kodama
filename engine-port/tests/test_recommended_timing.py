#!/usr/bin/env python3
"""Exercise actual patched Kotlin launch and timing logic with simulated Android/JNI state."""
from pathlib import Path
import argparse, subprocess, tempfile, xml.etree.ElementTree as ET

p = argparse.ArgumentParser(); p.add_argument('checkout', type=Path); p.add_argument('--structural-only', action='store_true'); a = p.parse_args()
main = a.checkout/'src/android/app/src/main'; java = main/'java/io/github/zortos293/eden'
fragment = (java/'fragments/EmulationFragment.kt').read_text()
engine = (java/'utils/GameEngine.kt').read_text()
quick = (java/'dialogs/QuickSettings.kt').read_text()
resources = ET.parse(main/'res/values/kodama_normal_speed.xml').getroot()
assert resources.find("string[@name='kodama_recommended_timing']") is not None
assert 'if (currentDrawer() && index in fpsValues.indices)' in fragment
assert 'restoreTiming(false)' in fragment and 'restoreTiming(true)' in fragment
assert 'switchView.isAttachedToWindow || !emulationFragment.canEditQuickSettings()' in quick
assert 'chanhed && slider.isAttachedToWindow && emulationFragment.canEditQuickSettings()' in quick
if a.structural_only:
    print('Timing UI and resource structural checks passed'); raise SystemExit(0)
launch = engine[engine.index('    private fun gameSettings('):engine.index('    /**\n     * Removes the game\'s save folder')].replace('private fun gameSettings', 'fun gameSettings', 1)
restore = fragment[fragment.index('            fun currentDrawer()'):fragment.index('            if (shouldUseCustom)',fragment.index('            fun currentDrawer()'))]
stubs = r'''
data class Game(val id: Int)
object NativeConfig {
    var loaded = false; var opens = 0; var closes = 0; var reloads = 0; var globalSaves = 0; var customSaves = 0
    fun isPerGameConfigLoaded() = loaded
    fun unloadPerGameConfig() { loaded = false; closes++ }
    fun reloadGlobalConfig() { reloads++ }
    fun saveGlobalConfig() { check(!loaded); globalSaves++ }
    fun savePerGameConfig() { check(loaded); customSaves++ }
}
object SettingsFile {
    var exists = false
    fun getCustomSettingsFile(game: Game) = this
    fun exists() = exists
    fun loadCustomConfig(game: Game) { NativeConfig.loaded = true; NativeConfig.opens++ }
}
object GpuDriverHelper {
    var fail = false
    fun kodamaResolveDriverPath(path: String): String { if (fail) error("driver failure"); return path }
}
object StringSetting {
    val DRIVER_PATH = this
    fun getString(global: Boolean) = if(global) "" else "custom"
}
class Setting(var value: Int = 0, var global: Boolean = true) {
    fun getInt(needsGlobal: Boolean) = if(needsGlobal) 3 else 2
    fun setInt(n: Int) { value = n }
    fun setShort(n: Short) { value = n.toInt() }
    fun setBoolean(n: Boolean) { value = if(n) 1 else 0 }
}
object IntSetting { val RENDERER_RESOLUTION = Setting(); val KODAMA_FPS_CHOICE = Setting(60) }
object ShortSetting { val RENDERER_SPEED_LIMIT = Setting(400) }
object BooleanSetting { val RENDERER_USE_SPEED_LIMIT = Setting() }
object NativeLibrary { var speed = false; var fps = 60; fun setStandardSpeedLimit(n: Boolean) { speed = n }; fun setKodamaLiveFpsChoice(n: Int) { fps = n } }
fun windowOf(n: Int) = "window$n"
var game = Game(1); var shouldUseCustom = false; var quickSettingsGeneration = 1L; var open = true
fun canEditQuickSettings() = open && shouldUseCustom == NativeConfig.isPerGameConfigLoaded()
var rebuilt = 0
fun addQuickSettings() { rebuilt++; quickSettingsGeneration++ }
'''
body = r'''
fun main() {
    check(gameSettings(game,true)==Triple("","window3",true)); check(NativeConfig.opens==0)
    SettingsFile.exists=true
    check(gameSettings(game,true)==Triple("custom","window2",false)); check(NativeConfig.opens==1 && NativeConfig.closes==1 && NativeConfig.reloads==1)
    GpuDriverHelper.fail=true; check(runCatching { gameSettings(game,true) }.isFailure); check(!NativeConfig.loaded && NativeConfig.closes==2 && NativeConfig.reloads==2)
    GpuDriverHelper.fail=false; NativeConfig.loaded=true
    check(gameSettings(game,true)==Triple("custom","window2",false)); check(NativeConfig.opens==2 && NativeConfig.loaded)
    check(gameSettings(game,false)==Triple("","window3",true)); check(NativeConfig.loaded)
    NativeConfig.loaded=false
    for (custom in listOf(false,true)) for (auto in listOf(false,true)) for (condition in 0..4) {
        shouldUseCustom=custom; NativeConfig.loaded=custom; open=true; game=Game(1)
        val generation=quickSettingsGeneration; val targetGame=game; val customScope=shouldUseCustom
        ShortSetting.RENDERER_SPEED_LIMIT.value=400; BooleanSetting.RENDERER_USE_SPEED_LIMIT.value=0; IntSetting.KODAMA_FPS_CHOICE.value=60; NativeLibrary.fps=60; NativeLibrary.speed=false
        val before=rebuilt; val gs=NativeConfig.globalSaves; val cs=NativeConfig.customSaves
        when(condition) { 1 -> open=false; 2 -> quickSettingsGeneration++; 3 -> game=Game(2); 4 -> NativeConfig.loaded=!custom }
        RESTORE
        restoreTiming(auto)
        if(condition==0) {
            check(rebuilt==before+1 && ShortSetting.RENDERER_SPEED_LIMIT.value==100 && BooleanSetting.RENDERER_USE_SPEED_LIMIT.value==1 && NativeLibrary.speed)
            check(ShortSetting.RENDERER_SPEED_LIMIT.global==!custom && BooleanSetting.RENDERER_USE_SPEED_LIMIT.global==!custom)
            check(IntSetting.KODAMA_FPS_CHOICE.value==(if(auto) 0 else 60) && NativeLibrary.fps==(if(auto) 0 else 60))
            check(NativeConfig.globalSaves==gs+(if(custom) 0 else 1) && NativeConfig.customSaves==cs+(if(custom) 1 else 0))
        } else check(rebuilt==before && ShortSetting.RENDERER_SPEED_LIMIT.value==400 && NativeConfig.globalSaves==gs && NativeConfig.customSaves==cs)
    }
    println("5 launch scenarios and 20 timing/profile scenarios passed")
}
'''
with tempfile.TemporaryDirectory() as d:
    source=Path(d)/'Test.kt'; jar=Path(d)/'test.jar'
    source.write_text(stubs+launch+body.replace('RESTORE',restore))
    subprocess.run(['kotlinc',str(source),'-include-runtime','-d',str(jar)],check=True,timeout=90)
    subprocess.run(['java','-jar',str(jar)],check=True,timeout=15)
