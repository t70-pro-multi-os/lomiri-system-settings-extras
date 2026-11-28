# lomiri-system-settings-extras

Settings pages Ubuntu Touch does not have, as Lomiri System Settings plugins
(a `.settings` manifest and a QML page each), in a package of their own.

| Page | Side menu | Settings it changes |
|---|---|---|
| Sound details | Personal, after Sound | PulseAudio: the default sink and port (where media plays) and the stream-restore volumes of the roles multimedia, phone, alert and alarm, in 15 steps (module `T70.Sound`) |
| Keyboard | Personal, after Language & Text | `com.lomiri.keyboard.maliit` `command-keys`, `height-scale`, `split-keyboard` (from the T70 build of lomiri-keyboard) |

Translations: `po/<lang>.po`, domain `lomiri-system-settings-extras`.
