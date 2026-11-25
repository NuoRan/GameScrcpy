package com.gamescrcpy.companion

import android.app.AppOpsManager
import android.app.NotificationManager
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.database.ContentObserver
import android.net.Uri
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.provider.Settings
import java.util.concurrent.CopyOnWriteArrayList

object PermissionLedger {
    private const val ENABLED_INPUT_METHODS = "enabled_input_methods"

    fun interface Listener {
        fun changed()
    }

    private val listeners = CopyOnWriteArrayList<Listener>()
    private val main = Handler(Looper.getMainLooper())
    private var watching = false
    private val opWatcher = AppOpsManager.OnOpChangedListener { _, _ -> main.post { changed() } }
    private var imeWatcher: ContentObserver? = null
    private var notificationWatcher: BroadcastReceiver? = null

    fun entries(context: Context): List<PermissionEntry> =
        PermissionList.entries(PhonePermissions.overlay(context), phoneInputMethodOn(context),
            PhonePermissions.notifications(context))

    fun title(id: PermissionId): Int = when (id) {
        PermissionId.OVERLAY -> R.string.perm_overlay
        PermissionId.INPUT_METHOD -> R.string.perm_input_method
        PermissionId.NOTIFICATIONS -> R.string.perm_notifications
    }

    fun about(id: PermissionId): Int = when (id) {
        PermissionId.OVERLAY -> R.string.perm_overlay_about
        PermissionId.INPUT_METHOD -> R.string.perm_input_method_about
        PermissionId.NOTIFICATIONS -> R.string.perm_notifications_about
    }

    fun phoneInputMethodOn(context: Context): Boolean = PhonePermissions.ime(context) != ImeStatus.OFF

    fun grantIntent(context: Context, id: PermissionId): Intent {
        val app = Uri.fromParts("package", context.packageName, null)
        return when (id) {
            PermissionId.OVERLAY -> Intent(Settings.ACTION_MANAGE_OVERLAY_PERMISSION, app)
            PermissionId.INPUT_METHOD -> Intent(Settings.ACTION_INPUT_METHOD_SETTINGS)
            PermissionId.NOTIFICATIONS -> Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS)
                .putExtra(Settings.EXTRA_APP_PACKAGE, context.packageName)
        }
    }

    fun addListener(listener: Listener) {
        listeners.addIfAbsent(listener)
    }

    fun removeListener(listener: Listener) {
        listeners.remove(listener)
    }

    fun start(context: Context) {
        if (watching) {
            return
        }
        val app = context.applicationContext
        watching = true
        val ops = app.getSystemService(AppOpsManager::class.java)
        ops?.startWatchingMode(AppOpsManager.OPSTR_SYSTEM_ALERT_WINDOW, app.packageName, opWatcher)
        val watcher = object : ContentObserver(main) {
            override fun onChange(selfChange: Boolean, uri: Uri?) {
                changed()
            }
        }
        app.contentResolver.registerContentObserver(
            Settings.Secure.getUriFor(Settings.Secure.DEFAULT_INPUT_METHOD), false, watcher)
        app.contentResolver.registerContentObserver(Settings.Secure.getUriFor(ENABLED_INPUT_METHODS), false, watcher)
        imeWatcher = watcher
        val posting = object : BroadcastReceiver() {
            override fun onReceive(context: Context?, intent: Intent?) {
                changed()
            }
        }
        val filter = IntentFilter(NotificationManager.ACTION_APP_BLOCK_STATE_CHANGED)
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            app.registerReceiver(posting, filter, Context.RECEIVER_NOT_EXPORTED)
        } else {
            app.registerReceiver(posting, filter)
        }
        notificationWatcher = posting
    }

    fun stop(context: Context) {
        if (!watching) {
            return
        }
        watching = false
        val app = context.applicationContext
        app.getSystemService(AppOpsManager::class.java)?.stopWatchingMode(opWatcher)
        imeWatcher?.let(app.contentResolver::unregisterContentObserver)
        imeWatcher = null
        notificationWatcher?.let { app.unregisterReceiver(it) }
        notificationWatcher = null
    }

    private fun changed() {
        listeners.forEach { it.changed() }
    }
}
