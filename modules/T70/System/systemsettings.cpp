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

#include "systemsettings.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>

namespace {

const char locationService[] = "com.lomiri.location.Service";
const char locationPath[] = "/com/lomiri/location/Service";
const char locationProperty[] = "DoesReportCellAndWifiIds";

QDBusMessage dbusGetProperty(const char *service, const char *path, const char *interface, const char *name)
{
    QDBusMessage call = QDBusMessage::createMethodCall(QString::fromLatin1(service), QString::fromLatin1(path),
                                                       QStringLiteral("org.freedesktop.DBus.Properties"),
                                                       QStringLiteral("Get"));
    call << QString::fromLatin1(interface) << QString::fromLatin1(name);
    return QDBusConnection::systemBus().call(call, QDBus::Block, 5000);
}

QDBusMessage dbusSetProperty(const char *service, const char *path, const char *interface, const char *name,
                         const QVariant &value)
{
    QDBusMessage call = QDBusMessage::createMethodCall(QString::fromLatin1(service), QString::fromLatin1(path),
                                                       QStringLiteral("org.freedesktop.DBus.Properties"),
                                                       QStringLiteral("Set"));
    call << QString::fromLatin1(interface) << QString::fromLatin1(name) << QVariant::fromValue(QDBusVariant(value));
    // Let polkit ask for the password.
    call.setInteractiveAuthorizationAllowed(true);
    return QDBusConnection::systemBus().call(call, QDBus::Block, 120000);
}

} // namespace

LocationServices::LocationServices(QObject *parent)
    : QObject(parent)
{
    refresh();
}

void LocationServices::refresh()
{
    QDBusMessage reply = dbusGetProperty(locationService, locationPath, locationService, locationProperty);
    m_available = reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty();
    if (m_available) {
        QVariant value = reply.arguments().at(0);
        if (value.canConvert<QDBusVariant>())
            value = value.value<QDBusVariant>().variant();
        m_networkLocation = value.toBool();
    }
    Q_EMIT changed();
}

void LocationServices::setNetworkLocation(bool on)
{
    QDBusMessage reply = dbusSetProperty(locationService, locationPath, locationService, locationProperty, on);
    m_error = reply.type() == QDBusMessage::ErrorMessage ? reply.errorMessage() : QString();
    refresh();
}
