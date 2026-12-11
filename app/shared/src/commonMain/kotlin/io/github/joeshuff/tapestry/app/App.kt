package io.github.joeshuff.tapestry.app

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Card
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.ExtendedFloatingActionButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.TopAppBar
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp

/**
 * Entry point shared by Android and iOS.
 *
 * [notice] is an optional platform message shown above the list (for example, that Android needs
 * the local network permission), with [onNoticeAction] as its button.
 */
@Composable
fun TapestryApp(
    discovery: PlayerDiscovery,
    store: ManualPlayerStore,
    notice: String? = null,
    noticeActionLabel: String? = null,
    onNoticeAction: (() -> Unit)? = null,
    discoveryKey: Any = Unit,
) {
    TapestryTheme {
        var state by remember { mutableStateOf(DiscoveryState()) }
        var manual by remember { mutableStateOf(store.load()) }
        var open by remember { mutableStateOf<Player?>(null) }

        LaunchedEffect(discovery, discoveryKey) {
            discovery.discover().collect { state = it }
        }

        val current = open
        if (current == null) {
            PlayerListScreen(
                state = state,
                players = mergePlayers(state.players, manual),
                notice = notice,
                noticeActionLabel = noticeActionLabel,
                onNoticeAction = onNoticeAction,
                onOpen = { open = it },
                onAdd = { player ->
                    manual = manual.filterNot { it.key == player.key } + player
                    store.save(manual)
                },
                onRemove = { player ->
                    manual = manual.filterNot { it.key == player.key }
                    store.save(manual)
                },
            )
        } else {
            PlayerScreen(player = current, onClose = { open = null })
        }
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun PlayerListScreen(
    state: DiscoveryState,
    players: List<Player>,
    notice: String?,
    noticeActionLabel: String?,
    onNoticeAction: (() -> Unit)?,
    onOpen: (Player) -> Unit,
    onAdd: (Player) -> Unit,
    onRemove: (Player) -> Unit,
) {
    var showAdd by remember { mutableStateOf(false) }

    Scaffold(
        topBar = { TopAppBar(title = { Text("Tapestry") }) },
        floatingActionButton = {
            ExtendedFloatingActionButton(onClick = { showAdd = true }) { Text("Add by address") }
        },
    ) { padding ->
        LazyColumn(
            modifier = Modifier.fillMaxSize().padding(padding),
            contentPadding = PaddingValues(start = 16.dp, end = 16.dp, top = 8.dp, bottom = 96.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp),
        ) {
            if (notice != null) {
                item { NoticeCard(notice, noticeActionLabel, onNoticeAction) }
            }
            state.error?.let { error ->
                item { NoticeCard(error, null, null) }
            }
            item { SearchingRow(searching = state.searching, count = players.size) }
            items(players, key = { it.key }) { player ->
                PlayerCard(player, onOpen = { onOpen(player) }, onRemove = { onRemove(player) })
            }
            item { SetupHelp(onOpenSetup = { onOpen(setupPlayer()) }) }
        }
    }

    if (showAdd) {
        AddPlayerDialog(
            onDismiss = { showAdd = false },
            onAdd = {
                onAdd(it)
                showAdd = false
            },
        )
    }
}

@Composable
private fun SearchingRow(searching: Boolean, count: Int) {
    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.padding(vertical = 4.dp)) {
        if (searching) {
            CircularProgressIndicator(modifier = Modifier.size(16.dp), strokeWidth = 2.dp)
            Spacer(Modifier.width(12.dp))
        }
        Text(
            text = when {
                count == 0 && searching -> "Looking for players on your Wi-Fi…"
                count == 0 -> "No players found yet."
                count == 1 -> "1 player"
                else -> "$count players"
            },
            style = MaterialTheme.typography.bodyMedium,
            color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
    }
}

@Composable
private fun PlayerCard(player: Player, onOpen: () -> Unit, onRemove: () -> Unit) {
    Card(modifier = Modifier.fillMaxWidth().clickable(onClick = onOpen)) {
        Row(modifier = Modifier.padding(16.dp), verticalAlignment = Alignment.CenterVertically) {
            Column(modifier = Modifier.weight(1f)) {
                Text(player.name, style = MaterialTheme.typography.titleMedium, maxLines = 1, overflow = TextOverflow.Ellipsis)
                val details = buildList {
                    add(player.address)
                    player.firmware?.let { add("firmware $it") }
                    if (player.isManual) add("added by address")
                }
                Text(
                    details.joinToString(" · "),
                    style = MaterialTheme.typography.bodySmall,
                    color = MaterialTheme.colorScheme.onSurfaceVariant,
                )
            }
            if (player.isManual) {
                TextButton(onClick = onRemove) { Text("Remove") }
            }
        }
    }
}

@Composable
private fun NoticeCard(text: String, actionLabel: String?, onAction: (() -> Unit)?) {
    Surface(
        color = MaterialTheme.colorScheme.secondaryContainer,
        shape = MaterialTheme.shapes.medium,
        modifier = Modifier.fillMaxWidth(),
    ) {
        Column(Modifier.padding(16.dp)) {
            Text(text, style = MaterialTheme.typography.bodyMedium, color = MaterialTheme.colorScheme.onSecondaryContainer)
            if (actionLabel != null && onAction != null) {
                TextButton(onClick = onAction) { Text(actionLabel) }
            }
        }
    }
}

@Composable
private fun SetupHelp(onOpenSetup: () -> Unit) {
    Column(modifier = Modifier.padding(top = 16.dp)) {
        Text("Setting up a new player?", style = MaterialTheme.typography.titleSmall)
        Spacer(Modifier.size(4.dp))
        Text(
            "A new player makes its own Wi-Fi network called \"Tapestry-XXXX\". " +
                "To set up a player again (for example, after changing your Wi-Fi), hold its Play/Pause button " +
                "for 5 seconds; the network stays open for 10 minutes. " +
                "Join it in your phone's Wi-Fi settings, then open the setup page.",
            style = MaterialTheme.typography.bodySmall,
            color = MaterialTheme.colorScheme.onSurfaceVariant,
        )
        Spacer(Modifier.size(8.dp))
        OutlinedButton(onClick = onOpenSetup) { Text("Open setup page") }
    }
}

private fun setupPlayer() = Player(
    key = "setup",
    name = "New player setup",
    host = "192.168.4.1",
    isManual = false,
)

@Composable
private fun AddPlayerDialog(onDismiss: () -> Unit, onAdd: (Player) -> Unit) {
    var name by remember { mutableStateOf("") }
    var address by remember { mutableStateOf("") }
    val parsed = parseManualAddress(address, name)

    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text("Add a player") },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                Text(
                    "Use this if your player doesn't show up on its own. The address is on the player's settings page, " +
                        "or in your router's device list.",
                    style = MaterialTheme.typography.bodySmall,
                )
                OutlinedTextField(
                    value = address,
                    onValueChange = { address = it },
                    label = { Text("Address") },
                    placeholder = { Text("192.168.1.20") },
                    singleLine = true,
                    isError = address.isNotBlank() && parsed == null,
                )
                OutlinedTextField(
                    value = name,
                    onValueChange = { name = it },
                    label = { Text("Name (optional)") },
                    singleLine = true,
                )
            }
        },
        confirmButton = {
            TextButton(enabled = parsed != null, onClick = { parsed?.let(onAdd) }) { Text("Add") }
        },
        dismissButton = { TextButton(onClick = onDismiss) { Text("Cancel") } },
    )
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
private fun PlayerScreen(player: Player, onClose: () -> Unit) {
    var reload by remember { mutableIntStateOf(0) }
    Scaffold(
        topBar = {
            TopAppBar(
                title = { Text(player.name, maxLines = 1, overflow = TextOverflow.Ellipsis) },
                navigationIcon = { TextButton(onClick = onClose) { Text("Players") } },
                actions = { TextButton(onClick = { reload++ }) { Text("Reload") } },
            )
        },
    ) { padding ->
        Box(Modifier.fillMaxSize().padding(padding)) {
            PlayerWebView(url = player.url, reloadSignal = reload, onClose = onClose, modifier = Modifier.fillMaxSize())
        }
    }
}

// Placeholder palette (warm thread colours) until the branding work settles on one.
private val Light = lightColorScheme(
    primary = Color(0xFFB4532A),
    onPrimary = Color.White,
    primaryContainer = Color(0xFFFFDBCC),
    onPrimaryContainer = Color(0xFF3A0B00),
    secondary = Color(0xFF3F6B5E),
    secondaryContainer = Color(0xFFD9EDE5),
    onSecondaryContainer = Color(0xFF0E2A22),
    background = Color(0xFFFFF8F3),
    surface = Color(0xFFFFF8F3),
)

private val Dark = darkColorScheme(
    primary = Color(0xFFFFB596),
    onPrimary = Color(0xFF5C1A00),
    primaryContainer = Color(0xFF8A3A16),
    onPrimaryContainer = Color(0xFFFFDBCC),
    secondary = Color(0xFFA6D0C2),
    secondaryContainer = Color(0xFF26514A),
    onSecondaryContainer = Color(0xFFD9EDE5),
)

@Composable
fun TapestryTheme(content: @Composable () -> Unit) {
    MaterialTheme(colorScheme = if (isSystemInDarkTheme()) Dark else Light, content = content)
}
