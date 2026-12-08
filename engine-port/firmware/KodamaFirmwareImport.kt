// SPDX-License-Identifier: GPL-3.0-or-later
package io.github.zortos293.eden.utils

import java.io.File
import java.io.IOException
import java.util.UUID

/** Import into a sibling staging directory, keeping the existing NAND until verification. */
internal object KodamaFirmwareImport {
    @Synchronized
    fun install(target: File, extract: (File) -> Unit, reloadAndStatus: () -> Int): Int {
        val parent = target.parentFile ?: throw IOException("No firmware parent")
        if (!parent.isDirectory && !parent.mkdirs()) throw IOException("Cannot create firmware parent")
        val backup = File(parent, "kodama-firmware-backup")
        if (backup.exists()) throw IOException("Previous firmware backup needs recovery")
        val staging = File(parent, "kodama-firmware-stage-${UUID.randomUUID()}")
        if (!staging.mkdir()) throw IOException("Cannot create staging directory")
        var movedOld = false
        var movedNew = false
        try {
            extract(staging)
            val files = staging.listFiles() ?: throw IOException("Cannot list firmware")
            if (files.isEmpty() || files.any { !it.isFile || !it.name.endsWith(".nca", true) || it.length() == 0L }) {
                throw IOException("Expected nonempty NCA files at ZIP root")
            }
            if (target.exists()) {
                if (!target.isDirectory || !target.renameTo(backup)) throw IOException("Cannot preserve previous firmware")
                movedOld = true
            }
            if (!staging.renameTo(target)) throw IOException("Cannot activate staged firmware")
            movedNew = true
            val status = reloadAndStatus()
            if (status !in 1..2) throw IOException("Installed system version unreadable")
            // Failure to remove the backup is nonfatal: leave it for recovery rather than risk data loss.
            if (movedOld) backup.deleteRecursively()
            return status
        } catch (e: Exception) {
            if (movedNew && !target.renameTo(staging)) {
                throw IOException("Cannot move failed import; previous firmware backup retained", e)
            }
            if (movedOld && !backup.renameTo(target)) {
                throw IOException("Cannot restore previous firmware backup", e)
            }
            if (movedOld || movedNew) {
                try { reloadAndStatus() } catch (reload: Exception) { e.addSuppressed(reload) }
            }
            throw e
        } finally {
            staging.deleteRecursively()
        }
    }
}
