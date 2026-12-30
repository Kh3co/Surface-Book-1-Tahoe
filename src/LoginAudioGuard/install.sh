#!/bin/sh
set -eu
test "$(id -u)" = 0 || { echo "Run with sudo"; exit 1; }
cd "$(dirname "$0")"
test "$(/usr/sbin/sysctl -n kern.osversion)" = 25B78
label=local.sb1.LoginAudioGuard
file="/Library/LaunchDaemons/$label.plist"
bin="/Library/PrivilegedHelperTools/$label"
test ! -e "$bin" && test ! -e "$file" || exit 1
/usr/bin/plutil -lint "$label.plist"
/usr/bin/codesign -f -s - "$label"
/usr/bin/install -o root -g wheel -m 755 "$label" "$bin"
/usr/bin/install -o root -g wheel -m 644 "$label.plist" "$file"
/bin/launchctl bootstrap system "$file"
