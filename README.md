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

Session services and scripts for System Settings' own pages:

| Service | Does |
|---|---|
| `stay-awake` | Battery's "Stay awake while charging": holds repowerd's display-on request while power is in |
| `proxy` | The proxy of the network in use (NetworkManager's primary connection; under a VPN without one, the network beneath it), as System Settings' network page keeps it per network (NetworkManager's proxy setting for a PAC URL; the profile's user data `org.t70pro.proxy.*` for a manual proxy): GSettings `org.gnome.system.proxy`, and the systemd user manager's and D-Bus activation's environment (`http_proxy`, `https_proxy`, `ftp_proxy`, `no_proxy`, upper case too; `auto_proxy` for a PAC URL) |
| `90-t70pro-waydroid-proxy` | NetworkManager dispatcher script: the same proxy as a running Waydroid's Android global `http_proxy` |

Which apps follow which (on Lomiri, whose desktop name is not GNOME's):

| Apps | Read |
|---|---|
| Firefox (snap or deb) | GSettings `org.gnome.system.proxy` |
| GLib/GIO apps | the environment, through glib-networking's libproxy module (its GNOME module and libproxy's GNOME config only with GNOME in `XDG_CURRENT_DESKTOP`) |
| Chromium, Electron (AppImages too) | the environment (`ProxyConfigServiceLinux` on a desktop it does not know); `auto_proxy` for a PAC URL |
| Qt apps, QtWebEngine (Morph) | the environment |
| curl, wget, Python, most command-line tools | the environment (no PAC) |
| Waydroid's Android apps | Android's global `http_proxy` (manual proxies; no bypass list, no PAC) |

Apps read the environment when they start: apps already running keep the
proxy they started with.

Each network's own settings (Wi-Fi, Ethernet, mobile data: IP, DNS, metered,
MAC address) are System Settings' Wi-Fi, Ethernet and Cellular pages
(t70pro-lomiri-system-settings), not a page here.

Translations: `po/<lang>.po`, domain `lomiri-system-settings-extras`.
