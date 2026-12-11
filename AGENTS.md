# Working on Tapestry

## Branches

- `develop` is the integration branch. Start every branch from `develop` and open every pull request into `develop`.
- `main` holds released code. It only changes by merging `develop` into it.
- Never push straight to `main` or `develop`; go through a pull request.

## What each push builds

`.github/workflows/build.yml` builds the firmware (`esp/`), the server image (`server/`) and the Android app (`app/`).

| Event | Channel | What gets published |
|---|---|---|
| Pull request | none | Build and tests only |
| Push to `develop` | edge | Version tag, rolling `edge` prerelease, `tapestry-server:edge` |
| Push to `main` | latest | Version tag, GitHub release, `tapestry-server:latest` |

Versions are dates: `yyyy.MM.dd`, then `yyyy.MM.dd_1`, `yyyy.MM.dd_2` for later builds the same day. CI works them out from git tags, so never bump a version by hand. Details in `docs/RELEASES.md`.

## Conventions the build relies on

- Firmware: an Arduino sketch in `esp/` built with arduino-cli for `esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB`. List every library in `esp/libraries.txt`. CI defines `TAPESTRY_FW_VERSION` (and `TAPESTRY_VERSION`) as a string; code must fall back to `"dev"` when it is not defined. `esp/tests/run.sh` (host tests, g++ only) and `esp/tools/prebuild.sh`, if present, run before compiling.
- Server: `server/Dockerfile`; tests in `server/tests/` run with pytest (from the repository root when a root `pytest.ini` exists, which also runs `player/tests`).
- App: Gradle project in `app/`, APK from `:androidApp`. CI passes `-PappVersionName` and `-PappVersionCode`.
