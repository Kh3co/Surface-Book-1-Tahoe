SB1 Test44 | https://github.com/Kh3co/Surface-Book-1-Tahoe/tree/main/src/AirportMarvell
Older build notes follow. The current release manifest supersedes previous build hashes.

Surface Book local Test14 build for Darwin 25.1.0 only. See SOURCE.txt.

The following original release notes describe the upstream package.

Marvell 88W8897 AirportMarvell V1.1.0 · macOS Tahoe 26 · x86_64
Build marker: _20261221-5a87c6cb3
Target: AirportMarvell-Tahoe
Use only on Darwin 25.0.0-25.99.99

Install
Bundle ID com.xiufeng-dev.AirportMarvell. If upgrading the former Marvell
port, replace its AirportItlwm.kext entry. Leave genuine Intel entries alone.
Back up a bootable EFI and keep a recovery connection. Remove earlier copies
through their original uninstall procedure. Copy AirportMarvell.kext into
EFI/OC/Kexts. Enable one Kernel > Add entry for the bundle, using
Contents/MacOS/AirportMarvell and Contents/Info.plist. Validate config.plist
with the matching ocvalidate and reboot. If startup fails, boot the backup
EFI and restore the previous kext and configuration together.

Protocol and changes
IO80211Family 1.5.0 with IOSkywalkFamily, WCL front end and the ItlDma arena, against the macOS 26 ABI headers.
Native Wi-Fi for Surface Pro 4 with PCIe 11ab:2b38. WPA2-Personal and
WPA2-Enterprise use CCMP. For enterprise networks, verify the server name
and trusted CA with your administrator. WPA3-SAE, mandatory PMF, TKIP
group keys and AWDL are unsupported.

The V1.1.0 release adds per-system builds for macOS 12, 13, 14.0, 14.4, 15.2+
and 26. Install only the build that matches the Darwin range printed above;
the 14, 15 and 26 builds use the IO80211Family and IOSkywalkFamily stack
instead of IO80211FamilyLegacy and are not interchangeable with the 12 and 13
ones.

The V1.0.0 release improves network switching, Block Ack recovery and
scanning during transfers. On a Surface Pro 4 running Monterey 12.7.6,
the release driver booted through OpenCore and switched from a personal
network to a saved enterprise network. DHCP and five HTTPS requests over
Wi-Fi succeeded. The enterprise gateway did not reply to ping.

Only the macOS 12 build has been run on hardware. The 13, 14 and 15 builds
passed build, layout, symbol and package checks only. The 26 build passed the
same checks and was also compared slot by slot against the shipping macOS 26
kernel collection.

Feedback
Report your model, macOS build, driver version and reproduction steps at
https://github.com/Xiufeng-dev/AirportMarvell/issues
Remove network names, addresses, account details and credentials first.
