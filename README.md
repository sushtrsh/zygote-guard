# Zygote Guard

A Zygisk module that blocks the app zygote preload of selected apps on Android.

Pick apps in the WebUI and their preload code stops pulling in app classes; framework
classes still load, so the zygote keeps working. Only child app zygotes are affected.

## Requirements

- Android 10+ (API 29) or newer, arm64-v8a / armeabi-v7a / x86_64 / x86
- Root with Zygisk (ReZygisk, Zygisk Next, or Magisk Zygisk)
- A root manager with WebUI support: KernelSU, APatch, or Magisk

Without Zygisk, the module installs but does nothing.

## Install

1. Download `zygoteguard.zip` from [Releases](https://github.com/sushtrsh/zygote-guard/releases).
2. Flash it in your root manager and reboot.
3. Open the module's WebUI and enable the apps you want to block.

The installer warns when Zygisk is missing (KernelSU/APatch), refuses a zip without
native libraries, and creates the config file with a short header if it does not exist.

## Usage

The WebUI lists installed apps (user and system, with icons) and lets you:

- search by app name or package
- filter by all / blocked / user / system
- toggle an app on or off
- add a process or package name manually
- remove an entry

The list is re-read every time an app zygote starts, so changes apply to newly started
apps without a reboot. If the target app is already running, force stop it first.

### Config file

`/data/adb/zygote_guard/denied.list`, one process or package name per line:

```
# comments start with #
com.example.app
com.example.app:remote
```

Matching is exact on the full name or on the part before `:` (base process name), so
`com.example.app` also covers `com.example.app:something`.