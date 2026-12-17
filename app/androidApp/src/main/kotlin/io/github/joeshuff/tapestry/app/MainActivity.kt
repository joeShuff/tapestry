package io.github.joeshuff.tapestry.app

import android.content.pm.PackageManager
import android.os.Build
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue

class MainActivity : ComponentActivity() {
    // Android 17 (API 37) gates local network access behind a runtime permission.
    private var localNetworkGranted by mutableStateOf(true)

    private val requestLocalNetwork =
        registerForActivityResult(ActivityResultContracts.RequestPermission()) { granted ->
            localNetworkGranted = granted
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        enableEdgeToEdge()
        super.onCreate(savedInstanceState)

        val discovery = NsdPlayerDiscovery(this)
        val store = PrefsManualPlayerStore(this)

        if (Build.VERSION.SDK_INT >= ANDROID_17) {
            localNetworkGranted = checkSelfPermission(LOCAL_NETWORK) == PackageManager.PERMISSION_GRANTED
            if (!localNetworkGranted) requestLocalNetwork.launch(LOCAL_NETWORK)
        }

        setContent {
            TapestryApp(
                discovery = discovery,
                store = store,
                notice = if (localNetworkGranted) null else
                    "Tapestry needs permission to reach devices on your local network to find and open players.",
                noticeActionLabel = "Allow",
                onNoticeAction = { requestLocalNetwork.launch(LOCAL_NETWORK) },
                discoveryKey = localNetworkGranted,
            )
        }
    }

    private companion object {
        const val ANDROID_17 = 37
        // Manifest.permission.ACCESS_LOCAL_NETWORK, spelled out so older compile SDKs still build.
        const val LOCAL_NETWORK = "android.permission.ACCESS_LOCAL_NETWORK"
    }
}
