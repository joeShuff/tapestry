package io.github.joeshuff.tapestry.app

/**
 * A Tapestry player the app can open.
 *
 * Players advertise themselves over mDNS / DNS-SD as [SERVICE_TYPE] with these TXT records
 * (agreed with the firmware): `id` (MAC, lowercase hex, no colons), `name` (friendly name),
 * `fw` (firmware version) and `path` (web UI path, normally `/`).
 */
data class Player(
    /** Stable identity: the TXT `id` for discovered players, `manual:<host>:<port>` otherwise. */
    val key: String,
    val name: String,
    val host: String,
    val port: Int = DEFAULT_PORT,
    val path: String = "/",
    val firmware: String? = null,
    val isManual: Boolean = false,
) {
    val address: String get() = if (port == DEFAULT_PORT) host else "$host:$port"

    val url: String
        get() {
            val h = if (host.contains(':') && !host.startsWith("[")) "[$host]" else host
            val p = if (port == DEFAULT_PORT) "" else ":$port"
            val suffix = if (path.startsWith("/")) path else "/$path"
            return "http://$h$p$suffix"
        }

    companion object {
        const val DEFAULT_PORT = 80
    }
}

/** DNS-SD service type the firmware advertises. */
const val SERVICE_TYPE = "_tapestry._tcp"

/** Where a player that can't join Wi-Fi serves its setup portal, on its own "Tapestry-XXXX" network. */
const val SETUP_PORTAL_URL = "http://192.168.4.1/"

data class DiscoveryState(
    val players: List<Player> = emptyList(),
    val searching: Boolean = true,
    val error: String? = null,
)

/**
 * Parses what someone typed into the "add by address" box: `192.168.1.20`, `192.168.1.20:8080`,
 * `tapestry-ab12.local`, `http://192.168.1.20/` and so on. Returns null when it isn't usable.
 */
fun parseManualAddress(input: String, name: String = ""): Player? {
    var rest = input.trim()
    if (rest.isEmpty()) return null
    rest = rest.substringAfter("://", rest)

    val slash = rest.indexOf('/')
    val path = if (slash >= 0) rest.substring(slash) else "/"
    val hostPort = if (slash >= 0) rest.substring(0, slash) else rest
    if (hostPort.isEmpty()) return null

    val host: String
    val port: Int
    if (hostPort.startsWith("[")) {
        // [ipv6]:port
        val end = hostPort.indexOf(']')
        if (end < 0) return null
        host = hostPort.substring(1, end)
        val after = hostPort.substring(end + 1)
        port = if (after.startsWith(":")) after.drop(1).toIntOrNull() ?: return null else Player.DEFAULT_PORT
    } else if (hostPort.count { it == ':' } == 1) {
        host = hostPort.substringBefore(':')
        port = hostPort.substringAfter(':').toIntOrNull() ?: return null
    } else {
        host = hostPort
        port = Player.DEFAULT_PORT
    }

    if (host.isBlank() || host.any { it.isWhitespace() }) return null
    if (port !in 1..65535) return null

    return Player(
        key = "manual:$host:$port",
        name = name.trim().ifEmpty { host },
        host = host,
        port = port,
        path = path,
        isManual = true,
    )
}

/**
 * Discovered players first, then manual ones the network didn't already find, each group by name.
 */
fun mergePlayers(discovered: List<Player>, manual: List<Player>): List<Player> {
    val seen = discovered.map { it.host.lowercase() to it.port }.toSet()
    return discovered.sortedBy { it.name.lowercase() } +
        manual.filter { (it.host.lowercase() to it.port) !in seen }.sortedBy { it.name.lowercase() }
}
