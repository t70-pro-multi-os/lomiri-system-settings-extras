# lomiri-system-settings-extras

Settings pages Ubuntu Touch does not have, as Lomiri System Settings plugins
(a `.settings` manifest and a QML page each), in a package of their own.

| Page | Side menu | Settings it changes |
|---|---|---|
| Sound details | Personal, after Sound | PulseAudio: the default sink and port (where media plays) and the stream-restore volumes of the roles multimedia, phone, alert and alarm, in 15 steps (module `T70.Sound`) |
| App permissions | System | click apps: the trust store (camera, microphone, location) and the AppArmor policy groups (read only); snaps: interface connections through snapd; Flatpak apps: the user override file and the portal permission store; all: Lomiri's lifecycle exemption (`com.canonical.qtmir lifecycle-exempt-appids`) (module `T70.Apps`) |
| Location services | System | lomiri-location-service's `DoesReportCellAndWifiIds`, which the T70 BeaconDB provider follows (module `T70.System`) |
| Power options | System | `com.lomiri.system-settings-extras stay-awake-while-charging`; the `stay-awake` session service holds repowerd's display-on request while it is on and power is in |
| Keyboard | Personal, after Language & Text | `com.lomiri.keyboard.maliit` `command-keys`, `height-scale`, `split-keyboard` (from the T70 build of lomiri-keyboard) |

Each network's own settings (Wi-Fi, Ethernet, mobile data: IP, DNS, metered,
MAC address) are System Settings' Wi-Fi, Ethernet and Cellular pages
(t70pro-lomiri-system-settings), not a page here.

Translations: `po/<lang>.po`, domain `lomiri-system-settings-extras`.
