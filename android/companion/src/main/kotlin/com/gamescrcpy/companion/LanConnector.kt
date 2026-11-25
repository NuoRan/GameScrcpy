package com.gamescrcpy.companion

import android.content.Context
import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import android.os.Build
import android.util.Log
import androidx.annotation.RequiresApi
import java.io.DataInputStream
import java.io.IOException
import java.net.Inet4Address
import java.net.InetSocketAddress
import java.net.Socket
import java.security.SecureRandom
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.CopyOnWriteArrayList
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.locks.ReentrantLock
import kotlin.concurrent.withLock

enum class LanState { IDLE, PAIRING, SEARCHING, CONNECTED, FAILED }

data class LanAddress(val host: String, val port: Int)

class DiscoveryResult(val addresses: Map<String, LanAddress>, val problem: String?)

fun interface Discovery {
    fun find(names: Set<String>, timeoutMillis: Long): DiscoveryResult
}

interface PairingSource {
    val phone: ByteArray

    fun all(): List<Pairing>

    fun remember(latest: Pairing)
}

class LanConnector(
    private val pairings: PairingSource,
    private val discovery: Discovery,
    private val deliver: (LanConnection) -> Unit,
    private val events: Events,
    private val timing: Timing = Timing(),
    private val keepTrying: () -> Boolean = { true },
) : AutoCloseable {

    data class Timing(
        val connectMillis: Int = 3_000,
        val handshakeMillis: Int = 5_000,
        val discoverMillis: Long = 4_000,
        val firstBackoffMillis: Long = 2_000,
        val mostBackoffMillis: Long = 30_000,
        val stableMillis: Long = 10_000,
    )

    interface Events {
        fun state(state: LanState, reason: String? = null)

        fun paired(pairing: Pairing)
    }

    private class Joined(val connection: LanConnection, val pc: ByteArray)

    private class Attempt(val joined: Joined?, val reason: String)

    private var lastProblem: String? = null

    private val lock = ReentrantLock()
    private val changed = lock.newCondition()
    private val random = SecureRandom()
    private var running = true
    private var nudged = false
    private var pending: QrLink? = null
    private var focused: String? = null
    private var worker: Thread? = null

    @Volatile
    private var current: LanConnection? = null

    fun start(link: QrLink?, prefer: String? = null) {
        lock.withLock {
            if (!running) {
                return
            }
            if (link != null) {
                pending = link
            }
            focused = prefer?.takeIf { it.isNotEmpty() }
            nudged = true
            changed.signalAll()
            if (worker == null) {
                worker = Thread(::run, "companion-lan").also {
                    it.isDaemon = true
                    it.start()
                }
            }
        }
        if (link != null || !prefer.isNullOrEmpty()) {
            current?.close()
        }
    }

    fun nudge() {
        lock.withLock {
            nudged = true
            changed.signalAll()
        }
    }

    override fun close() {
        lock.withLock {
            running = false
            changed.signalAll()
        }
        current?.close()
    }

    private fun run() {
        var backoff = timing.firstBackoffMillis
        while (isRunning()) {
            val link = takePending()
            val connection = if (link != null) {
                events.state(LanState.PAIRING)
                pair(link)
            } else {
                events.state(LanState.SEARCHING)
                reconnect()
            }
            if (connection != null) {
                lastProblem = null
                lock.withLock { focused = null }
                if (hasPending()) {
                    connection.close()
                    continue
                }
                current = connection
                if (!isRunning()) {
                    connection.close()
                    current = null
                    continue
                }
                events.state(LanState.CONNECTED)
                val began = System.nanoTime()
                deliver(connection)
                connection.awaitClosed(Long.MAX_VALUE)
                current = null
                if (!keepTrying()) {
                    val idle = lock.withLock {
                        val stop = pending == null
                        if (stop) {
                            worker = null
                        }
                        stop
                    }
                    if (idle) {
                        events.state(LanState.IDLE)
                        return
                    }
                    continue
                }
                if (System.nanoTime() - began >= TimeUnit.MILLISECONDS.toNanos(timing.stableMillis)) {
                    backoff = timing.firstBackoffMillis
                    continue
                }
                events.state(LanState.SEARCHING)
                pause(backoff)
                backoff = (backoff * 2).coerceAtMost(timing.mostBackoffMillis)
                continue
            }
            val paired = pairings.all().isNotEmpty()
            val exhausted = lock.withLock {
                val none = pending == null && (!paired || !keepTrying())
                if (none) {
                    worker = null
                }
                none
            }
            if (exhausted) {
                if (link != null || paired) {
                    events.state(LanState.FAILED, lastProblem)
                } else {
                    events.state(LanState.IDLE)
                }
                return
            }
            if (link != null) {
                events.state(LanState.FAILED, lastProblem)
            } else {
                events.state(LanState.SEARCHING)
            }
            pause(backoff)
            backoff = (backoff * 2).coerceAtMost(timing.mostBackoffMillis)
        }
        lock.withLock { worker = null }
    }

    private fun pair(link: QrLink): LanConnection? {
        val attempt = join(link.host, link.port, link.token, link.key, null)
        val joined = attempt.joined ?: run {
            lastProblem = attempt.reason
            return null
        }
        val pairing = Pairing(Hex.encode(joined.pc), Hex.encode(link.key), link.host, link.port)
        pairings.remember(pairing)
        events.paired(pairing)
        return joined.connection
    }

    private fun reconnect(): LanConnection? {
        val known = focusOf(pairings.all())
        if (known.isEmpty()) {
            return null
        }
        var problem = "no computer answered"
        for (pairing in known) {
            val attempt = attempt(pairing, pairing.host, pairing.port)
            attempt.joined?.let { return it.connection }
            problem = attempt.reason
            if (!isRunning() || hasPending()) {
                return null
            }
        }
        val names = known.associateBy { "gs-" + it.pc }
        val located = discovery.find(names.keys, timing.discoverMillis)
        located.problem?.let { problem = it }
        for ((name, address) in located.addresses) {
            val pairing = names[name] ?: continue
            if (address.host == pairing.host && address.port == pairing.port) {
                continue
            }
            val attempt = attempt(pairing, address.host, address.port)
            attempt.joined?.let { return it.connection }
            problem = attempt.reason
        }
        lastProblem = problem
        return null
    }

    private fun attempt(pairing: Pairing, host: String, port: Int): Attempt {
        val attempt = join(host, port, "", pairing.keyBytes, pairing.pcBytes)
        if (attempt.joined != null) {
            pairings.remember(pairing.copy(host = host, port = port))
        }
        return attempt
    }

    private fun join(host: String, port: Int, token: String, key: ByteArray, expectedPc: ByteArray?): Attempt {
        if (key.size != LanCodec.KEY_SIZE) {
            return Attempt(null, "the remembered key for this computer is not ${LanCodec.KEY_SIZE} bytes")
        }
        val socket = Socket()
        try {
            socket.connect(InetSocketAddress(host, port), timing.connectMillis)
            socket.soTimeout = timing.handshakeMillis
            socket.tcpNoDelay = true
            val nonce = ByteArray(LanCodec.NONCE_SIZE).also { random.nextBytes(it) }
            val hello = LanCodec.hello(token, pairings.phone, nonce)
            val output = socket.getOutputStream()
            output.write(hello)
            output.flush()
            val answer = ByteArray(LanCodec.REPLY_SIZE)
            DataInputStream(socket.getInputStream()).readFully(answer)
            val reply = LanCodec.parseReply(answer)
            if (reply.status != LanStatus.ACCEPTED) {
                socket.close()
                return Attempt(null, "the computer at $host:$port did not accept this phone: " + reply.status.name.lowercase())
            }
            if (expectedPc != null && !reply.pc.contentEquals(expectedPc)) {
                socket.close()
                return Attempt(null, "another computer answers at $host:$port")
            }
            socket.soTimeout = 0
            val session = LanCodec.sessionKey(key, hello, answer)
            return Attempt(Joined(LanConnection(socket, session, Hex.encode(reply.pc)), reply.pc), "")
        } catch (e: IOException) {
            runCatching { socket.close() }
            return Attempt(null, "$host:$port could not be joined: ${errorText(e)}")
        } catch (e: IllegalArgumentException) {
            runCatching { socket.close() }
            return Attempt(null, "$host:$port answered with something that is not a GameScrcpy reply: ${errorText(e)}")
        }
    }

    private fun isRunning(): Boolean = lock.withLock { running }

    private fun focusOf(all: List<Pairing>): List<Pairing> {
        val wanted = lock.withLock { focused } ?: return all
        val chosen = all.filter { it.pc == wanted }
        return chosen.ifEmpty { all }
    }

    private fun hasPending(): Boolean = lock.withLock { pending != null }

    private fun takePending(): QrLink? = lock.withLock {
        nudged = false
        pending.also { pending = null }
    }

    private fun pause(millis: Long) {
        lock.withLock {
            if (running && !nudged && pending == null) {
                try {
                    changed.await(millis, TimeUnit.MILLISECONDS)
                } catch (e: InterruptedException) {
                    Thread.currentThread().interrupt()
                    running = false
                }
            }
            nudged = false
        }
    }
}

class NsdDiscovery(private val context: Context) : Discovery {
    private val nsd: NsdManager? = context.getSystemService(NsdManager::class.java)

    override fun find(names: Set<String>, timeoutMillis: Long): DiscoveryResult {
        val manager = nsd ?: return DiscoveryResult(emptyMap(), "this phone has no service discovery")
        if (names.isEmpty()) {
            return DiscoveryResult(emptyMap(), null)
        }
        val found = ConcurrentHashMap<String, LanAddress>()
        val done = CountDownLatch(1)
        val problems = CopyOnWriteArrayList<String>()
        val record = { name: String, address: LanAddress ->
            found[name] = address
            if (found.keys.containsAll(names)) {
                done.countDown()
            }
        }
        val listener = object : NsdManager.DiscoveryListener {
            override fun onDiscoveryStarted(serviceType: String) = Unit

            override fun onDiscoveryStopped(serviceType: String) = Unit

            override fun onStartDiscoveryFailed(serviceType: String, errorCode: Int) {
                problems.add("service discovery could not start (error $errorCode)")
                done.countDown()
            }

            override fun onStopDiscoveryFailed(serviceType: String, errorCode: Int) {
                Log.w(TAG, "service discovery could not be stopped (error $errorCode)")
            }

            override fun onServiceLost(serviceInfo: NsdServiceInfo) = Unit

            override fun onServiceFound(serviceInfo: NsdServiceInfo) {
                val name = serviceInfo.serviceName
                if (name in names && !found.containsKey(name)) {
                    resolve(manager, serviceInfo, problems) { address -> record(name, address) }
                }
            }
        }
        try {
            manager.discoverServices(SERVICE_TYPE, NsdManager.PROTOCOL_DNS_SD, listener)
        } catch (e: IllegalArgumentException) {
            return DiscoveryResult(emptyMap(), "service discovery is not available here: " + errorText(e))
        }
        try {
            done.await(timeoutMillis, TimeUnit.MILLISECONDS)
        } catch (e: InterruptedException) {
            Thread.currentThread().interrupt()
        }
        try {
            manager.stopServiceDiscovery(listener)
        } catch (e: IllegalArgumentException) {
            Log.w(TAG, "service discovery could not be stopped", e)
        }
        val problem = problems.firstOrNull()
        if (problem != null) {
            Log.w(TAG, problem)
        }
        return DiscoveryResult(HashMap(found), problem)
    }

    private fun resolve(manager: NsdManager, info: NsdServiceInfo, problems: MutableList<String>,
                        resolved: (LanAddress) -> Unit) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            follow(manager, info, problems, resolved)
        } else {
            resolveOld(manager, info, problems, resolved)
        }
    }

    @RequiresApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
    private fun follow(manager: NsdManager, info: NsdServiceInfo, problems: MutableList<String>,
                       resolved: (LanAddress) -> Unit) {
        val callback = object : NsdManager.ServiceInfoCallback {
            override fun onServiceInfoCallbackRegistrationFailed(errorCode: Int) {
                problems.add("the address of a computer could not be looked up (error $errorCode)")
            }

            override fun onServiceUpdated(serviceInfo: NsdServiceInfo) {
                val addresses = serviceInfo.hostAddresses
                val host = addresses.firstOrNull { it is Inet4Address } ?: addresses.firstOrNull()
                val text = host?.hostAddress
                if (text != null) {
                    resolved(LanAddress(text, serviceInfo.port))
                    unregister(manager, this)
                }
            }

            override fun onServiceLost() = Unit

            override fun onServiceInfoCallbackUnregistered() = Unit
        }
        try {
            manager.registerServiceInfoCallback(info, context.mainExecutor, callback)
        } catch (e: IllegalArgumentException) {
            Log.w(TAG, "a computer's address cannot be looked up", e)
            problems.add("a computer's address could not be looked up: " + errorText(e))
        }
    }

    @Suppress("DEPRECATION")
    private fun resolveOld(manager: NsdManager, info: NsdServiceInfo, problems: MutableList<String>,
                           resolved: (LanAddress) -> Unit) {
        manager.resolveService(info, object : NsdManager.ResolveListener {
            override fun onResolveFailed(serviceInfo: NsdServiceInfo, errorCode: Int) {
                problems.add("the address of ${serviceInfo.serviceName} could not be looked up (error $errorCode)")
            }

            override fun onServiceResolved(serviceInfo: NsdServiceInfo) {
                val text = serviceInfo.host?.hostAddress ?: return
                resolved(LanAddress(text, serviceInfo.port))
            }
        })
    }

    @RequiresApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
    private fun unregister(manager: NsdManager, callback: NsdManager.ServiceInfoCallback) {
        try {
            manager.unregisterServiceInfoCallback(callback)
        } catch (e: IllegalArgumentException) {
            Log.w(TAG, "a looked-up address was not released", e)
        }
    }

    private companion object {
        const val TAG = "GameScrcpy"
        const val SERVICE_TYPE = "_gs-companion._tcp"
    }
}
