.pragma library
// Names for the permission keys, app kinds and states (T70.Apps).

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
