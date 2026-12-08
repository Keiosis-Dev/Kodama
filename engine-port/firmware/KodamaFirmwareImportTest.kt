// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.zortos293.eden.utils
import java.io.File
import java.io.IOException
import java.nio.file.Files

fun main() {
    val parent=Files.createTempDirectory("kodama-fw-test").toFile()
    val target=File(parent,"registered")
    val old=File(target,"old.nca")
    val fresh=File(target,"new.nca")
    val backup=File(parent,"kodama-firmware-backup")
    fun valid(dir: File) { File(dir,"new.nca").writeText("new") }
    fun fail(extract: (File)->Unit, verify: ()->Int) {
        try { KodamaFirmwareImport.install(target,extract,verify); error("Unexpected success") }
        catch (_: IOException) { }
    }
    try {
        target.mkdirs(); old.writeText("old")
        fail({}, {error("Should not reload empty archive")}); check(old.readText()=="old")
        fail({File(it,"empty.nca").createNewFile()}, {error("Should not reload empty file")}); check(old.exists())
        fail({File(it,"wrapped").mkdir()}, {error("Should not reload wrapped archive")}); check(old.exists())
        fail({valid(it); throw IOException("cancel")}, {error("Should not reload cancelled archive")}); check(old.exists())
        var reloads=0
        fail(::valid,{reloads++; if (fresh.exists()) 0 else 2}); check(reloads==2 && old.exists() && !fresh.exists() && !backup.exists())
        fail(::valid,{throw IOException("reload failure")}); check(old.exists() && !fresh.exists())
        backup.mkdirs(); fail(::valid,{2}); check(old.exists() && backup.exists()); backup.deleteRecursively()
        check(KodamaFirmwareImport.install(target,::valid,{1})==1); check(fresh.exists() && !old.exists() && !backup.exists())
        target.deleteRecursively(); fail(::valid,{0}); check(!target.exists())
        check(KodamaFirmwareImport.install(target,::valid,{2})==2); check(fresh.exists())
        check(parent.listFiles()!!.map{it.name}==listOf("registered"))
        println("10 firmware import scenarios passed")
    } finally { parent.deleteRecursively() }
}
