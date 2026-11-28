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
import Lomiri.Components.ListItems 1.3 as ListItem
import "Labels.js" as Labels

ItemPage {
    id: page

    property var app
    property var backend

    readonly property string domain: "lomiri-system-settings-extras"
    function tr(text) { return i18n.dtr(domain, text) }

    title: app ? app.name : ""

    property var permissions: []
    property bool background: false
    property string failure: ""

    function reload() {
        permissions = backend.permissions(app.id);
        background = backend.backgroundAllowed(app.id);
    }
    Component.onCompleted: reload()

    Connections {
        target: page.backend
        onPermissionsChanged: if (appId === page.app.id) page.reload()
        onChangeFailed: if (appId === page.app.id) page.failure = Labels.permission(page.tr, key)
    }

    Flickable {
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

            ListItem.Header {
                text: page.tr("Permissions")
            }
            Repeater {
                model: page.permissions
                delegate: ListItem.Subtitled {
                    iconName: Labels.icon(modelData.key)
                    text: Labels.permission(page.tr, modelData.key)
                    subText: Labels.state(page.tr, modelData.state)
                    highlightWhenPressed: false
                    control: Switch {
                        visible: modelData.changeable
                        checked: modelData.state === "allowed" || modelData.state === "always"
                        onTriggered: {
                            page.failure = "";
                            page.backend.setPermission(page.app.id, modelData.key, checked);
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
            ListItem.Standard {
                text: page.tr("Notifications")
                progression: true
                onClicked: Qt.openUrlExternally("settings:///system/notifications")
            }
        }
    }
}
