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

// Settings > Saved networks: each saved Wi-Fi and Ethernet network, with its
// own settings as on Android (connect automatically, metered, MAC address,
// IP settings, DNS).
import QtQuick 2.12
import SystemSettings 1.0
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3 as ListItem
import T70.System 1.0

ItemPage {
    id: root
    objectName: "savedNetworksPage"

    readonly property string domain: "lomiri-system-settings-extras"
    function tr(text) { return i18n.dtr(domain, text) }

    title: tr("Saved networks")

    SavedNetworks {
        id: networks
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

            Repeater {
                model: networks.networks
                delegate: ListItem.Subtitled {
                    iconName: modelData.type === "wifi" ? "network-wifi-symbolic" : "network-wired-symbolic"
                    text: modelData.name
                    subText: modelData.active ? root.tr("Connected")
                                              : (modelData.type === "wifi" ? root.tr("Wi-Fi") : root.tr("Ethernet"))
                    progression: true
                    onClicked: pageStack.addPageToNextColumn(root, Qt.resolvedUrl("NetworkPage.qml"),
                                                             { uuid: modelData.uuid, networks: networks })
                }
            }
            ListItem.Caption {
                visible: networks.networks.length === 0
                text: networks.error !== "" ? root.tr("Could not read the saved networks: %1").arg(networks.error)
                                            : root.tr("No saved networks.")
            }
        }
    }
}
