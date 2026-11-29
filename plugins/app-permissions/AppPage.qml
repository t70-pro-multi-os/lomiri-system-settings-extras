/*
 * Copyright 2026 lexia lim
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; version 3.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

// One app's permissions, as Android's App info > Permissions.
import QtQuick 2.12
import SystemSettings 1.0
import Lomiri.Components 1.3
import Lomiri.Components 1.3 as LC
import Lomiri.Components.ListItems 1.3 as ListItem
import "Labels.js" as Labels

ItemPage {
    id: page

    property var app
    property var backend

    readonly property string domain: "lomiri-system-settings-extras"
    function tr(text) { return i18n.dtr(domain, text) }

    title: app ? app.name : ""
    flickable: flick

    property var permissions: []
    property var requested: []
    property var notifications: ({ supported: false })
    property bool background: false
    property string failure: ""

    function reload() {
        // As Android, only what the app asks for: "never" is a permission
        // the app's policy does not have and cannot be given here.
        permissions = backend.permissions(app.id).filter(function (p) { return p.state !== "never" });
        requested = backend.requested(app.id);
        notifications = backend.notifications(app.id);
        background = backend.backgroundAllowed(app.id);
    }
    Component.onCompleted: reload()

    // What the app opens by default (System Settings' Default apps), from
    // the URL dispatcher without waiting: the backend answers from what it
    // knows and says changed() when the rest arrives.
    readonly property var defaultKinds: [
        { schemes: ["http", "https"], label: tr("Web links") },
        { schemes: ["mailto"], label: tr("Email") },
        { schemes: ["tel"], label: tr("Phone calls") },
        { schemes: ["sms"], label: tr("Messages") },
        { schemes: ["geo"], label: tr("Maps") }
    ]
    property var defaultApps: null
    property int defaultsRevision: 0
    readonly property var defaultFor: {
        defaultsRevision;
        if (!defaultApps || !app)
            return [];
        var desktopId = app.id + ".desktop";
        var labels = [];
        for (var i = 0; i < defaultKinds.length; i++) {
            if (defaultApps.current(defaultKinds[i].schemes[0]).desktopId === desktopId)
                labels.push(defaultKinds[i].label);
        }
        return labels;
    }
    Component.onDestruction: if (defaultApps) defaultApps.destroy()
    Timer {
        // After the page shows, so that it never waits for the module.
        interval: 0
        running: true
        onTriggered: {
            try {
                page.defaultApps = Qt.createQmlObject(
                    "import Lomiri.SystemSettings.DefaultApps 1.0; DefaultApps {}", page);
                page.defaultApps.changed.connect(function () { page.defaultsRevision++; });
            } catch (e) {
                page.defaultApps = null;  // System Settings without Default apps
            }
        }
    }
    readonly property var defaultAppsPlugin: pluginManager ? pluginManager.getByName("default-apps") : null

    Connections {
        target: page.backend
        onPermissionsChanged: if (appId === page.app.id) page.reload()
        onNotificationsChanged: if (appId === page.app.id) page.notifications = page.backend.notifications(page.app.id)
        onChangeFailed: if (appId === page.app.id) page.failure = Labels.permission(page.tr, key)
    }

    // The ways the app may notify, as System Settings' Notifications page
    // has them for an app.
    readonly property var notificationWays: [
        { key: "sounds", label: tr("Sound") },
        { key: "vibrations", label: tr("Vibration") },
        { key: "bubbles", label: tr("Notification bubbles") },
        { key: "list", label: tr("Notification list") }
    ]

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.height
        boundsBehavior: contentHeight > page.height ? Flickable.DragAndOvershootBounds
                                                   : Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick

        Column {
            id: column
            anchors.left: parent.left
            anchors.right: parent.right

            ListItem.Subtitled {
                iconSource: page.app.icon
                text: page.app.name
                subText: Labels.kind(page.tr, page.app.kind)
                highlightWhenPressed: false
            }

            ListItem.Subtitled {
                objectName: "defaultFor"
                visible: page.defaultFor.length > 0
                text: page.tr("Opens by default")
                subText: page.defaultFor.join(", ")
                progression: page.defaultAppsPlugin !== null
                onClicked: if (page.defaultAppsPlugin)
                    pageStack.addPageToNextColumn(page, page.defaultAppsPlugin.pageComponent,
                                                  { plugin: page.defaultAppsPlugin, pluginManager: page.pluginManager })
            }

            ListItem.Header {
                text: page.tr("Permissions")
            }
            Repeater {
                model: page.permissions
                // ListItems' Subtitled has no control slot: a ListItem with
                // a layout holds the icon, the two lines and the switch.
                delegate: LC.ListItem {
                    height: permissionLayout.height + (divider.visible ? divider.height : 0)
                    LC.ListItemLayout {
                        id: permissionLayout
                        title.text: Labels.permission(page.tr, modelData.key)
                        subtitle.text: Labels.state(page.tr, modelData.state)
                        Icon {
                            LC.SlotsLayout.position: LC.SlotsLayout.Leading
                            width: units.gu(3)
                            height: width
                            name: Labels.icon(modelData.key)
                        }
                        Switch {
                            LC.SlotsLayout.position: LC.SlotsLayout.Trailing
                            visible: modelData.changeable
                            checked: modelData.state === "allowed" || modelData.state === "always"
                            onTriggered: {
                                page.failure = "";
                                page.backend.setPermission(page.app.id, modelData.key, checked);
                            }
                        }
                    }
                }
            }
            ListItem.Caption {
                visible: page.permissions.length === 0
                text: page.tr("This app asks for none of these permissions.")
            }
            ListItem.Caption {
                visible: page.failure !== ""
                text: page.tr("Could not change: %1").arg(page.failure)
            }

            ListItem.Header {
                text: page.tr("Notifications")
            }
            ListItem.Standard {
                objectName: "notificationsEnabled"
                visible: page.notifications.supported
                text: page.tr("Show notifications")
                control: Switch {
                    checked: page.notifications.enabled === true
                    onTriggered: page.backend.setNotification(page.app.id, "enabled", checked)
                }
            }
            Repeater {
                model: page.notifications.supported ? page.notificationWays : []
                delegate: ListItem.Standard {
                    objectName: "notifications_" + modelData.key
                    text: modelData.label
                    enabled: page.notifications.enabled === true
                    control: Switch {
                        checked: page.notifications[modelData.key] === true
                        onTriggered: page.backend.setNotification(page.app.id, modelData.key, checked)
                    }
                }
            }
            ListItem.Caption {
                visible: !page.notifications.supported
                text: page.tr("The notifications of snaps and Flatpak apps cannot be turned off here yet, only those of Ubuntu Touch apps.")
            }

            ListItem.Header {
                text: page.tr("Everything this app can use")
            }
            Repeater {
                model: page.requested
                delegate: LC.ListItem {
                    objectName: "requested_" + index
                    height: requestedLayout.height + (divider.visible ? divider.height : 0)
                    LC.ListItemLayout {
                        id: requestedLayout
                        title.text: Labels.requested(page.tr, modelData)
                        subtitle.text: Labels.requestedState(page.tr, modelData)
                                       + (modelData.detail ? " · " + modelData.detail : "")
                        Switch {
                            LC.SlotsLayout.position: LC.SlotsLayout.Trailing
                            visible: modelData.changeable
                            checked: modelData.state === "granted" || modelData.state === "allowed"
                            onTriggered: {
                                page.failure = "";
                                if (modelData.kind === "plug")
                                    page.backend.setPlugConnected(page.app.id, modelData.plug, checked);
                                else
                                    page.backend.setPermission(page.app.id, modelData.name, checked);
                            }
                        }
                    }
                }
            }
            ListItem.Caption {
                visible: page.requested.length === 0
                text: page.tr("This app asks for nothing more than an app always has.")
            }

            ListItem.Header {
                text: page.tr("Other")
            }
            ListItem.Standard {
                text: page.tr("Run in the background")
                control: Switch {
                    checked: page.background
                    onTriggered: page.backend.setBackgroundAllowed(page.app.id, checked)
                }
            }
            ListItem.Caption {
                text: page.tr("Keeps the app running when it is not on screen, instead of pausing it. It uses more battery.")
            }
        }
    }
}
