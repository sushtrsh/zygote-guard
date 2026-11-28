## Requirements

- Android 10+ with root and Zygisk (ReZygisk, Zygisk Next, or Magisk Zygisk)
- Root manager with WebUI support (KernelSU, APatch, or Magisk)

## Usage

1. Flash `zygoteguard.zip` from Releases and reboot.
2. Open the module's WebUI from your root manager and toggle the apps to block.
3. Force stop the target app if it is already running.

The list lives in `/data/adb/zygote_guard/denied.list` (one process name per line, `#` for comments).
