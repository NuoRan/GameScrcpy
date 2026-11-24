package com.gamescrcpy.companion

import android.net.LocalServerSocket
import android.net.LocalSocket
import android.system.ErrnoException
import android.system.Os
import android.system.OsConstants
import android.util.Log
import java.io.Closeable
import java.io.FileDescriptor
import java.io.IOException
import java.io.InputStream
import java.io.OutputStream

class LocalListener(name: String) : Listener {
    private val socket = LocalServerSocket(name)

    @Throws(IOException::class)
    override fun accept(): Connection = LocalConnection(socket.accept())

    override fun close() {
        shutdown(socket.fileDescriptor)
        closeQuietly(socket)
    }
}

private class LocalConnection(private val socket: LocalSocket) : Connection {
    override val input: InputStream = socket.inputStream
    override val output: OutputStream = socket.outputStream

    @Throws(IOException::class)
    override fun setReadTimeout(millis: Int) {
        socket.soTimeout = millis
    }

    override fun close() {
        shutdown(socket.fileDescriptor)
        closeQuietly(socket)
    }
}

private fun shutdown(fd: FileDescriptor) {
    try {
        Os.shutdown(fd, OsConstants.SHUT_RDWR)
    } catch (e: ErrnoException) {
        report(e)
    } catch (e: IOException) {
        report(e)
    } catch (e: RuntimeException) {
        report(e)
    }
}

private fun closeQuietly(socket: Closeable) {
    try {
        socket.close()
    } catch (e: IOException) {
        report(e)
    } catch (e: ErrnoException) {
        report(e)
    } catch (e: RuntimeException) {
        report(e)
    }
}

private fun report(error: Throwable) {
    Log.d(TAG, "a local socket was already gone: " + error.javaClass.simpleName +
        (error.message?.let { ": $it" } ?: ""))
}

private const val TAG = "GameScrcpy"
