package io.github.joeshuff.tapestry.app

import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier

/**
 * The player's web portal, shown in a native web view. [reloadSignal] changes each time the user
 * taps reload. [onClose] is called when the user backs out past the first page.
 */
@Composable
expect fun PlayerWebView(
    url: String,
    reloadSignal: Int,
    onClose: () -> Unit,
    modifier: Modifier = Modifier,
)
