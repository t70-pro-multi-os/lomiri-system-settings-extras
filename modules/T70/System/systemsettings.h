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

#ifndef T70_SYSTEMSETTINGS_H
#define T70_SYSTEMSETTINGS_H

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

/* The settings of each saved Wi-Fi and Ethernet network, as Android's
 * network details: connect automatically, metered, MAC address privacy, IP
 * settings (DHCP or static) and DNS servers. Through nmcli, which asks
 * polkit (org.freedesktop.NetworkManager.settings.modify.system). */
class SavedNetworks : public QObject
{
    Q_OBJECT
    // [{uuid, name, type ("wifi" or "ethernet"), active}], active first,
    // then the most recently used.
    Q_PROPERTY(QVariantList networks READ networks NOTIFY networksChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit SavedNetworks(QObject *parent = nullptr);

    QVariantList networks() const { return m_networks; }
    QString error() const { return m_error; }

    Q_INVOKABLE void refresh();
    // {name, type, active, autoconnect (bool), metered ("unknown", "yes",
    // "no"), macPrivacy ("random", "device"; Wi-Fi), ipMethod ("dhcp",
    // "static"), address, prefix, gateway, dnsMode ("auto", "custom"),
    // dns1, dns2}; empty if the network is not there.
    Q_INVOKABLE QVariantMap settings(const QString &uuid);
    // Writes the values that differ from settings(uuid); a connected
    // network then reconnects with them (applied() follows). False, with
    // error set, when the values are not valid or nmcli refuses them.
    Q_INVOKABLE bool apply(const QString &uuid, const QVariantMap &values);
    // An IPv4 (family 4), IPv6 (6) or either (0) address.
    Q_INVOKABLE bool isAddress(const QString &text, int family = 0) const;

Q_SIGNALS:
    void networksChanged();
    void errorChanged();
    void applied(const QString &uuid, bool ok, const QString &error);

private:
    void setError(const QString &error);

    QVariantList m_networks;
    QString m_error;
};

/* lomiri-location-service's "report Wi-Fi and cell ids" state, which the
 * T70 network location provider (BeaconDB) follows: on, location also uses
 * nearby Wi-Fi access points and the mobile network, as Android's Wi-Fi
 * and mobile network location. */
class LocationServices : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(bool networkLocation READ networkLocation NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)

public:
    explicit LocationServices(QObject *parent = nullptr);

    bool available() const { return m_available; }
    bool networkLocation() const { return m_networkLocation; }
    QString error() const { return m_error; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void setNetworkLocation(bool on);

Q_SIGNALS:
    void changed();

private:
    bool m_available = false;
    bool m_networkLocation = false;
    QString m_error;
};

#endif
