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
#include <QHostAddress>
#include <QProcess>
#include <QProcessEnvironment>
#include <algorithm>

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

// Splits a line of nmcli's terse output (-t, escaped) at unescaped colons,
// into at most maxFields fields (-1: all).
QStringList splitTerse(const QString &line, int maxFields = -1)
{
    QStringList fields;
    QString field;
    bool escaped = false;
    for (const QChar c : line) {
        if (escaped) {
            field += c;
            escaped = false;
        } else if (c == QLatin1Char('\\')) {
            escaped = true;
        } else if (c == QLatin1Char(':') && (maxFields < 0 || fields.size() < maxFields - 1)) {
            fields << field;
            field.clear();
        } else {
            field += c;
        }
    }
    fields << field;
    return fields;
}

struct NmcliResult
{
    bool ok = false;
    QString output;
    QString error;
};

NmcliResult nmcli(const QStringList &args)
{
    QProcess process;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    process.setProcessEnvironment(env);
    process.start(QStringLiteral("nmcli"), args);
    NmcliResult result;
    // Long enough for polkit to ask for the password.
    if (!process.waitForFinished(120000)) {
        process.kill();
        process.waitForFinished();
        result.error = QStringLiteral("nmcli did not answer");
        return result;
    }
    result.ok = process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    result.output = QString::fromUtf8(process.readAllStandardOutput());
    result.error = QString::fromUtf8(process.readAllStandardError()).trimmed();
    return result;
}

// The "field:value" lines of nmcli -m multiline -t -f ... connection show.
QVariantMap connectionFields(const QString &uuid, const QStringList &fields)
{
    QVariantMap values;
    const NmcliResult result = nmcli({QStringLiteral("-m"), QStringLiteral("multiline"), QStringLiteral("-t"),
                                      QStringLiteral("-f"), fields.join(QLatin1Char(',')),
                                      QStringLiteral("connection"), QStringLiteral("show"), uuid});
    if (!result.ok)
        return values;
    for (const QString &line : result.output.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QStringList pair = splitTerse(line, 2);
        if (pair.size() == 2)
            values.insert(pair.at(0), pair.at(1));
    }
    return values;
}

QStringList listValue(const QVariant &value)
{
    QStringList items;
    for (const QString &item : value.toString().split(QLatin1Char(','), Qt::SkipEmptyParts))
        items << item.trimmed();
    return items;
}

} // namespace

SavedNetworks::SavedNetworks(QObject *parent)
    : QObject(parent)
{
    refresh();
}

void SavedNetworks::setError(const QString &error)
{
    if (error != m_error) {
        m_error = error;
        Q_EMIT errorChanged();
    }
}

void SavedNetworks::refresh()
{
    struct Entry
    {
        QVariantMap map;
        qlonglong used;
    };
    QList<Entry> entries;
    const NmcliResult result = nmcli({QStringLiteral("-t"), QStringLiteral("-f"),
                                      QStringLiteral("NAME,UUID,TYPE,DEVICE,TIMESTAMP"),
                                      QStringLiteral("connection"), QStringLiteral("show")});
    for (const QString &line : result.output.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QStringList f = splitTerse(line);
        if (f.size() < 5)
            continue;
        QString type;
        if (f.at(2) == QLatin1String("802-11-wireless"))
            type = QStringLiteral("wifi");
        else if (f.at(2) == QLatin1String("802-3-ethernet"))
            type = QStringLiteral("ethernet");
        else
            continue;
        QVariantMap map{{QStringLiteral("uuid"), f.at(1)},
                        {QStringLiteral("name"), f.at(0)},
                        {QStringLiteral("type"), type},
                        {QStringLiteral("active"), !f.at(3).isEmpty()}};
        entries.append({map, f.at(4).toLongLong()});
    }
    std::stable_sort(entries.begin(), entries.end(), [](const Entry &a, const Entry &b) {
        const bool aActive = a.map.value(QStringLiteral("active")).toBool();
        const bool bActive = b.map.value(QStringLiteral("active")).toBool();
        if (aActive != bActive)
            return aActive;
        return a.used > b.used;
    });
    QVariantList networks;
    for (const Entry &entry : entries)
        networks << entry.map;
    if (networks != m_networks) {
        m_networks = networks;
        Q_EMIT networksChanged();
    }
    setError(result.ok ? QString() : result.error);
}

QVariantMap SavedNetworks::settings(const QString &uuid)
{
    QVariantMap s;
    QVariantMap entry;
    for (const QVariant &n : m_networks)
        if (n.toMap().value(QStringLiteral("uuid")).toString() == uuid)
            entry = n.toMap();
    if (entry.isEmpty())
        return s;
    const QString type = entry.value(QStringLiteral("type")).toString();
    QStringList fields{QStringLiteral("connection.autoconnect"), QStringLiteral("connection.metered"),
                       QStringLiteral("ipv4.method"), QStringLiteral("ipv4.addresses"),
                       QStringLiteral("ipv4.gateway"), QStringLiteral("ipv4.dns"),
                       QStringLiteral("ipv4.ignore-auto-dns"), QStringLiteral("ipv6.dns")};
    if (type == QLatin1String("wifi"))
        fields << QStringLiteral("802-11-wireless.cloned-mac-address");
    const QVariantMap v = connectionFields(uuid, fields);
    if (v.isEmpty())
        return s;

    s = entry;
    s[QStringLiteral("autoconnect")] = v.value(QStringLiteral("connection.autoconnect")).toString() != QLatin1String("no");
    const QString metered = v.value(QStringLiteral("connection.metered")).toString();
    s[QStringLiteral("metered")] = metered == QLatin1String("yes") || metered == QLatin1String("no")
        ? metered : QStringLiteral("unknown");
    if (type == QLatin1String("wifi")) {
        // "stable" (a random address kept per network, Android's default)
        // and "random" (new on each connection) hide the device's address;
        // the default ("preserve") and "permanent" use it.
        const QString mac = v.value(QStringLiteral("802-11-wireless.cloned-mac-address")).toString();
        s[QStringLiteral("macPrivacy")] = mac == QLatin1String("stable") || mac == QLatin1String("random")
            ? QStringLiteral("random") : QStringLiteral("device");
    }
    const bool manual = v.value(QStringLiteral("ipv4.method")).toString() == QLatin1String("manual");
    s[QStringLiteral("ipMethod")] = manual ? QStringLiteral("static") : QStringLiteral("dhcp");
    const QStringList addresses = listValue(v.value(QStringLiteral("ipv4.addresses")));
    const QString first = addresses.value(0);
    s[QStringLiteral("address")] = first.section(QLatin1Char('/'), 0, 0);
    s[QStringLiteral("prefix")] = first.contains(QLatin1Char('/')) ? first.section(QLatin1Char('/'), 1, 1)
                                                                   : QStringLiteral("24");
    s[QStringLiteral("gateway")] = v.value(QStringLiteral("ipv4.gateway")).toString();
    const QStringList dns = listValue(v.value(QStringLiteral("ipv4.dns")))
        + listValue(v.value(QStringLiteral("ipv6.dns")));
    const bool custom = !dns.isEmpty()
        && v.value(QStringLiteral("ipv4.ignore-auto-dns")).toString() == QLatin1String("yes");
    s[QStringLiteral("dnsMode")] = custom ? QStringLiteral("custom") : QStringLiteral("auto");
    s[QStringLiteral("dns1")] = custom ? dns.value(0) : QString();
    s[QStringLiteral("dns2")] = custom ? dns.value(1) : QString();
    return s;
}

bool SavedNetworks::isAddress(const QString &text, int family) const
{
    QHostAddress address;
    if (!address.setAddress(text.trimmed()))
        return false;
    if (family == 4)
        return address.protocol() == QAbstractSocket::IPv4Protocol;
    if (family == 6)
        return address.protocol() == QAbstractSocket::IPv6Protocol;
    return true;
}

bool SavedNetworks::apply(const QString &uuid, const QVariantMap &values)
{
    const QVariantMap now = settings(uuid);
    if (now.isEmpty()) {
        setError(QStringLiteral("no such network"));
        return false;
    }
    auto value = [&](const char *key) { return values.value(QLatin1String(key), now.value(QLatin1String(key))); };
    auto changed = [&](const char *key) { return value(key) != now.value(QLatin1String(key)); };

    QStringList args{QStringLiteral("connection"), QStringLiteral("modify"), uuid};
    if (changed("autoconnect"))
        args << QStringLiteral("connection.autoconnect")
             << (value("autoconnect").toBool() ? QStringLiteral("yes") : QStringLiteral("no"));
    if (changed("metered")) {
        const QString metered = value("metered").toString();
        if (metered != QLatin1String("unknown") && metered != QLatin1String("yes") && metered != QLatin1String("no")) {
            setError(QStringLiteral("metered: unknown value %1").arg(metered));
            return false;
        }
        args << QStringLiteral("connection.metered") << metered;
    }
    if (now.value(QStringLiteral("type")).toString() == QLatin1String("wifi") && changed("macPrivacy"))
        args << QStringLiteral("802-11-wireless.cloned-mac-address")
             << (value("macPrivacy").toString() == QLatin1String("random") ? QStringLiteral("stable")
                                                                          : QStringLiteral("permanent"));

    const bool isStatic = value("ipMethod").toString() == QLatin1String("static");
    if (changed("ipMethod") || (isStatic && (changed("address") || changed("prefix") || changed("gateway")))) {
        if (isStatic) {
            const QString address = value("address").toString().trimmed();
            const QString gateway = value("gateway").toString().trimmed();
            bool prefixOk = false;
            const int prefix = value("prefix").toString().trimmed().toInt(&prefixOk);
            if (!isAddress(address, 4) || !prefixOk || prefix < 1 || prefix > 32
                || (!gateway.isEmpty() && !isAddress(gateway, 4))) {
                setError(QStringLiteral("invalid IP settings"));
                return false;
            }
            args << QStringLiteral("ipv4.method") << QStringLiteral("manual")
                 << QStringLiteral("ipv4.addresses") << QStringLiteral("%1/%2").arg(address).arg(prefix)
                 << QStringLiteral("ipv4.gateway") << gateway;
        } else {
            args << QStringLiteral("ipv4.method") << QStringLiteral("auto")
                 << QStringLiteral("ipv4.addresses") << QString()
                 << QStringLiteral("ipv4.gateway") << QString();
        }
    }

    const bool customDns = value("dnsMode").toString() == QLatin1String("custom");
    if (changed("dnsMode") || (customDns && (changed("dns1") || changed("dns2")))) {
        if (customDns) {
            QStringList v4, v6;
            for (const char *key : {"dns1", "dns2"}) {
                const QString server = value(key).toString().trimmed();
                if (server.isEmpty())
                    continue;
                if (isAddress(server, 4))
                    v4 << server;
                else if (isAddress(server, 6))
                    v6 << server;
                else {
                    setError(QStringLiteral("invalid DNS server %1").arg(server));
                    return false;
                }
            }
            if (v4.isEmpty() && v6.isEmpty()) {
                setError(QStringLiteral("no DNS server"));
                return false;
            }
            // Only these servers: none from DHCP or IPv6 router adverts.
            args << QStringLiteral("ipv4.dns") << v4.join(QLatin1Char(','))
                 << QStringLiteral("ipv4.ignore-auto-dns") << QStringLiteral("yes")
                 << QStringLiteral("ipv6.dns") << v6.join(QLatin1Char(','))
                 << QStringLiteral("ipv6.ignore-auto-dns") << QStringLiteral("yes");
        } else {
            args << QStringLiteral("ipv4.dns") << QString()
                 << QStringLiteral("ipv4.ignore-auto-dns") << QStringLiteral("no")
                 << QStringLiteral("ipv6.dns") << QString()
                 << QStringLiteral("ipv6.ignore-auto-dns") << QStringLiteral("no");
        }
    }

    if (args.size() == 3) {
        setError(QString());
        Q_EMIT applied(uuid, true, QString());
        return true;
    }
    const NmcliResult modified = nmcli(args);
    if (!modified.ok) {
        setError(modified.error);
        return false;
    }
    setError(QString());
    if (!now.value(QStringLiteral("active")).toBool()) {
        Q_EMIT applied(uuid, true, QString());
        return true;
    }
    // A connected network takes the new settings when it connects again, as
    // on Android.
    auto *up = new QProcess(this);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
    up->setProcessEnvironment(env);
    connect(up, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
            [this, up, uuid](int code, QProcess::ExitStatus status) {
                const bool ok = status == QProcess::NormalExit && code == 0;
                const QString error = ok ? QString() : QString::fromUtf8(up->readAllStandardError()).trimmed();
                up->deleteLater();
                refresh();
                Q_EMIT applied(uuid, ok, error);
            });
    up->start(QStringLiteral("nmcli"), {QStringLiteral("connection"), QStringLiteral("up"), uuid});
    return true;
}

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
