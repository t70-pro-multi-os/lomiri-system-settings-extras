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

// Settings > App permissions: Android's permission manager for click apps,
// snaps and Flatpak apps, by app or by permission.
import QtQuick 2.12
import SystemSettings 1.0
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3 as ListItem
import T70.Apps 1.0
import "Labels.js" as Labels

ItemPage {
    id: root
    objectName: "appPermissionsPage"

    readonly property string domain: "lomiri-system-settings-extras"
    function tr(text) { return i18n.dtr(domain, text) }

    title: tr("App permissions")

    property bool byPermission: false

    AppPermissions {
        id: backend
    }

    // settings:///system/app-permissions?app=APP_ID (Lomiri's "App info").
    onPushedOntoStack: {
        if (pluginOptions && pluginOptions['app']) {
            var id = backend.findApp(pluginOptions['app']);
            for (var i = 0; id !== "" && i < backend.apps.length; i++) {
                if (backend.apps[i].id === id) {
                    pageStack.addPageToNextColumn(root, Qt.resolvedUrl("AppPage.qml"),
                                                  { app: backend.apps[i], backend: backend });
                    break;
                }
            }
        }
    }

    Flickable {
        anchors.fill: parent
        contentHeight: column.height
        boundsBehavior: contentHeight > root.height ? Flickable.DragAndOvershootBounds
                                                   : Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick

        Column {
            id: column
            anchors.left: parent.left
            anchors.right: parent.right

            ListItem.ItemSelector {
                model: [root.tr("By app"), root.tr("By permission")]
                selectedIndex: root.byPermission ? 1 : 0
                onSelectedIndexChanged: root.byPermission = (selectedIndex === 1)
            }

            // By app
            Repeater {
                model: root.byPermission ? [] : backend.apps
                delegate: ListItem.Subtitled {
                    iconSource: modelData.icon
                    text: modelData.name
                    subText: Labels.kind(root.tr, modelData.kind)
                    progression: true
                    onClicked: pageStack.addPageToNextColumn(root, Qt.resolvedUrl("AppPage.qml"),
                                                             { app: modelData, backend: backend })
                }
            }
            ListItem.Caption {
                visible: !root.byPermission && backend.apps.length === 0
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
