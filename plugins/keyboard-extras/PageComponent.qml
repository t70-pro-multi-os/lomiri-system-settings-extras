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

// Settings > Keyboard: the on-screen keyboard settings lomiri-keyboard's
// T70 build adds (command-keys, height-scale, split-keyboard in
// com.lomiri.keyboard.maliit).
import QtQuick 2.12
import GSettings 1.0
import SystemSettings 1.0
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3 as ListItem

ItemPage {
    id: root
    objectName: "keyboardExtrasPage"

    readonly property string domain: "lomiri-system-settings-extras"
    function tr(text) { return i18n.dtr(domain, text) }

    title: tr("Keyboard")

    GSettings {
        id: osk
        schema.id: "com.lomiri.keyboard.maliit"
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
                text: root.tr("PC keys row")
                control: Switch {
                    property bool serverChecked: osk.commandKeys
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: osk.commandKeys = checked
                }
            }
            ListItem.Caption {
                text: root.tr("Esc, Tab, Ctrl, Alt, Fn (F1 to F12), Home, End, Page Up, Page Down and the arrows above the keys. Tap Ctrl or Alt for the next key, double-tap to keep it on.")
            }

            ListItem.Divider {}

            ListItem.Standard {
                text: root.tr("Keyboard height")
                control: Label {
                    text: Math.round(heightSlider.value * 100) + " %"
                }
            }
            Item {
                anchors.left: parent.left
                anchors.right: parent.right
                height: heightSlider.height + units.gu(2)

                Slider {
                    id: heightSlider
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.margins: units.gu(2)
                    anchors.verticalCenter: parent.verticalCenter
                    minimumValue: 0.6
                    maximumValue: 1.5
                    live: false
                    function formatValue(v) { return Math.round(v * 100) + " %" }
                    property real serverValue: osk.heightScale
                    onServerValueChanged: value = serverValue
                    Component.onCompleted: value = serverValue
                    // Steps of 5 %.
                    onValueChanged: {
                        var stepped = Math.round(value * 20) / 20;
                        if (Math.abs(stepped - osk.heightScale) > 0.001)
                            osk.heightScale = stepped;
                    }
                }
            }
            ListItem.Standard {
                text: root.tr("Reset height")
                enabled: Math.abs(osk.heightScale - 1.0) > 0.001
                onClicked: osk.heightScale = 1.0
            }

            ListItem.Divider {}

            ListItem.Standard {
                text: root.tr("Split keyboard")
                control: Switch {
                    property bool serverChecked: osk.splitKeyboard
                    onServerCheckedChanged: checked = serverChecked
                    Component.onCompleted: checked = serverChecked
                    onTriggered: osk.splitKeyboard = checked
                }
            }
            ListItem.Caption {
                text: root.tr("In landscape, the keys split into a left and a right half for typing with both thumbs.")
            }
        }
    }
}
