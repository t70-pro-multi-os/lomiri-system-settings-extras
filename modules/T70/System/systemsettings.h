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

/* NetworkManager's global DNS configuration: name servers used for every
 * connection in place of the ones the network hands out. Changing it asks
 * polkit (org.freedesktop.NetworkManager.settings.modify.global-dns). */
class DnsSettings : public QObject
{
    Q_OBJECT
    // Empty: the network's own DNS servers.
    Q_PROPERTY(QStringList servers READ servers NOTIFY serversChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    explicit DnsSettings(QObject *parent = nullptr);

    QStringList servers() const { return m_servers; }
    QString error() const { return m_error; }

    Q_INVOKABLE void refresh();
    // Sets the servers (IPv4 or IPv6 addresses); an empty list goes back
    // to the network's.
    Q_INVOKABLE void setServers(const QStringList &servers);
    Q_INVOKABLE bool isAddress(const QString &text) const;

Q_SIGNALS:
    void serversChanged();
    void errorChanged();

private:
    QStringList m_servers;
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
