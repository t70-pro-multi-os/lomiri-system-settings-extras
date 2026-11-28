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

// Settings > Location services: whether location also uses Wi-Fi and the
// mobile network, as Android's location services.
import QtQuick 2.12
import SystemSettings 1.0
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3 as ListItem
import T70.System 1.0

ItemPage {
    id: root
    objectName: "locationServicesPage"

    readonly property string domain: "lomiri-system-settings-extras"
    function tr(text) { return i18n.dtr(domain, text) }

    title: tr("Location services")

    LocationServices {
        id: location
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

            ListItem.Standard {
                text: root.tr("Wi-Fi and mobile network location")
                enabled: location.available
                control: Switch {
                    checked: location.networkLocation
                    onTriggered: location.setNetworkLocation(checked)
                }
            }
            ListItem.Caption {
                text: root.tr("Finds the device faster and indoors from nearby Wi-Fi access points and the mobile network, through BeaconDB. Only while an app asks for the location; networks whose name ends in _nomap are never sent. Off: GPS only.")
            }
            ListItem.Caption {
                visible: !location.available
                text: root.tr("The location service is not running.")
            }
            ListItem.Caption {
                visible: location.error !== ""
                text: root.tr("Could not change it: %1").arg(location.error)
            }
            ListItem.Standard {
                text: root.tr("Location on or off, and which apps may use it")
                progression: true
                onClicked: Qt.openUrlExternally("settings:///system/security-privacy")
            }
        }
    }
}
