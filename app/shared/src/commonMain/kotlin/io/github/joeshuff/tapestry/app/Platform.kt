package io.github.joeshuff.tapestry.app

import kotlinx.coroutines.flow.Flow

/** Finds players on the local network. Collecting the flow runs a search; cancelling it stops. */
interface PlayerDiscovery {
    fun discover(): Flow<DiscoveryState>
}

/** Keeps the players someone added by address. */
interface ManualPlayerStore {
    fun load(): List<Player>
    fun save(players: List<Player>)
}

/** Serialises manual players as one tab-separated line each, so both platforms can store a string. */
internal object ManualPlayerCodec {
    fun encode(players: List<Player>): String =
        players.joinToString("\n") { listOf(it.name, it.host, it.port.toString(), it.path).joinToString("\t") }

    fun decode(text: String?): List<Player> =
        text.orEmpty().lines().mapNotNull { line ->
            val parts = line.split('\t')
            if (parts.size < 4) return@mapNotNull null
            val port = parts[2].toIntOrNull() ?: return@mapNotNull null
            Player(
                key = "manual:${parts[1]}:$port",
                name = parts[0],
                host = parts[1],
                port = port,
                path = parts[3],
                isManual = true,
            )
        }
}
