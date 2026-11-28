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

// Settings > Sound details: where media plays and the volume of each kind
// of sound, as Android's sound settings have them.
import QtQuick 2.12
import SystemSettings 1.0
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3 as ListItem
import T70.Sound 1.0

ItemPage {
    id: root
    objectName: "soundExtrasPage"

    readonly property string domain: "lomiri-system-settings-extras"
    function tr(text) { return i18n.dtr(domain, text) }

    title: tr("Sound details")

    SoundSettings {
        id: sound
    }

    function outputLabel(output) {
        switch (output.kind) {
        case "speaker": return tr("Speaker");
        case "headphones": return tr("Headphones");
        case "usb-headphones": return tr("USB headphones");
        case "usb-speaker": return tr("USB speaker");
        default: return output.description;
        }
    }

    // Android's volume streams; ringtones and notifications share one in
    // Ubuntu Touch (both play as "alert"), as on Android phones by default.
    readonly property var volumes: [
        { role: "multimedia", label: tr("Media") },
        { role: "phone", label: tr("Calls") },
        { role: "alert", label: tr("Ringtone and notifications") },
        { role: "alarm", label: tr("Alarms") }
    ]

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

            ListItem.Header {
                text: root.tr("Play media to")
            }
            Repeater {
                model: sound.outputs
                delegate: ListItem.Standard {
                    text: root.outputLabel(modelData)
                    control: Icon {
                        name: "tick"
                        width: units.gu(2)
                        height: width
                        visible: modelData.id === sound.activeOutput
                    }
                    onClicked: sound.selectOutput(modelData.id)
                }
            }
            ListItem.Caption {
                visible: sound.ready && sound.outputs.length <= 1
                text: root.tr("Connect headphones, a USB audio device or a Bluetooth device to choose where media plays.")
            }
            ListItem.Caption {
                visible: !sound.ready
                text: root.tr("The sound server is not running.")
            }

            ListItem.Header {
                text: root.tr("Volume")
            }
            Repeater {
                model: root.volumes
                delegate: Column {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    readonly property string role: modelData.role

                    ListItem.Standard {
                        text: modelData.label
                        showDivider: false
                        control: Label {
                            text: slider.value.toFixed(0) + " / " + sound.steps
                        }
                    }
                    Item {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        height: slider.height + units.gu(2)

                        Slider {
                            id: slider
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.margins: units.gu(2)
                            anchors.verticalCenter: parent.verticalCenter
                            minimumValue: 0
                            maximumValue: sound.steps
                            live: false
                            property bool known: false
                            enabled: sound.ready && known
                            function formatValue(v) { return v.toFixed(0) }
                            function sync() {
                                var step = sound.roleVolume(role);
                                known = step >= 0;
                                if (known)
                                    value = step;
                            }
                            Component.onCompleted: sync()
                            Connections {
                                target: sound
                                onRoleVolumesChanged: slider.sync()
                            }
                            onValueChanged: {
                                var step = Math.round(value);
                                if (enabled && step !== sound.roleVolume(role))
                                    sound.setRoleVolume(role, step);
                            }
                        }
                    }
                    ListItem.ThinDivider {}
                }
            }
        }
    }
}
