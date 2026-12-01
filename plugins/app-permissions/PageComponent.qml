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

// Settings > Apps, as Android's: the default apps, then every installed app
// (click, snap, Flatpak, AppImage, desktop) with its permissions,
// notifications and everything it can use, or the apps by permission.
// Opened by settings:///system/app-permissions (?app=APP_ID for one app,
// ?service=camera for one permission).
import QtQuick 2.12
import SystemSettings 1.0
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3 as ListItem
import Lomiri.SystemSettings.Extras.Apps 1.0
import "Labels.js" as Labels

ItemPage {
    id: root
    objectName: "appPermissionsPage"

    readonly property string domain: "lomiri-system-settings-extras"
    function tr(text) { return i18n.dtr(domain, text) }

    title: tr("Apps")
    flickable: flick

    property bool byPermission: false

    AppPermissions {
        id: backend
    }

    // System Settings' Default apps page, which is not in the main list:
    // it is reached from here.
    readonly property var defaultAppsPlugin: pluginManager ? pluginManager.getByName("default-apps") : null

    function openDefaultApps() {
        pageStack.addPageToNextColumn(root, defaultAppsPlugin.pageComponent,
                                      { plugin: defaultAppsPlugin, pluginManager: pluginManager });
    }

    function openApp(app) {
        pageStack.addPageToNextColumn(root, Qt.resolvedUrl("AppPage.qml"),
                                      { app: app, backend: backend, pluginManager: pluginManager });
    }

    // What the URL asked for: an app (Lomiri's "App info") or a permission
    // (the camera app's settings:///system/permissions?service=camera). The
    // app list is read on a worker thread, so an app may have to wait for it.
    property string pendingApp: ""
    function openPendingApp() {
        if (pendingApp === "" || backend.loading)
            return;
        var id = backend.findApp(pendingApp);
        pendingApp = "";
        for (var i = 0; id !== "" && i < backend.apps.length; i++) {
            if (backend.apps[i].id === id) {
                openApp(backend.apps[i]);
                break;
            }
        }
    }

    onPushedOntoStack: {
        if (!pluginOptions)
            return;
        if (pluginOptions['app']) {
            pendingApp = pluginOptions['app'];
            openPendingApp();
        } else if (pluginOptions['service'] && backend.permissionKeys.indexOf(pluginOptions['service']) >= 0) {
            byPermission = true;
            pageStack.addPageToNextColumn(root, Qt.resolvedUrl("PermissionPage.qml"),
                                          { key: pluginOptions['service'], backend: backend });
        }
    }

    Connections {
        target: backend
        function onAppsChanged() { root.openPendingApp(); }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.height
        boundsBehavior: contentHeight > root.height ? Flickable.DragAndOvershootBounds
                                                   : Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick

        Column {
            id: column
            anchors.left: parent.left
            anchors.right: parent.right

            ListItem.Subtitled {
                objectName: "defaultAppsEntry"
                visible: root.defaultAppsPlugin !== null
                iconName: "stock_application"
                text: root.tr("Default apps")
                subText: root.tr("Browser, email, phone calls, messages and maps")
                progression: true
                onClicked: root.openDefaultApps()
            }

            ListItem.ItemSelector {
                objectName: "appsView"
                model: [root.tr("By app"), root.tr("By permission")]
                selectedIndex: root.byPermission ? 1 : 0
                onSelectedIndexChanged: root.byPermission = (selectedIndex === 1)
            }

            // By app
            Item {
                visible: !root.byPermission && backend.loading && backend.apps.length === 0
                width: parent.width
                height: visible ? units.gu(8) : 0
                ActivityIndicator {
                    anchors.centerIn: parent
                    running: parent.visible
                }
            }
            Repeater {
                model: root.byPermission ? [] : backend.apps
                delegate: ListItem.Subtitled {
                    objectName: "app_" + modelData.id
                    iconSource: modelData.icon
                    text: modelData.name
                    subText: Labels.kind(root.tr, modelData.kind)
                    progression: true
                    onClicked: root.openApp(modelData)
                }
            }
            ListItem.Caption {
                visible: !root.byPermission && !backend.loading && backend.apps.length === 0
                text: root.tr("No apps found.")
            }

            // By permission
            Repeater {
                model: root.byPermission ? backend.permissionKeys : []
                delegate: ListItem.Standard {
                    iconName: Labels.icon(modelData)
                    text: Labels.permission(root.tr, modelData)
                    progression: true
                    onClicked: pageStack.addPageToNextColumn(root, Qt.resolvedUrl("PermissionPage.qml"),
                                                             { key: modelData, backend: backend })
                }
            }
        }
    }
}
