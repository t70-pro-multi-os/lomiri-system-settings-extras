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

// Settings > Power options: keep the screen on while charging (Android's
// developer option "Stay awake"); stay-awake, a session service, holds
// repowerd's display-on request while the setting is on and power is in.
import QtQuick 2.12
import GSettings 1.0
import SystemSettings 1.0
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3 as ListItem

ItemPage {
    id: root
    objectName: "powerOptionsPage"

    readonly property string domain: "lomiri-system-settings-extras"
    function tr(text) { return i18n.dtr(domain, text) }

    title: tr("Power options")

    GSettings {
        id: settings
        schema.id: "com.lomiri.system-settings-extras"
    }

    Column {
        anchors.left: parent.left
        anchors.right: parent.right

        ListItem.Standard {
            text: root.tr("Stay awake while charging")
            control: Switch {
                property bool serverChecked: settings.stayAwakeWhileCharging
                onServerCheckedChanged: checked = serverChecked
                Component.onCompleted: checked = serverChecked
                onTriggered: settings.stayAwakeWhileCharging = checked
            }
        }
        ListItem.Caption {
            text: root.tr("The screen does not turn off by itself while the device is connected to power.")
        }
    }
}
