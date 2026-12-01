.pragma library
// Names for the permission keys, app kinds and states (Lomiri.SystemSettings.Extras.Apps).

function permission(tr, key) {
    switch (key) {
    case "camera": return tr("Camera");
    case "microphone": return tr("Microphone");
    case "location": return tr("Location");
    case "files": return tr("Files and media");
    case "removable": return tr("Removable storage");
    case "network": return tr("Network");
    case "bluetooth": return tr("Nearby devices (Bluetooth)");
    case "contacts": return tr("Contacts");
    case "calendar": return tr("Calendar");
    }
    return key;
}

function icon(key) {
    switch (key) {
    case "camera": return "camera-symbolic";
    case "microphone": return "audio-input-microphone-symbolic";
    case "location": return "location";
    case "files": return "document-open";
    case "removable": return "media-memory-sd";
    case "network": return "network-wifi-symbolic";
    case "bluetooth": return "bluetooth-active";
    case "contacts": return "contact";
    case "calendar": return "calendar";
    }
    return "settings";
}

function kind(tr, kind) {
    switch (kind) {
    case "click": return tr("Ubuntu Touch app");
    case "snap": return tr("Snap");
    case "flatpak": return tr("Flatpak");
    case "appimage": return tr("AppImage");
    case "desktop": return tr("Desktop app");
    }
    return kind;
}

function state(tr, state) {
    switch (state) {
    case "allowed": return tr("Allowed");
    case "denied": return tr("Not allowed");
    case "ask": return tr("Asks when used");
    case "always": return tr("Always (set at install)");
    case "never": return tr("Never (set at install)");
    }
    return state;
}

// An Ubuntu Touch app's AppArmor policy group: what it lets the app do.
function group(tr, name) {
    switch (name) {
    case "accounts": return tr("Online accounts");
    case "audio": return tr("Play sound");
    case "bluetooth": return tr("Bluetooth");
    case "calendar": return tr("Calendar");
    case "camera": return tr("Camera");
    case "connectivity": return tr("Network status");
    case "contacts": return tr("Contacts");
    case "content_exchange": return tr("Open and share files with other apps");
    case "content_exchange_source": return tr("Give files to other apps");
    case "debug": return tr("Debugging");
    case "document_files": return tr("Documents");
    case "document_files_read": return tr("Documents (read only)");
    case "friends": return tr("Social networks");
    case "history": return tr("Call and message history");
    case "in-app-purchases": return tr("In-app purchases");
    case "keep-display-on": return tr("Keep the screen on");
    case "location": return tr("Location");
    case "microphone": return tr("Microphone");
    case "music_files": return tr("Music");
    case "music_files_read": return tr("Music (read only)");
    case "networking": return tr("Internet");
    case "picture_files": return tr("Pictures");
    case "picture_files_read": return tr("Pictures (read only)");
    case "push-notification-client": return tr("Push notifications");
    case "sensors": return tr("Sensors");
    case "usermetrics": return tr("Statistics on the lock screen");
    case "video": return tr("Play video");
    case "video_files": return tr("Videos");
    case "video_files_read": return tr("Videos (read only)");
    case "webview": return tr("Web content");
    }
    return name;
}

// A snap's interface.
function plug(tr, name) {
    switch (name) {
    case "audio-playback": return tr("Play sound");
    case "audio-record": return tr("Microphone");
    case "pulseaudio": return tr("Sound");
    case "camera": return tr("Camera");
    case "home": return tr("Your home folder");
    case "personal-files": return tr("Some of your personal files");
    case "removable-media": return tr("Removable storage");
    case "network": return tr("Internet");
    case "network-bind": return tr("Act as a server on the network");
    case "network-observe": return tr("Network status");
    case "network-manager-observe": return tr("Network status");
    case "network-control": return tr("Network settings");
    case "location-observe": return tr("Location");
    case "location-control": return tr("Location settings");
    case "bluez": return tr("Bluetooth");
    case "bluetooth-control": return tr("Bluetooth settings");
    case "opengl": return tr("Graphics acceleration");
    case "wayland": return tr("Show windows (Wayland)");
    case "x11": return tr("Show windows (X11)");
    case "desktop": return tr("Desktop services");
    case "desktop-legacy": return tr("Desktop services (older ones)");
    case "unity7": return tr("Desktop services (older ones)");
    case "gsettings": return tr("Desktop settings");
    case "browser-support": return tr("Browser sandbox");
    case "u2f-devices": return tr("Security keys");
    case "raw-usb": return tr("USB devices");
    case "joystick": return tr("Game controllers");
    case "cups": return tr("Printing");
    case "cups-control": return tr("Printer settings");
    case "screen-inhibit-control": return tr("Keep the screen on");
    case "hardware-observe": return tr("Hardware information");
    case "system-observe": return tr("System information");
    case "mount-observe": return tr("Mounted storage");
    case "upower-observe": return tr("Battery status");
    case "password-manager-service": return tr("Saved passwords");
    case "contacts-service": return tr("Contacts");
    case "calendar-service": return tr("Calendar");
    case "content": return tr("Shared runtime");
    case "dbus": return tr("Messages with other apps");
    case "mpris": return tr("Media controls");
    case "avahi-observe": return tr("Devices on the network");
    case "process-control": return tr("Other programs");
    case "shutdown": return tr("Restart and shut down");
    case "ssh-keys": return tr("SSH keys");
    case "fuse-support": return tr("Mount file systems (FUSE)");
    }
    return name;
}

// A Flatpak app's sandbox permission ("<context>:<value>").
function flatpak(tr, entry) {
    var i = entry.indexOf(":");
    var context = entry.substring(0, i);
    var value = entry.substring(i + 1);
    switch (entry) {
    case "shared:network": return tr("Internet");
    case "shared:ipc": return tr("Shared memory with other programs");
    case "sockets:x11": return tr("Show windows (X11)");
    case "sockets:fallback-x11": return tr("Show windows (X11)");
    case "sockets:wayland": return tr("Show windows (Wayland)");
    case "sockets:pulseaudio": return tr("Sound and microphone");
    case "sockets:cups": return tr("Printing");
    case "sockets:pcsc": return tr("Smart cards");
    case "sockets:ssh-auth": return tr("SSH keys");
    case "sockets:session-bus": return tr("Messages with every program");
    case "sockets:system-bus": return tr("Messages with system services");
    case "devices:dri": return tr("Graphics acceleration");
    case "devices:all": return tr("All devices (camera, USB, ...)");
    case "devices:input": return tr("Input devices");
    case "devices:usb": return tr("USB devices");
    case "features:bluetooth": return tr("Bluetooth");
    case "features:devel": return tr("Debugging");
    case "features:multiarch": return tr("Programs for other processors");
    case "filesystems:home": return tr("Your home folder");
    case "filesystems:host": return tr("All files");
    case "filesystems:host-os": return tr("System files");
    case "filesystems:host-etc": return tr("System settings files");
    case "filesystems:xdg-download": return tr("Downloads");
    case "filesystems:xdg-documents": return tr("Documents");
    case "filesystems:xdg-pictures": return tr("Pictures");
    case "filesystems:xdg-music": return tr("Music");
    case "filesystems:xdg-videos": return tr("Videos");
    }
    if (context === "filesystems")
        return tr("Files: %1").arg(value);
    return value;
}

// One entry of what an app asks for (Lomiri.SystemSettings.Extras.Apps requested()).
function requested(tr, entry) {
    switch (entry.kind) {
    case "group": return group(tr, entry.name);
    case "plug": return plug(tr, entry.name);
    case "flatpak": return flatpak(tr, entry.name);
    case "path-read": return tr("Reads %1").arg(entry.name);
    case "path-write": return tr("Reads and writes %1").arg(entry.name);
    case "unconfined": return tr("Everything: the app is not confined");
    }
    return entry.name;
}

function requestedState(tr, entry) {
    switch (entry.state) {
    case "granted": return entry.kind === "plug" ? tr("Connected") : tr("Allowed");
    case "not-granted": return tr("Not connected");
    }
    return state(tr, entry.state);
}
