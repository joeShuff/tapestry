package io.github.joeshuff.tapestry.app

import androidx.compose.ui.window.ComposeUIViewController
import platform.Foundation.NSUserDefaults
import platform.UIKit.UIViewController

/** Called from Swift (ContentView.swift) to host the shared UI. */
fun MainViewController(): UIViewController = ComposeUIViewController {
    TapestryApp(discovery = NwBrowserPlayerDiscovery(), store = UserDefaultsManualPlayerStore())
}

class UserDefaultsManualPlayerStore : ManualPlayerStore {
    private val defaults = NSUserDefaults.standardUserDefaults

    override fun load(): List<Player> = ManualPlayerCodec.decode(defaults.stringForKey(KEY))

    override fun save(players: List<Player>) {
        defaults.setObject(ManualPlayerCodec.encode(players), forKey = KEY)
    }

    private companion object {
        const val KEY = "manual_players"
    }
}
