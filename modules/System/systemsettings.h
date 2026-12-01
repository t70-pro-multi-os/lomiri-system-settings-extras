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

#ifndef EXTRAS_SYSTEMSETTINGS_H
#define EXTRAS_SYSTEMSETTINGS_H

#include <QObject>

/* lomiri-location-service's "report Wi-Fi and cell ids" state, which the
 * network location provider (BeaconDB) follows: on, location also uses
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
