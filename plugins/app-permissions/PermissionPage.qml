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

// The apps that use one permission, as Android's permission manager.
import QtQuick 2.12
import SystemSettings 1.0
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3 as ListItem
import "Labels.js" as Labels

ItemPage {
    id: page

    property string key
    property var backend

    readonly property string domain: "lomiri-system-settings-extras"
    function tr(text) { return i18n.dtr(domain, text) }

    title: Labels.permission(tr, key)

    property var apps: []
    function reload() { apps = backend.appsWithPermission(key) }
    Component.onCompleted: reload()

    Connections {
        target: page.backend
        onPermissionsChanged: page.reload()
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

            Repeater {
                model: page.apps
                delegate: ListItem.Subtitled {
                    iconSource: modelData.icon
                    text: modelData.name
                    subText: Labels.state(page.tr, modelData.state) + " · " + Labels.kind(page.tr, modelData.kind)
                    highlightWhenPressed: false
                    control: Switch {
                        visible: modelData.changeable
                        checked: modelData.state === "allowed" || modelData.state === "always"
                        onTriggered: page.backend.setPermission(modelData.id, page.key, checked)
                    }
                }
            }
            ListItem.Caption {
                visible: page.apps.length === 0
                text: page.tr("No app uses this permission.")
            }
        }
    }
}
