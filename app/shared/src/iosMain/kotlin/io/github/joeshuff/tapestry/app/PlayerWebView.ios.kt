@file:OptIn(ExperimentalForeignApi::class)

package io.github.joeshuff.tapestry.app

import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.viewinterop.UIKitView
import kotlinx.cinterop.ExperimentalForeignApi
import platform.CoreGraphics.CGRectMake
import platform.Foundation.NSURL
import platform.Foundation.NSURLRequest
import platform.WebKit.WKWebView
import platform.WebKit.WKWebViewConfiguration

@Composable
actual fun PlayerWebView(
    url: String,
    reloadSignal: Int,
    onClose: () -> Unit,
    modifier: Modifier,
) {
    var webView by remember { mutableStateOf<WKWebView?>(null) }

    LaunchedEffect(reloadSignal) {
        if (reloadSignal > 0) webView?.reload()
    }

    UIKitView(
        modifier = modifier,
        factory = {
            val config = WKWebViewConfiguration().apply {
                allowsInlineMediaPlayback = true
            }
            // WKWebView handles <input type="file"> (audio uploads) itself, via the system picker.
            WKWebView(frame = CGRectMake(0.0, 0.0, 0.0, 0.0), configuration = config).apply {
                allowsBackForwardNavigationGestures = true
                NSURL.URLWithString(url)?.let { loadRequest(NSURLRequest.requestWithURL(it)) }
                webView = this
            }
        },
        onRelease = { view ->
            view.stopLoading()
            if (webView === view) webView = null
        },
    )
}
