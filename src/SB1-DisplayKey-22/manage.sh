#!/bin/sh
# Only on the original Surface Book with SB1TabletButtons Test21.
set -eu
cd "$(dirname "$0")"
name=local.sb1.DisplayKey
perms=/Library/PrivilegedHelperTools
dest=$perms/$name
plist=/Library/LaunchDaemons/$name.plist
test "$(id -u)" != 0
test "$(uname -m)" = x86_64
test "$(sw_vers -buildVersion)" = 25B78
case "$1" in
  install|remove|original) ;;
  *) exit 2;;
esac
mode=$1
if [ "$mode" = install ];then
  shasum -a 256 -c SHA256SUMS
  codesign --verify DisplayKey.signed
  plutil -lint "$name.plist"
  ioreg -r -c SB1TabletButtons -d1 -l |grep -q '"SB1VolumeBuild" = "Test21"'
  sudo -v
  if [ ! -d "$perms" ];then sudo install -d -o root -g wheel -m 755 "$perms"; fi
  test "$(stat -f %Su "$perms")" = root
  sudo pmset -a disablesleep 1
  sudo pmset -a sleep 0
  if sudo launchctl print "system/$name" >/dev/null 2>&1;then sudo launchctl bootout "system/$name"; fi
  sudo install -m 755 -o root -g wheel DisplayKey.signed "$dest"
  sudo install -m 644 -o root -g wheel "$name.plist" "$plist"
  sudo launchctl bootstrap system "$plist"
  "$dest" --check
else
  sudo -v
  if sudo launchctl print "system/$name" >/dev/null 2>&1;then sudo launchctl bootout "system/$name"; fi
  sudo rm -f "$plist" "$dest"
  if [ "$mode" = remove ];then exit 0;fi
  sudo pmset -a sleep 1
  sudo pmset -a disablesleep 0
fi
prefs="$HOME/Library/Group Containers/group.com.apple.usernoted/Library/Preferences/group.com.apple.usernoted.plist"
tmp=$(mktemp -d)
trap 'rm -f "$tmp/dnd.plist";rmdir "$tmp"' EXIT
plutil -extract dnd_prefs raw -o - "$prefs" |base64 -D >"$tmp/dnd.plist"
if [ "$mode" = install ];then pref=true;else pref=false;fi
plutil -replace dndDisplaySleep -bool "$pref" "$tmp/dnd.plist"
plutil -convert binary1 "$tmp/dnd.plist"
defaults write "$prefs" dnd_prefs -data "$(xxd -p "$tmp/dnd.plist"|tr -d '\n')"
launchctl kickstart -k "gui/$(id -u)/com.apple.usernoted"
sleep 1
launchctl kickstart -k "gui/$(id -u)/com.apple.notificationcenterui.agent"
sleep 2
plutil -extract dnd_prefs raw -o - "$prefs" |base64 -D | plutil -extract dndDisplaySleep raw -o - -
pmset -g |head -4
