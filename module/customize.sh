# shellcheck shell=sh
SKIPUNZIP=1

CONFIG_DIR=/data/adb/zygote_guard
CONFIG_FILE=$CONFIG_DIR/denied.list

ui_print "- Zygote Guard"

if [ "$KSU" ] || [ "$APATCH" ]; then
  if [ -d /data/adb/modules/rezygisk ] || [ -d /data/adb/modules/zygisksu ]; then
    ui_print "- Zygisk terdeteksi"
  else
    ui_print "! Zygisk (ReZygisk / Zygisk Next) belum terpasang. Modul ini"
    ui_print "! tidak berfungsi tanpa itu."
  fi
fi

ui_print "- Mengekstrak file modul"
unzip -o "$ZIPFILE" -x 'META-INF/*' -d "$MODPATH" >&2

if [ ! -d "$MODPATH/zygisk" ] || ! ls "$MODPATH"/zygisk/*.so >/dev/null 2>&1; then
  abort "! Zip tidak berisi library Zygisk (zygisk/*.so)"
fi

set_perm_recursive "$MODPATH" 0 0 0755 0644

if [ ! -d "$CONFIG_DIR" ]; then
  mkdir -p "$CONFIG_DIR"
fi
if [ ! -f "$CONFIG_FILE" ]; then
  printf '%s\n' \
    '# Satu package per baris. Baris diawali # diabaikan.' \
    '# Dibaca ulang tiap App Zygote dijalankan, tanpa perlu reboot.' \
    > "$CONFIG_FILE"
fi
chmod 0755 "$CONFIG_DIR"
chmod 0644 "$CONFIG_FILE"

ui_print "- Daftar deny: $CONFIG_FILE"
ui_print "- Selesai. Reboot, lalu pilih app lewat WebUI modul."
