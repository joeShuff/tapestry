# Builds, versions and releases

## Branch flow

    feature branch --PR--> develop --PR--> main
                            |               |
                          "edge"         "latest"

All work branches from and merges into `develop`. Merging `develop` into `main` makes a release.

## Versions

Every published build gets a date version, in UTC:

- `2026.12.10` for the first build of the day
- `2026.12.10_1`, `2026.12.10_2`, ... for later builds that day

Edge and latest builds share the counter, so a version names exactly one build. `.github/scripts/next-version.sh` reads the existing tags to pick the next one, and CI tags the commit with it before building. If a build on the other branch took that version a moment earlier, the tag push is rejected and CI takes the next one. To compare two versions, compare the date, then the number after `_` (no suffix is 0).

The Android `versionCode` is `yyyyMMdd * 100 + rev` (so `2026.12.10_1` is `2026121001`), which always increases.

Pull request builds are not published and use `dev-<short sha>`.

## Where builds go

| | edge (develop) | latest (main) |
|---|---|---|
| GitHub release | rolling prerelease tagged `edge`, replaced by each build | a release per version, tagged with the version |
| Server image | `ghcr.io/joeshuff/tapestry-server:edge` and `:<version>` | `ghcr.io/joeshuff/tapestry-server:latest` and `:<version>` |

Release files:

| File | What it is |
|---|---|
| `tapestry-esp32s3.bin` | Firmware app image, what OTA downloads |
| `tapestry-esp32s3.factory.bin` | Full flash image (bootloader, partitions, app) for a first USB flash at offset 0x0 |
| `manifest.json` | OTA manifest: `version`, `channel`, `url`, `size`, `sha256`, and `sig` when signing is set up |
| `tapestry-android.apk` | Android app |

Stable URLs for OTA and download links:

- latest: `https://github.com/joeShuff/tapestry/releases/latest/download/manifest.json`
- edge: `https://github.com/joeShuff/tapestry/releases/download/edge/manifest.json`

These only work without a login once the repository is public. Until then, a player cannot fetch them on its own.

## Secrets (all optional)

| Secret | Used for |
|---|---|
| `FIRMWARE_SIGNING_KEY` | EC P-256 private key (PEM) that signs `manifest.json` for OTA. Without it the manifest has no `sig`. |
| `ANDROID_KEYSTORE_BASE64`, `ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_ALIAS`, `ANDROID_KEY_PASSWORD` | Signs the release APK. Without them CI ships the debug-signed APK, which installs fine but can't be upgraded to a release-signed one without uninstalling. |

## Running the server image

    docker run -d -p 8080:8080 -v tapestry-data:/data ghcr.io/joeshuff/tapestry-server:latest
