package com.gamescrcpy.companion

import android.content.Context
import android.content.Intent

object ComputerActions {
    fun connect(context: Context, entry: ComputerEntry) {
        if (!ComputerList.connectable(entry) || entry.pc.isEmpty()) {
            return
        }
        context.startForegroundService(
            Intent(context, CompanionService::class.java)
                .setAction(CompanionService.ACTION_CONNECT_TO)
                .putExtra(CompanionService.EXTRA_PC, entry.pc),
        )
    }
}
