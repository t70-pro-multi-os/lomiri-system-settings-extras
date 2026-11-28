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

// Settings > DNS: name servers for every network (NetworkManager's global
// DNS), in place of the ones the network hands out.
import QtQuick 2.12
import SystemSettings 1.0
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3 as ListItem
import T70.System 1.0

ItemPage {
    id: root
    objectName: "dnsPage"

    readonly property string domain: "lomiri-system-settings-extras"
    function tr(text) { return i18n.dtr(domain, text) }

    title: tr("DNS")

    DnsSettings {
        id: dns
    }

    readonly property var providers: [
        { name: "Cloudflare", servers: ["1.1.1.1", "1.0.0.1", "2606:4700:4700::1111", "2606:4700:4700::1001"] },
        { name: "Google", servers: ["8.8.8.8", "8.8.4.4", "2001:4860:4860::8888", "2001:4860:4860::8844"] },
        { name: "Quad9", servers: ["9.9.9.9", "149.112.112.112", "2620:fe::fe", "2620:fe::9"] },
        { name: "AdGuard", servers: ["94.140.14.14", "94.140.15.15", "2a10:50c0::ad1:ff", "2a10:50c0::ad2:ff"] }
    ]

    function providerIndex() {
        if (dns.servers.length === 0)
            return 0;
        for (var i = 0; i < providers.length; i++)
            if (JSON.stringify(providers[i].servers) === JSON.stringify(dns.servers))
                return i + 1;
        return providers.length + 1;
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
                id: selector
                text: root.tr("Name servers")
                expanded: true
                model: {
                    var names = [root.tr("From the network (automatic)")];
                    for (var i = 0; i < root.providers.length; i++)
                        names.push(root.providers[i].name);
                    names.push(root.tr("Custom"));
                    return names;
                }
                selectedIndex: root.providerIndex()
                onDelegateClicked: {
                    if (index === 0)
                        dns.setServers([]);
                    else if (index <= root.providers.length)
                        dns.setServers(root.providers[index - 1].servers);
                    else
                        custom.forceActiveFocus();
                }
            }

            ListItem.Header {
                text: root.tr("Custom name servers")
            }
            Item {
                anchors.left: parent.left
                anchors.right: parent.right
                height: custom.height + units.gu(2)
                TextField {
                    id: custom
                    anchors.left: parent.left
                    anchors.right: apply.left
                    anchors.margins: units.gu(2)
                    anchors.verticalCenter: parent.verticalCenter
                    placeholderText: "1.1.1.1, 2606:4700:4700::1111"
                    inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText
                    text: root.providerIndex() > root.providers.length ? dns.servers.join(", ") : ""
                }
                Button {
                    id: apply
                    anchors.right: parent.right
                    anchors.rightMargin: units.gu(2)
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.tr("Apply")
                    enabled: {
                        var list = custom.text.split(/[\s,]+/).filter(function (s) { return s !== "" });
                        return list.length > 0 && list.every(function (s) { return dns.isAddress(s) });
                    }
                    onClicked: dns.setServers(custom.text.split(/[\s,]+/).filter(function (s) { return s !== "" }))
                }
            }
            ListItem.Caption {
                text: root.tr("Used for every Wi-Fi and mobile data connection. Queries are not encrypted: encrypted DNS (Android's Private DNS) is not available yet.")
            }
            ListItem.Caption {
                visible: dns.error !== ""
                text: root.tr("Could not change the name servers: %1").arg(dns.error)
            }
        }
    }
}
