package io.github.joeshuff.tapestry.app

import android.content.Context
import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import android.os.Build
import androidx.annotation.RequiresApi
import java.net.Inet4Address
import java.net.InetAddress
import java.util.concurrent.ConcurrentHashMap
import kotlin.coroutines.resume
import kotlinx.coroutines.channels.awaitClose
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.callbackFlow
import kotlinx.coroutines.launch
import kotlinx.coroutines.suspendCancellableCoroutine
import kotlinx.coroutines.sync.Mutex
import kotlinx.coroutines.sync.withLock
import kotlinx.coroutines.withTimeoutOrNull

/** Finds players with Android's [NsdManager]. */
class NsdPlayerDiscovery(context: Context) : PlayerDiscovery {
    private val appContext = context.applicationContext
    private val nsd = appContext.getSystemService(NsdManager::class.java)

    override fun discover(): Flow<DiscoveryState> = callbackFlow {
        val found = ConcurrentHashMap<String, Player>()
        // Before Android 14 NsdManager can only resolve one service at a time.
        val resolveLock = Mutex()

        fun publish(error: String? = null) {
            trySend(DiscoveryState(players = found.values.toList(), searching = true, error = error))
        }

        val listener = object : NsdManager.DiscoveryListener {
            override fun onDiscoveryStarted(serviceType: String) = publish()

            override fun onStartDiscoveryFailed(serviceType: String, errorCode: Int) {
                trySend(
                    DiscoveryState(
                        players = emptyList(),
                        searching = false,
                        error = "Couldn't search your network for players (error $errorCode). You can still add one by address.",
                    ),
                )
            }

            override fun onServiceFound(info: NsdServiceInfo) {
                launch {
                    val player = resolveLock.withLock { withTimeoutOrNull(RESOLVE_TIMEOUT_MS) { resolve(info) } }
                    if (player != null) {
                        found[info.serviceName] = player
                        publish()
                    }
                }
            }

            override fun onServiceLost(info: NsdServiceInfo) {
                if (found.remove(info.serviceName) != null) publish()
            }

            override fun onDiscoveryStopped(serviceType: String) = Unit
            override fun onStopDiscoveryFailed(serviceType: String, errorCode: Int) = Unit
        }

        nsd.discoverServices(SERVICE_TYPE, NsdManager.PROTOCOL_DNS_SD, listener)
        awaitClose { runCatching { nsd.stopServiceDiscovery(listener) } }
    }

    private suspend fun resolve(info: NsdServiceInfo): Player? =
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) resolveWithCallback(info) else resolveLegacy(info)

    @RequiresApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
    private suspend fun resolveWithCallback(info: NsdServiceInfo): Player? = suspendCancellableCoroutine { cont ->
        val callback = object : NsdManager.ServiceInfoCallback {
            override fun onServiceInfoCallbackRegistrationFailed(errorCode: Int) {
                if (cont.isActive) cont.resume(null)
            }

            override fun onServiceUpdated(serviceInfo: NsdServiceInfo) {
                val player = serviceInfo.toPlayer(serviceInfo.hostAddresses) ?: return
                if (cont.isActive) cont.resume(player)
                runCatching { nsd.unregisterServiceInfoCallback(this) }
            }

            override fun onServiceLost() = Unit
            override fun onServiceInfoCallbackUnregistered() = Unit
        }
        nsd.registerServiceInfoCallback(info, appContext.mainExecutor, callback)
        cont.invokeOnCancellation { runCatching { nsd.unregisterServiceInfoCallback(callback) } }
    }

    @Suppress("DEPRECATION")
    private suspend fun resolveLegacy(info: NsdServiceInfo): Player? = suspendCancellableCoroutine { cont ->
        nsd.resolveService(
            info,
            object : NsdManager.ResolveListener {
                override fun onResolveFailed(serviceInfo: NsdServiceInfo, errorCode: Int) {
                    if (cont.isActive) cont.resume(null)
                }

                override fun onServiceResolved(serviceInfo: NsdServiceInfo) {
                    if (cont.isActive) cont.resume(serviceInfo.toPlayer(listOfNotNull(serviceInfo.host)))
                }
            },
        )
    }

    private fun NsdServiceInfo.toPlayer(addresses: List<InetAddress>): Player? {
        val address = addresses.firstOrNull { it is Inet4Address } ?: addresses.firstOrNull() ?: return null
        val txt = attributes.mapValues { (_, v) -> v?.decodeToString() }
        return Player(
            key = txt["id"]?.takeIf { it.isNotBlank() } ?: serviceName,
            name = txt["name"]?.takeIf { it.isNotBlank() } ?: serviceName,
            host = address.hostAddress?.substringBefore('%') ?: return null,
            port = port,
            path = txt["path"]?.takeIf { it.isNotBlank() } ?: "/",
            firmware = txt["fw"]?.takeIf { it.isNotBlank() },
        )
    }

    private companion object {
        const val RESOLVE_TIMEOUT_MS = 10_000L
    }
}

/** Stores manual players in SharedPreferences. */
class PrefsManualPlayerStore(context: Context) : ManualPlayerStore {
    private val prefs = context.applicationContext.getSharedPreferences("tapestry", Context.MODE_PRIVATE)

    override fun load(): List<Player> = ManualPlayerCodec.decode(prefs.getString(KEY, null))

    override fun save(players: List<Player>) {
        prefs.edit().putString(KEY, ManualPlayerCodec.encode(players)).apply()
    }

    private companion object {
        const val KEY = "manual_players"
    }
}
