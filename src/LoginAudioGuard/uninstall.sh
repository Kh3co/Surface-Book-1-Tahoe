#!/bin/sh
set -eu
test "$(id -u)" = 0 || { echo "Run with sudo"; exit 1; }
label=local.sb1.LoginAudioGuard
if /bin/launchctl print "system/$label" >/dev/null 2>&1; then
  /bin/launchctl bootout "system/$label"
fi
/bin/rm -f "/Library/LaunchDaemons/$label.plist" "/Library/PrivilegedHelperTools/$label"
