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

// One saved network's settings, as Android's network details and its
// advanced options: connect automatically, metered, privacy (MAC address),
// IP settings (DHCP or static) and DNS (the network's, or your own).
import QtQuick 2.12
import SystemSettings 1.0
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3 as ListItem

ItemPage {
    id: page
    objectName: "networkPage"

    property string uuid
    property var networks

    readonly property string domain: "lomiri-system-settings-extras"
    function tr(text) { return i18n.dtr(domain, text) }

    property var current: ({})
    property bool busy: false
    property string status: ""

    title: current.name || ""

    readonly property var meteredValues: ["unknown", "yes", "no"]

    function load() {
        current = networks.settings(uuid);
        autoconnect.checked = current.autoconnect === true;
        metered.selectedIndex = Math.max(0, meteredValues.indexOf(current.metered));
        privacy.selectedIndex = current.macPrivacy === "random" ? 0 : 1;
        ipMethod.selectedIndex = current.ipMethod === "static" ? 1 : 0;
        address.text = current.address || "";
        prefix.text = current.prefix || "24";
        gateway.text = current.gateway || "";
        dnsMode.selectedIndex = current.dnsMode === "custom" ? 1 : 0;
        dns1.text = current.dns1 || "";
        dns2.text = current.dns2 || "";
    }

    function values() {
        var v = {
            autoconnect: autoconnect.checked,
            metered: meteredValues[metered.selectedIndex],
            ipMethod: ipMethod.selectedIndex === 1 ? "static" : "dhcp",
            address: address.text.trim(),
            prefix: prefix.text.trim(),
            gateway: gateway.text.trim(),
            dnsMode: dnsMode.selectedIndex === 1 ? "custom" : "auto",
            dns1: dns1.text.trim(),
            dns2: dns2.text.trim()
        };
        if (current.type === "wifi")
            v.macPrivacy = privacy.selectedIndex === 0 ? "random" : "device";
        return v;
    }

    readonly property bool staticValid: ipMethod.selectedIndex === 0
        || (networks.isAddress(address.text, 4)
            && /^\d+$/.test(prefix.text.trim()) && +prefix.text >= 1 && +prefix.text <= 32
            && (gateway.text.trim() === "" || networks.isAddress(gateway.text, 4)))
    readonly property bool dnsValid: dnsMode.selectedIndex === 0
        || (networks.isAddress(dns1.text, 0)
            && (dns2.text.trim() === "" || networks.isAddress(dns2.text, 0)))

    Component.onCompleted: load()

    Connections {
        target: networks
        onApplied: {
            if (uuid !== page.uuid)
                return;
            page.busy = false;
            page.status = ok ? page.tr("Saved.") : page.tr("Saved, but connecting again failed: %1").arg(error);
            page.load();
        }
    }

    Flickable {
        anchors.fill: parent
        contentHeight: column.height + units.gu(4)
        boundsBehavior: contentHeight > page.height ? Flickable.DragAndOvershootBounds
                                                   : Flickable.StopAtBounds
        flickableDirection: Flickable.VerticalFlick

        Column {
            id: column
            anchors.left: parent.left
            anchors.right: parent.right

            ListItem.Standard {
                text: page.tr("Connect automatically")
                control: Switch {
                    id: autoconnect
                }
            }

            ListItem.ItemSelector {
                id: metered
                text: page.tr("Metered")
                model: [page.tr("Detect automatically"), page.tr("Treat as metered"), page.tr("Treat as unmetered")]
            }

            ListItem.ItemSelector {
                id: privacy
                visible: page.current.type === "wifi"
                text: page.tr("Privacy")
                model: [page.tr("Use randomized MAC"), page.tr("Use device MAC")]
            }

            ListItem.ItemSelector {
                id: ipMethod
                text: page.tr("IP settings")
                model: [page.tr("DHCP"), page.tr("Static")]
            }
            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: units.gu(2)
                anchors.rightMargin: units.gu(2)
                spacing: units.gu(1)
                visible: ipMethod.selectedIndex === 1

                Label { text: page.tr("IP address") }
                TextField {
                    id: address
                    width: parent.width
                    placeholderText: "192.168.1.128"
                    inputMethodHints: Qt.ImhPreferNumbers | Qt.ImhNoPredictiveText
                }
                Label { text: page.tr("Gateway") }
                TextField {
                    id: gateway
                    width: parent.width
                    placeholderText: "192.168.1.1"
                    inputMethodHints: Qt.ImhPreferNumbers | Qt.ImhNoPredictiveText
                }
                Label { text: page.tr("Network prefix length") }
                TextField {
                    id: prefix
                    width: parent.width
                    placeholderText: "24"
                    inputMethodHints: Qt.ImhDigitsOnly
                }
                Item { width: 1; height: units.gu(1) }
            }

            ListItem.ItemSelector {
                id: dnsMode
                text: page.tr("DNS")
                model: [page.tr("From the network"), page.tr("Custom")]
            }
            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: units.gu(2)
                anchors.rightMargin: units.gu(2)
                spacing: units.gu(1)
                visible: dnsMode.selectedIndex === 1

                Label { text: page.tr("DNS 1") }
                TextField {
                    id: dns1
                    width: parent.width
                    placeholderText: "8.8.8.8"
                    inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                }
                Label { text: page.tr("DNS 2") }
                TextField {
                    id: dns2
                    width: parent.width
                    placeholderText: "8.8.4.4"
                    inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                }
                Item { width: 1; height: units.gu(1) }
            }

            Item {
                anchors.left: parent.left
                anchors.right: parent.right
                height: save.height + units.gu(3)
                Button {
                    id: save
                    anchors.right: parent.right
                    anchors.rightMargin: units.gu(2)
                    anchors.verticalCenter: parent.verticalCenter
                    text: page.tr("Save")
                    color: theme.palette.normal.positive
                    enabled: !page.busy && page.staticValid && page.dnsValid
                    onClicked: {
                        page.status = "";
                        page.busy = true;
                        if (!networks.apply(page.uuid, page.values())) {
                            page.busy = false;
                            page.status = page.tr("Could not save: %1").arg(networks.error);
                        }
                    }
                }
                ActivityIndicator {
                    anchors.right: save.left
                    anchors.rightMargin: units.gu(2)
                    anchors.verticalCenter: parent.verticalCenter
                    running: page.busy
                }
            }
            ListItem.Caption {
                visible: page.current.active === true
                text: page.tr("This network is connected: it connects again to use the new settings.")
            }
            ListItem.Caption {
                visible: page.status !== ""
                text: page.status
            }
        }
    }
}
