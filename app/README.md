# Tapestry app

A small Android and iOS app that finds Tapestry players on your Wi-Fi and opens each player's web page, so nobody needs to know an IP address. Everything you do with a player (uploading audio, assigning cards that were scanned but not yet assigned, settings) happens on the player's own web page, shown inside the app.

Built with Kotlin Multiplatform and Compose Multiplatform.

## What it does

- **Finds players automatically** with mDNS / DNS-SD (Bonjour). Android uses `NsdManager`, iOS uses Network framework's `NWBrowser`.
- **Add by address** for networks where discovery doesn't work (some mesh routers and guest networks block mDNS). Accepts `192.168.1.20`, `192.168.1.20:8080`, `tapestry-ab12.local`, or a full `http://` URL. Saved on the phone.
- **Opens the player's web page** in an in-app web view, with reload and back navigation. File uploads (`<input type="file">`) open the system picker on both platforms.
- **New player setup**: a fresh player starts its own open `Tapestry-XXXX` network with a setup page at `http://192.168.4.1/`. A player that already has Wi-Fi saved only opens it again when you hold Play/Pause for 5 seconds, and then keeps it open for 10 minutes. The app explains this and has an "Open setup page" button.

## Discovery contract (agreed with the firmware)

| | |
|---|---|
| Service type | `_tapestry._tcp` (players also advertise `_http._tcp`) |
| Port | 80 |
| Instance name | the player's friendly name, default `Tapestry XXXX` |
| Hostname | `tapestry-xxxx.local` (last 4 hex digits of the MAC) |
| TXT `id` | full MAC, lowercase hex, no colons (used as the player's identity) |
| TXT `name` | friendly name |
| TXT `fw` | firmware version |
| TXT `path` | web UI path, normally `/` |
| `GET /api/info` | `{"id","name","fw", ...}` |

## Layout

    shared/      Kotlin Multiplatform library: all UI (commonMain), discovery and web view per platform
    androidApp/  Android application (APK)
    iosApp/      Xcode project that embeds the shared framework

AGP 9 doesn't allow the Android application plugin in a multiplatform module, so the Android app is its own small module.

## Building

Requires JDK 17+.

**Android**: open `app/` in Android Studio, or:

    cd app
    ./gradlew :androidApp:assembleDebug
    # APK: androidApp/build/outputs/apk/debug/androidApp-debug.apk

CI passes `-PappVersionName=2026.12.10_1 -PappVersionCode=<n>`; local builds default to `dev` / `1`.

**iOS** (macOS with Xcode): open `iosApp/iosApp.xcodeproj` and run. The "Compile Kotlin Framework" build phase runs `./gradlew :shared:embedAndSignAppleFrameworkForXcode`. To run on a real iPhone, set `TEAM_ID` in `iosApp/Configuration/Config.xcconfig` to your Apple developer team ID.

Tests for address parsing and list merging live in `shared/src/commonTest` (`./gradlew :shared:allTests`).

## Versions

Kotlin 2.5.0, Compose Multiplatform 1.13.0, Android Gradle Plugin 9.5.3, Gradle 9.9.4, compileSdk and targetSdk 37, minSdk 26, iOS 16+.

## Platform notes

- **Android 17 local network permission.** Apps targeting API 37 must hold `ACCESS_LOCAL_NETWORK` to use `NsdManager` and to let the web view reach LAN addresses. The app asks for it on launch and shows a banner with an "Allow" button if it's refused.
- **iOS local network prompt.** iOS asks the first time the app browses. `Info.plist` declares `NSLocalNetworkUsageDescription` and `NSBonjourServices`; App Transport Security allows local networking because players serve plain HTTP.
- **Cleartext HTTP** is allowed on Android via `res/xml/network_security_config.xml`, for the same reason.
- **Setup network has no internet.** When the phone joins a player's `Tapestry-XXXX` network, Android may say the network has no internet and route traffic over mobile data. If the setup page doesn't load, turn mobile data off for a moment, or choose "stay connected" when Android asks.

## Branding

The app uses the Bedtime palette (Night Indigo, Saffron, Oat, Lilac, Ink), the same as the player's web portal. Colours live in one place, `shared/src/commonMain/kotlin/io/github/joeshuff/tapestry/app/Theme.kt`. The Android launcher icon is the storybook logo (Oat book, Saffron thread) on Night Indigo, generated from `branding/logo/tapestry-app-icon-maskable.svg`. Vector drawables have no masks, so the thread's over/under gaps are drawn with the background colour and a clip path. To swap the logo, replace `androidApp/src/main/res/drawable/ic_launcher_foreground.xml` and `ic_launcher_monochrome.xml` (the themed-icon version); the background colour is in `res/values/colors.xml`.

## Not done yet

- No app icon for iOS yet (Xcode builds without one).
- The app doesn't call `/api/info` to confirm a typed address is a Tapestry player; the web page simply won't load if it isn't.
