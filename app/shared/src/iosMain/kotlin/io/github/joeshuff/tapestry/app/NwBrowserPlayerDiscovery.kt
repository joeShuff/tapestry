@file:OptIn(ExperimentalForeignApi::class)

package io.github.joeshuff.tapestry.app

import kotlinx.cinterop.ExperimentalForeignApi
import kotlinx.cinterop.readBytes
import kotlinx.cinterop.toKString
import kotlinx.coroutines.channels.awaitClose
import kotlinx.coroutines.flow.Flow
import kotlinx.coroutines.flow.callbackFlow
import platform.Network.nw_browse_descriptor_create_bonjour_service
import platform.Network.nw_browse_descriptor_set_include_txt_record
import platform.Network.nw_browse_result_copy_endpoint
import platform.Network.nw_browse_result_copy_txt_record_object
import platform.Network.nw_browse_result_t
import platform.Network.nw_browser_cancel
import platform.Network.nw_browser_create
import platform.Network.nw_browser_set_browse_results_changed_handler
import platform.Network.nw_browser_set_queue
import platform.Network.nw_browser_set_state_changed_handler
import platform.Network.nw_browser_start
import platform.Network.nw_browser_state_failed
import platform.Network.nw_browser_state_ready
import platform.Network.nw_browser_state_waiting
import platform.Network.nw_connection_cancel
import platform.Network.nw_connection_copy_current_path
import platform.Network.nw_connection_create
import platform.Network.nw_connection_set_queue
import platform.Network.nw_connection_set_state_changed_handler
import platform.Network.nw_connection_start
import platform.Network.nw_connection_state_cancelled
import platform.Network.nw_connection_state_failed
import platform.Network.nw_connection_state_ready
import platform.Network.nw_connection_t
import platform.Network.nw_endpoint_copy_address_string
import platform.Network.nw_endpoint_get_bonjour_service_name
import platform.Network.nw_endpoint_get_port
import platform.Network.nw_endpoint_t
import platform.Network._nw_parameters_configure_protocol_default_configuration
import platform.Network._nw_parameters_configure_protocol_disable
import platform.Network.nw_parameters_create
import platform.Network.nw_parameters_create_secure_tcp
import platform.Network.nw_path_copy_effective_remote_endpoint
import platform.Network.nw_txt_record_apply
import platform.darwin.dispatch_get_main_queue
import platform.posix.free

/**
 * Finds players with Apple's Network framework (NWBrowser). Needs NSBonjourServices and
 * NSLocalNetworkUsageDescription in Info.plist; iOS shows the local network prompt on first use.
 *
 * Each result is resolved to an IP address by briefly opening a TCP connection to the service,
 * which is how Network framework resolves Bonjour endpoints.
 */
class NwBrowserPlayerDiscovery : PlayerDiscovery {

    override fun discover(): Flow<DiscoveryState> = callbackFlow {
        val queue = dispatch_get_main_queue()
        val found = mutableMapOf<String, Player>()
        val resolving = mutableMapOf<String, nw_connection_t>()
        var error: String? = null

        fun publish() {
            trySend(DiscoveryState(players = found.values.toList(), searching = error == null, error = error))
        }

        val descriptor = nw_browse_descriptor_create_bonjour_service(SERVICE_TYPE, "local.")
        nw_browse_descriptor_set_include_txt_record(descriptor, true)
        val browser = nw_browser_create(descriptor, nw_parameters_create())
        nw_browser_set_queue(browser, queue)

        nw_browser_set_state_changed_handler(browser) { state, _ ->
            error = when (state) {
                nw_browser_state_ready -> null
                nw_browser_state_waiting ->
                    "Can't search your network. Check Tapestry is allowed Local Network access in Settings."
                nw_browser_state_failed -> "Searching your network failed. You can still add a player by address."
                else -> error
            }
            publish()
        }

        nw_browser_set_browse_results_changed_handler(browser) { old, new, _ ->
            when {
                new != null -> {
                    val endpoint = nw_browse_result_copy_endpoint(new)
                    val serviceName = endpoint.serviceName() ?: return@nw_browser_set_browse_results_changed_handler
                    val txt = new.txt()
                    resolving.remove(serviceName)?.let { nw_connection_cancel(it) }
                    resolving[serviceName] = resolve(endpoint) { host, port ->
                        resolving.remove(serviceName)
                        found[serviceName] = Player(
                            key = txt["id"]?.takeIf { it.isNotBlank() } ?: serviceName,
                            name = txt["name"]?.takeIf { it.isNotBlank() } ?: serviceName,
                            host = host,
                            port = port,
                            path = txt["path"]?.takeIf { it.isNotBlank() } ?: "/",
                            firmware = txt["fw"]?.takeIf { it.isNotBlank() },
                        )
                        publish()
                    }
                }
                old != null -> {
                    val serviceName = nw_browse_result_copy_endpoint(old).serviceName()
                    if (serviceName != null) {
                        resolving.remove(serviceName)?.let { nw_connection_cancel(it) }
                        if (found.remove(serviceName) != null) publish()
                    }
                }
            }
        }

        nw_browser_start(browser)
        publish()

        awaitClose {
            nw_browser_cancel(browser)
            resolving.values.forEach { nw_connection_cancel(it) }
        }
    }

    private fun nw_endpoint_t.serviceName(): String? = nw_endpoint_get_bonjour_service_name(this)?.toKString()

    private fun nw_browse_result_t.txt(): Map<String, String> {
        val txt = nw_browse_result_copy_txt_record_object(this) ?: return emptyMap()
        val values = mutableMapOf<String, String>()
        nw_txt_record_apply(txt) { key, _, value, length ->
            val k = key?.toKString()
            if (k != null) {
                values[k] = if (value != null && length > 0u) value.readBytes(length.toInt()).decodeToString() else ""
            }
            true
        }
        return values
    }

    /** Opens a TCP connection to [endpoint] to learn its address and port, then closes it. */
    private fun resolve(endpoint: nw_endpoint_t, onResolved: (host: String, port: Int) -> Unit): nw_connection_t {
        val connection = nw_connection_create(endpoint, tcpParameters())
        nw_connection_set_queue(connection, dispatch_get_main_queue())
        nw_connection_set_state_changed_handler(connection) { state, _ ->
            when (state) {
                nw_connection_state_ready -> {
                    val remote = nw_connection_copy_current_path(connection)
                        ?.let { nw_path_copy_effective_remote_endpoint(it) }
                    val cString = remote?.let { nw_endpoint_copy_address_string(it) }
                    val host = cString?.toKString()?.substringBefore('%')
                    cString?.let { free(it) }
                    val port = remote?.let { nw_endpoint_get_port(it).toInt() } ?: Player.DEFAULT_PORT
                    nw_connection_cancel(connection)
                    if (host != null) onResolved(host, port)
                }
                nw_connection_state_failed -> nw_connection_cancel(connection)
                nw_connection_state_cancelled -> Unit
                else -> Unit
            }
        }
        nw_connection_start(connection)
        return connection
    }

    // Plain TCP, no TLS: the same as NW_PARAMETERS_DISABLE_PROTOCOL / NW_PARAMETERS_DEFAULT_CONFIGURATION in C.
    private fun tcpParameters() = nw_parameters_create_secure_tcp(
        _nw_parameters_configure_protocol_disable,
        _nw_parameters_configure_protocol_default_configuration,
    )
}
