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

#include "apppermissions.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusVariant>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStandardPaths>
#include <QtConcurrent/QtConcurrentRun>

#include <core/trust/resolve.h>
#include <core/trust/store.h>
// gio's headers name a struct member "signals", which Qt defines as a
// keyword macro.
#pragma push_macro("signals")
#undef signals
#include <gio/gio.h>
#include <glib.h>
#pragma pop_macro("signals")
#include <Snapd/Client>

#include <algorithm>
#include <chrono>

namespace {

const QStringList keys = {
    QStringLiteral("camera"), QStringLiteral("microphone"), QStringLiteral("location"),
    QStringLiteral("files"), QStringLiteral("removable"), QStringLiteral("network"),
    QStringLiteral("bluetooth"), QStringLiteral("contacts"), QStringLiteral("calendar"),
};

QVariantMap permission(const QString &key, const QString &state, bool changeable)
{
    return QVariantMap{{QStringLiteral("key"), key}, {QStringLiteral("state"), state},
                       {QStringLiteral("changeable"), changeable}};
}

// --- desktop files -----------------------------------------------------------

QString keyFileString(GKeyFile *file, const char *key, bool localized = false)
{
    gchar *value = localized ? g_key_file_get_locale_string(file, "Desktop Entry", key, nullptr, nullptr)
                             : g_key_file_get_string(file, "Desktop Entry", key, nullptr);
    QString result = QString::fromUtf8(value ? value : "");
    g_free(value);
    return result;
}

QString iconUrl(const QString &icon, const QString &desktopPath)
{
    if (icon.isEmpty())
        return QStringLiteral("image://theme/application-default-icon");
    if (icon.startsWith(QLatin1Char('/')))
        return QStringLiteral("file://") + icon;
    // Click apps name their icon relative to the package.
    if (icon.contains(QLatin1Char('/')) || icon.contains(QLatin1Char('.'))) {
        const QString path = QFileInfo(desktopPath).dir().filePath(icon);
        if (QFileInfo::exists(path))
            return QStringLiteral("file://") + path;
    }
    return QStringLiteral("image://theme/") + icon;
}

// --- click -------------------------------------------------------------------

// The AppArmor policy of a click app: { template, policy_groups }. click's
// apparmor hook links it as /var/lib/apparmor/clicks/<app id>.json, the id
// of the app's desktop file (pkg_app_version); else the hook file the
// package's manifest (.click/info/<pkg>.manifest) names.
QJsonObject clickAppArmor(const QString &appId, const QString &package, const QString &appName)
{
    QFile linked(QStringLiteral("/var/lib/apparmor/clicks/") + appId + QStringLiteral(".json"));
    if (linked.open(QIODevice::ReadOnly))
        return QJsonDocument::fromJson(linked.readAll()).object();
    const QStringList roots = {QStringLiteral("/opt/click.ubuntu.com/") + package + QStringLiteral("/current"),
                               QStringLiteral("/usr/share/click/preinstalled/") + package + QStringLiteral("/current")};
    for (const QString &root : roots) {
        QFile manifest(root + QStringLiteral("/.click/info/") + package + QStringLiteral(".manifest"));
        if (!manifest.open(QIODevice::ReadOnly))
            continue;
        const QJsonObject hooks = QJsonDocument::fromJson(manifest.readAll()).object().value(QStringLiteral("hooks")).toObject();
        QString apparmor = hooks.value(appName).toObject().value(QStringLiteral("apparmor")).toString();
        if (apparmor.isEmpty() && !hooks.isEmpty())
            apparmor = hooks.begin().value().toObject().value(QStringLiteral("apparmor")).toString();
        QFile policy(root + QLatin1Char('/') + apparmor);
        if (!apparmor.isEmpty() && policy.open(QIODevice::ReadOnly))
            return QJsonDocument::fromJson(policy.readAll()).object();
    }
    return QJsonObject();
}

const char *trustService(const QString &key)
{
    if (key == QLatin1String("camera"))
        return "CameraService";
    if (key == QLatin1String("microphone"))
        return "PulseAudio";
    if (key == QLatin1String("location"))
        return "LomiriLocationService";
    return nullptr;
}

// The latest trust store answer for any version of the package:
// "allowed", "denied" or "ask"; the full application id it was given for
// in fromId.
QString trustAnswer(const char *service, const QString &package, std::string *fromId)
{
    try {
        auto store = core::trust::resolve_store_in_session_with_name(service);
        auto query = store->query();
        query->execute();
        core::trust::Request latest;
        bool found = false;
        const std::string prefix = package.toStdString() + "_";
        while (query->status() != core::trust::Store::Query::Status::eor) {
            auto r = query->current();
            if ((r.from == package.toStdString() || r.from.rfind(prefix, 0) == 0)
                && r.feature.value == core::trust::Request::default_feature
                && (!found || r.when > latest.when)) {
                latest = r;
                found = true;
            }
            query->next();
        }
        if (!found)
            return QStringLiteral("ask");
        if (fromId)
            *fromId = latest.from;
        return latest.answer == core::trust::Request::Answer::granted ? QStringLiteral("allowed")
                                                                     : QStringLiteral("denied");
    } catch (const std::exception &e) {
        qWarning() << "trust store" << service << e.what();
        return QString();
    }
}

// --- snap --------------------------------------------------------------------

QStringList snapInterfaces(const QString &key)
{
    static const QHash<QString, QStringList> map = {
        {QStringLiteral("camera"), {QStringLiteral("camera")}},
        {QStringLiteral("microphone"), {QStringLiteral("audio-record")}},
        {QStringLiteral("location"), {QStringLiteral("location-observe"), QStringLiteral("location-control")}},
        {QStringLiteral("files"), {QStringLiteral("home"), QStringLiteral("personal-files")}},
        {QStringLiteral("removable"), {QStringLiteral("removable-media")}},
        {QStringLiteral("network"), {QStringLiteral("network")}},
        {QStringLiteral("bluetooth"), {QStringLiteral("bluez"), QStringLiteral("bluetooth-control")}},
        {QStringLiteral("contacts"), {QStringLiteral("contacts-service")}},
        {QStringLiteral("calendar"), {QStringLiteral("calendar-service")}},
    };
    return map.value(key);
}

// --- flatpak -----------------------------------------------------------------

QString flatpakAppDir(const QString &appId)
{
    const QStringList roots = {QDir::homePath() + QStringLiteral("/.local/share/flatpak/app/"),
                               QStringLiteral("/var/lib/flatpak/app/")};
    for (const QString &root : roots)
        if (QFileInfo::exists(root + appId + QStringLiteral("/current/active/metadata")))
            return root + appId + QStringLiteral("/current/active");
    return QString();
}

QString userOverridePath(const QString &appId)
{
    return QDir::homePath() + QStringLiteral("/.local/share/flatpak/overrides/") + appId;
}

QStringList keyFileList(const QString &path, const char *key)
{
    QStringList result;
    GKeyFile *file = g_key_file_new();
    if (g_key_file_load_from_file(file, QFile::encodeName(path).constData(), G_KEY_FILE_NONE, nullptr)) {
        gsize n = 0;
        gchar **values = g_key_file_get_string_list(file, "Context", key, &n, nullptr);
        for (gsize i = 0; values && i < n; i++)
            if (values[i][0])
                result << QString::fromUtf8(values[i]);
        g_strfreev(values);
    }
    g_key_file_free(file);
    return result;
}

// The effective [Context] list: the app's metadata, then the system and the
// user overrides ("x" adds, "!x" removes).
QStringList flatpakContext(const QString &appId, const char *key)
{
    QStringList effective = keyFileList(flatpakAppDir(appId) + QStringLiteral("/metadata"), key);
    for (const QString &path : {QStringLiteral("/var/lib/flatpak/overrides/") + appId, userOverridePath(appId)}) {
        for (const QString &entry : keyFileList(path, key)) {
            if (entry.startsWith(QLatin1Char('!')))
                effective.removeAll(entry.mid(1));
            else if (!effective.contains(entry))
                effective << entry;
        }
    }
    return effective;
}

// Sets one entry in the user's override: "value" (allowed) or "!value".
bool setFlatpakOverride(const QString &appId, const char *key, const QString &value, bool allowed)
{
    const QString path = userOverridePath(appId);
    QDir().mkpath(QFileInfo(path).path());
    GKeyFile *file = g_key_file_new();
    g_key_file_load_from_file(file, QFile::encodeName(path).constData(), G_KEY_FILE_KEEP_COMMENTS, nullptr);
    QStringList entries = keyFileList(path, key);
    entries.removeAll(value);
    entries.removeAll(QLatin1Char('!') + value);
    entries << (allowed ? value : QLatin1Char('!') + value);
    QList<QByteArray> utf8;
    QVector<const gchar *> list;
    for (const QString &entry : entries)
        utf8 << entry.toUtf8();
    for (const QByteArray &entry : utf8)
        list << entry.constData();
    g_key_file_set_string_list(file, "Context", key, list.constData(), list.size());
    const bool ok = g_key_file_save_to_file(file, QFile::encodeName(path).constData(), nullptr);
    g_key_file_free(file);
    return ok;
}

// The portal permission store: the app's entry in table/id, or empty.
QStringList portalPermission(const QString &table, const QString &id, const QString &appId)
{
    QDBusMessage call = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.impl.portal.PermissionStore"),
        QStringLiteral("/org/freedesktop/impl/portal/PermissionStore"),
        QStringLiteral("org.freedesktop.impl.portal.PermissionStore"), QStringLiteral("Lookup"));
    call << table << id;
    QDBusMessage reply = QDBusConnection::sessionBus().call(call, QDBus::Block, 3000);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
        return QStringList();
    QMap<QString, QStringList> permissions;
    const QDBusArgument argument = reply.arguments().at(0).value<QDBusArgument>();
    argument >> permissions;
    return permissions.value(appId);
}

bool setPortalPermission(const QString &table, const QString &id, const QString &appId, const QStringList &value)
{
    QDBusMessage call = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.impl.portal.PermissionStore"),
        QStringLiteral("/org/freedesktop/impl/portal/PermissionStore"),
        QStringLiteral("org.freedesktop.impl.portal.PermissionStore"), QStringLiteral("SetPermission"));
    call << table << true << id << appId << value;
    return QDBusConnection::sessionBus().call(call, QDBus::Block, 3000).type() == QDBusMessage::ReplyMessage;
}

// --- background --------------------------------------------------------------

const char lifecycleSchema[] = "com.canonical.qtmir";
const char lifecycleKey[] = "lifecycle-exempt-appids";

GSettings *lifecycleSettings()
{
    GSettingsSchemaSource *source = g_settings_schema_source_get_default();
    GSettingsSchema *schema = source ? g_settings_schema_source_lookup(source, lifecycleSchema, TRUE) : nullptr;
    if (!schema)
        return nullptr;
    g_settings_schema_unref(schema);
    return g_settings_new(lifecycleSchema);
}

// Lomiri compares the part of the application id before the first "_".
QString shortAppId(const QVariantMap &app)
{
    return app.value(QStringLiteral("id")).toString().section(QLatin1Char('_'), 0, 0);
}

} // namespace

AppPermissions::AppPermissions(QObject *parent)
    : QObject(parent)
    , m_snapd(new QSnapdClient(this))
{
    qDBusRegisterMetaType<QMap<QString, QStringList>>();
    m_snapd->setAllowInteraction(true);
    refresh();
}

AppPermissions::~AppPermissions() = default;

QStringList AppPermissions::permissionKeys() const
{
    return keys;
}

namespace {
// A desktop app the Lomiri app drawer shows: an application, not hidden, not
// kept from Lomiri by OnlyShowIn or NotShowIn.
bool shownInLomiri(GKeyFile *file)
{
    gchar *type = g_key_file_get_string(file, "Desktop Entry", "Type", nullptr);
    const bool application = type && QByteArray(type) == "Application";
    g_free(type);
    if (!application || g_key_file_get_boolean(file, "Desktop Entry", "Hidden", nullptr))
        return false;
    gchar **only = g_key_file_get_string_list(file, "Desktop Entry", "OnlyShowIn", nullptr, nullptr);
    bool shown = true;
    if (only) {
        shown = false;
        for (gchar **d = only; *d; ++d)
            if (QByteArray(*d) == "Lomiri")
                shown = true;
        g_strfreev(only);
    }
    gchar **notShown = g_key_file_get_string_list(file, "Desktop Entry", "NotShowIn", nullptr, nullptr);
    if (notShown) {
        for (gchar **d = notShown; *d; ++d)
            if (QByteArray(*d) == "Lomiri")
                shown = false;
        g_strfreev(notShown);
    }
    return shown;
}

// The apps, read from their desktop files: plain file reading, run on a
// worker thread so that the Apps page never waits for it.
QVariantList scanApps()
{
    const QString home = QDir::homePath();
    // "local": click apps (pkg_app_version.desktop), AppImages (X-Lomiri-AppImage,
    // lomiri-appimage's entries) and the user's own desktop apps; "desktop": the
    // system's desktop apps (debs), which run unconfined.
    const QList<QPair<QString, QString>> dirs = {
        {home + QStringLiteral("/.local/share/applications"), QStringLiteral("local")},
        {QStringLiteral("/var/lib/snapd/desktop/applications"), QStringLiteral("snap")},
        {home + QStringLiteral("/.local/share/flatpak/exports/share/applications"), QStringLiteral("flatpak")},
        {QStringLiteral("/var/lib/flatpak/exports/share/applications"), QStringLiteral("flatpak")},
        {QStringLiteral("/usr/share/applications"), QStringLiteral("desktop")},
    };
    QVariantList apps;
    QSet<QString> seen;
    for (const auto &dir : dirs) {
        const QFileInfoList files = QDir(dir.first).entryInfoList({QStringLiteral("*.desktop")}, QDir::Files);
        for (const QFileInfo &info : files) {
            GKeyFile *file = g_key_file_new();
            if (!g_key_file_load_from_file(file, QFile::encodeName(info.absoluteFilePath()).constData(),
                                           G_KEY_FILE_NONE, nullptr)
                || g_key_file_get_boolean(file, "Desktop Entry", "NoDisplay", nullptr)) {
                g_key_file_free(file);
                continue;
            }
            QVariantMap app;
            QString kind = dir.second;
            QString id = info.completeBaseName();
            QString owner;  // package, snap or Flatpak app id
            if (kind == QLatin1String("local")) {
                if (g_key_file_has_key(file, "Desktop Entry", "X-Lomiri-AppImage", nullptr))
                    kind = QStringLiteral("appimage");
                else if (id.count(QLatin1Char('_')) >= 2)
                    kind = QStringLiteral("click");
                else
                    kind = QStringLiteral("desktop");
            }
            if (kind == QLatin1String("desktop") && !shownInLomiri(file)) {
                g_key_file_free(file);
                continue;
            }
            if (kind == QLatin1String("click")) {
                // pkg_app_version.desktop, written by click's desktop hook.
                if (id.count(QLatin1Char('_')) < 2) {
                    g_key_file_free(file);
                    continue;
                }
                owner = id.section(QLatin1Char('_'), 0, 0);
                app[QStringLiteral("appName")] = id.section(QLatin1Char('_'), 1, 1);
            } else if (kind == QLatin1String("snap")) {
                owner = keyFileString(file, "X-SnapInstanceName");
                if (owner.isEmpty())
                    owner = id.section(QLatin1Char('_'), 0, 0);
            } else if (kind == QLatin1String("flatpak")) {
                owner = keyFileString(file, "X-Flatpak");
                if (owner.isEmpty())
                    owner = id;
            } else {
                // AppImages and desktop apps: the desktop file id, which is
                // lomiri-app-launch's APP_ID for them.
                owner = id;
            }
            // One entry per click package, snap or Flatpak app.
            if (seen.contains(kind + QLatin1Char(':') + owner)) {
                g_key_file_free(file);
                continue;
            }
            seen << kind + QLatin1Char(':') + owner;
            app[QStringLiteral("id")] = id;
            app[QStringLiteral("owner")] = owner;
            app[QStringLiteral("kind")] = kind;
            app[QStringLiteral("name")] = keyFileString(file, "Name", true);
            app[QStringLiteral("icon")] = iconUrl(keyFileString(file, "Icon"), info.absoluteFilePath());
            g_key_file_free(file);
            apps << app;
        }
    }
    std::sort(apps.begin(), apps.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(QStringLiteral("name")).toString().localeAwareCompare(
                   b.toMap().value(QStringLiteral("name")).toString()) < 0;
    });
    return apps;
}
} // namespace

void AppPermissions::refresh()
{
    if (m_loading) {
        m_refreshAgain = true;
        return;
    }
    m_loading = true;
    Q_EMIT loadingChanged();
    auto *watcher = new QFutureWatcher<QVariantList>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher]() {
        m_apps = watcher->result();
        watcher->deleteLater();
        m_loading = false;
        Q_EMIT appsChanged();
        Q_EMIT loadingChanged();
        if (m_refreshAgain) {
            m_refreshAgain = false;
            refresh();
        }
    });
    watcher->setFuture(QtConcurrent::run(scanApps));
}

QVariantMap AppPermissions::appById(const QString &appId) const
{
    for (const QVariant &app : m_apps)
        if (app.toMap().value(QStringLiteral("id")).toString() == appId)
            return app.toMap();
    return QVariantMap();
}

QString AppPermissions::findApp(const QString &appId) const
{
    // The desktop file id; lomiri-app-launch's short id of a click app
    // (pkg_app, no version); a snap, Flatpak or package name.
    for (const QVariant &v : m_apps) {
        const QVariantMap app = v.toMap();
        const QString id = app.value(QStringLiteral("id")).toString();
        if (id == appId)
            return id;
    }
    for (const QVariant &v : m_apps) {
        const QVariantMap app = v.toMap();
        const QString id = app.value(QStringLiteral("id")).toString();
        if (id.startsWith(appId + QLatin1Char('_')) || app.value(QStringLiteral("owner")).toString() == appId)
            return id;
    }
    return QString();
}

QVariantList AppPermissions::permissions(const QString &appId)
{
    const QVariantMap app = appById(appId);
    const QString kind = app.value(QStringLiteral("kind")).toString();
    if (kind == QLatin1String("click"))
        return clickPermissions(app);
    if (kind == QLatin1String("snap"))
        return snapPermissions(app);
    if (kind == QLatin1String("flatpak"))
        return flatpakPermissions(app);
    return QVariantList();
}

QVariantList AppPermissions::appsWithPermission(const QString &key)
{
    QVariantList result;
    for (const QVariant &entry : m_apps) {
        QVariantMap app = entry.toMap();
        for (const QVariant &p : permissions(app.value(QStringLiteral("id")).toString())) {
            const QVariantMap perm = p.toMap();
            if (perm.value(QStringLiteral("key")).toString() == key) {
                app[QStringLiteral("state")] = perm.value(QStringLiteral("state"));
                app[QStringLiteral("changeable")] = perm.value(QStringLiteral("changeable"));
                result << app;
            }
        }
    }
    return result;
}

void AppPermissions::setPermission(const QString &appId, const QString &key, bool allowed)
{
    const QVariantMap app = appById(appId);
    const QString kind = app.value(QStringLiteral("kind")).toString();
    if (kind == QLatin1String("click"))
        setClickPermission(app, key, allowed);
    else if (kind == QLatin1String("snap"))
        setSnapPermission(app, key, allowed);
    else if (kind == QLatin1String("flatpak"))
        setFlatpakPermission(app, key, allowed);
}

// --- click ---------------------------------------------------------------------

QVariantList AppPermissions::clickPermissions(const QVariantMap &app)
{
    const QString package = app.value(QStringLiteral("owner")).toString();
    const QJsonObject policy = clickAppArmor(app.value(QStringLiteral("id")).toString(), package,
                                             app.value(QStringLiteral("appName")).toString());
    const bool unconfined = policy.value(QStringLiteral("template")).toString() == QLatin1String("unconfined");
    QSet<QString> groups;
    for (const QJsonValue &group : policy.value(QStringLiteral("policy_groups")).toArray())
        groups << group.toString();

    QVariantList result;
    for (const QString &key : keys) {
        if (unconfined) {
            result << permission(key, QStringLiteral("always"), false);
            continue;
        }
        if (const char *service = trustService(key)) {
            // Asked through the trust store, if the app's policy lets it
            // use the device at all.
            // The camera group covers recording video with sound too
            // (camera.ubports has camera and audio, no microphone group).
            static const QHash<QString, QStringList> group = {
                {QStringLiteral("camera"), {QStringLiteral("camera")}},
                {QStringLiteral("microphone"), {QStringLiteral("microphone"), QStringLiteral("camera")}},
                {QStringLiteral("location"), {QStringLiteral("location")}},
            };
            bool uses = policy.isEmpty();
            for (const QString &g : group.value(key))
                uses = uses || groups.contains(g);
            if (!uses)
                continue;
            const QString answer = trustAnswer(service, package, nullptr);
            if (!answer.isEmpty())
                result << permission(key, answer, true);
            continue;
        }
        // Fixed at install: the AppArmor policy groups.
        static const QHash<QString, QStringList> fixed = {
            {QStringLiteral("network"), {QStringLiteral("networking")}},
            {QStringLiteral("contacts"), {QStringLiteral("contacts")}},
            {QStringLiteral("calendar"), {QStringLiteral("calendar")}},
            // The user's pictures, music, videos and documents.
            {QStringLiteral("files"), {QStringLiteral("picture_files"), QStringLiteral("picture_files_read"),
                                       QStringLiteral("music_files"), QStringLiteral("music_files_read"),
                                       QStringLiteral("video_files"), QStringLiteral("video_files_read"),
                                       QStringLiteral("document_files"), QStringLiteral("document_files_read")}},
        };
        if (!fixed.contains(key) || policy.isEmpty())
            continue;
        bool has = false;
        for (const QString &g : fixed.value(key))
            has = has || groups.contains(g);
        result << permission(key, has ? QStringLiteral("always") : QStringLiteral("never"), false);
    }
    return result;
}

void AppPermissions::setClickPermission(const QVariantMap &app, const QString &key, bool allowed)
{
    const char *service = trustService(key);
    if (!service)
        return;
    const QString package = app.value(QStringLiteral("owner")).toString();
    std::string from;
    trustAnswer(service, package, &from);
    if (from.empty())
        from = app.value(QStringLiteral("id")).toString().toStdString();
    try {
        auto store = core::trust::resolve_store_in_session_with_name(service);
        core::trust::Request r;
        r.from = from;
        r.feature = core::trust::Feature(core::trust::Request::default_feature);
        r.when = std::chrono::system_clock::now();
        r.answer = allowed ? core::trust::Request::Answer::granted : core::trust::Request::Answer::denied;
        store->add(r);
        Q_EMIT permissionsChanged(app.value(QStringLiteral("id")).toString());
    } catch (const std::exception &e) {
        Q_EMIT changeFailed(app.value(QStringLiteral("id")).toString(), key, QString::fromUtf8(e.what()));
    }
}

// --- snap ------------------------------------------------------------------------

QVariantList AppPermissions::snapPermissions(const QVariantMap &app)
{
    const QString snap = app.value(QStringLiteral("owner")).toString();
    QScopedPointer<QSnapdGetConnectionsRequest> request(
        m_snapd->getConnections(QSnapdClient::SelectAll, snap, QString()));
    request->runSync();
    if (request->error() != QSnapdRequest::NoError) {
        qWarning() << "snapd connections" << snap << request->errorString();
        return QVariantList();
    }
    QVariantList result;
    for (const QString &key : keys) {
        bool declared = false;
        bool connected = false;
        for (int i = 0; i < request->plugCount(); i++) {
            QScopedPointer<QSnapdPlug> plug(request->plug(i));
            if (plug->snap() != snap || !snapInterfaces(key).contains(plug->interface()))
                continue;
            declared = true;
            connected = connected || plug->connectedSlotCount() > 0;
        }
        if (declared)
            result << permission(key, connected ? QStringLiteral("allowed") : QStringLiteral("denied"), true);
    }
    return result;
}

void AppPermissions::setSnapPermission(const QVariantMap &app, const QString &key, bool allowed)
{
    const QString snap = app.value(QStringLiteral("owner")).toString();
    const QString appId = app.value(QStringLiteral("id")).toString();
    QScopedPointer<QSnapdGetConnectionsRequest> request(
        m_snapd->getConnections(QSnapdClient::SelectAll, snap, QString()));
    request->runSync();
    if (request->error() != QSnapdRequest::NoError) {
        Q_EMIT changeFailed(appId, key, request->errorString());
        return;
    }
    for (int i = 0; i < request->plugCount(); i++) {
        QScopedPointer<QSnapdPlug> plug(request->plug(i));
        if (plug->snap() != snap || !snapInterfaces(key).contains(plug->interface()))
            continue;
        // An empty slot: snapd picks the system slot of the plug's interface
        // to connect, and every connection of the plug to disconnect.
        QSnapdRequest *change = allowed
            ? static_cast<QSnapdRequest *>(m_snapd->connectInterface(snap, plug->name(), QString(), QString()))
            : static_cast<QSnapdRequest *>(m_snapd->disconnectInterface(snap, plug->name(), QString(), QString()));
        connect(change, &QSnapdRequest::complete, this, [this, change, appId, key] {
            if (change->error() != QSnapdRequest::NoError)
                Q_EMIT changeFailed(appId, key, change->errorString());
            Q_EMIT permissionsChanged(appId);
            change->deleteLater();
        });
        change->runAsync();
    }
}

// --- flatpak ---------------------------------------------------------------------

namespace {
struct FlatpakEntry {
    const char *contextKey;
    QStringList values;  // any of these grants it
};

FlatpakEntry flatpakEntry(const QString &key)
{
    if (key == QLatin1String("network"))
        return {"shared", {QStringLiteral("network")}};
    if (key == QLatin1String("microphone"))
        return {"sockets", {QStringLiteral("pulseaudio")}};
    if (key == QLatin1String("files"))
        return {"filesystems", {QStringLiteral("home"), QStringLiteral("host")}};
    if (key == QLatin1String("removable"))
        return {"filesystems", {QStringLiteral("/media"), QStringLiteral("/run/media"), QStringLiteral("host")}};
    if (key == QLatin1String("bluetooth"))
        return {"features", {QStringLiteral("bluetooth")}};
    if (key == QLatin1String("camera"))
        return {"devices", {QStringLiteral("all")}};
    return {nullptr, {}};
}
} // namespace

QVariantList AppPermissions::flatpakPermissions(const QVariantMap &app)
{
    const QString appId = app.value(QStringLiteral("owner")).toString();
    if (flatpakAppDir(appId).isEmpty())
        return QVariantList();
    QVariantList result;
    for (const QString &key : keys) {
        if (key == QLatin1String("location")) {
            // Asked through the location portal.
            const QStringList value = portalPermission(QStringLiteral("location"), QStringLiteral("location"), appId);
            const QString state = value.isEmpty() ? QStringLiteral("ask")
                                : value.first() == QLatin1String("NONE") ? QStringLiteral("denied")
                                                                         : QStringLiteral("allowed");
            result << permission(key, state, true);
            continue;
        }
        const FlatpakEntry entry = flatpakEntry(key);
        if (!entry.contextKey)
            continue;
        const QStringList context = flatpakContext(appId, entry.contextKey);
        bool has = false;
        for (const QString &v : entry.values)
            has = has || context.contains(v);
        if (key == QLatin1String("camera") && !has) {
            // Without device access, the camera portal asks.
            const QStringList value = portalPermission(QStringLiteral("devices"), QStringLiteral("camera"), appId);
            const QString state = value.isEmpty() ? QStringLiteral("ask")
                                : value.first() == QLatin1String("yes") ? QStringLiteral("allowed")
                                                                        : QStringLiteral("denied");
            result << permission(key, state, true);
            continue;
        }
        result << permission(key, has ? QStringLiteral("allowed") : QStringLiteral("denied"), true);
    }
    return result;
}

void AppPermissions::setFlatpakPermission(const QVariantMap &app, const QString &key, bool allowed)
{
    const QString appId = app.value(QStringLiteral("owner")).toString();
    const QString id = app.value(QStringLiteral("id")).toString();
    bool ok = true;
    if (key == QLatin1String("location")) {
        ok = setPortalPermission(QStringLiteral("location"), QStringLiteral("location"), appId,
                                 {allowed ? QStringLiteral("EXACT") : QStringLiteral("NONE"), QStringLiteral("0")});
    } else if (key == QLatin1String("camera")
               && !flatpakContext(appId, "devices").contains(QStringLiteral("all"))) {
        ok = setPortalPermission(QStringLiteral("devices"), QStringLiteral("camera"), appId,
                                 {allowed ? QStringLiteral("yes") : QStringLiteral("no")});
    } else {
        const FlatpakEntry entry = flatpakEntry(key);
        if (!entry.contextKey)
            return;
        if (allowed) {
            ok = setFlatpakOverride(appId, entry.contextKey, entry.values.first(), true);
        } else {
            // Take away every value that grants it.
            for (const QString &v : entry.values)
                ok = setFlatpakOverride(appId, entry.contextKey, v, false) && ok;
        }
    }
    if (!ok)
        Q_EMIT changeFailed(id, key, QString());
    Q_EMIT permissionsChanged(id);
}

// --- background --------------------------------------------------------------------

bool AppPermissions::backgroundAllowed(const QString &appId) const
{
    GSettings *settings = lifecycleSettings();
    if (!settings)
        return false;
    gchar **ids = g_settings_get_strv(settings, lifecycleKey);
    const QByteArray shortId = shortAppId(appById(appId)).toUtf8();
    const bool exempt = g_strv_contains(ids, shortId.constData());
    g_strfreev(ids);
    g_object_unref(settings);
    return exempt;
}

void AppPermissions::setBackgroundAllowed(const QString &appId, bool allowed)
{
    GSettings *settings = lifecycleSettings();
    if (!settings)
        return;
    gchar **ids = g_settings_get_strv(settings, lifecycleKey);
    const QString shortId = shortAppId(appById(appId));
    QStringList list;
    for (gchar **id = ids; id && *id; id++)
        if (QString::fromUtf8(*id) != shortId)
            list << QString::fromUtf8(*id);
    g_strfreev(ids);
    if (allowed)
        list << shortId;
    QList<QByteArray> utf8;
    QVector<const gchar *> values;
    for (const QString &id : list)
        utf8 << id.toUtf8();
    for (const QByteArray &id : utf8)
        values << id.constData();
    values << nullptr;
    g_settings_set_strv(settings, lifecycleKey, values.constData());
    g_settings_sync();
    g_object_unref(settings);
    Q_EMIT permissionsChanged(appId);
}

// --- everything an app asks for ------------------------------------------------

namespace {
QVariantMap requestedEntry(const QString &kind, const QString &name, const QString &state, bool changeable,
                           const QString &detail = QString())
{
    return QVariantMap{{QStringLiteral("kind"), kind}, {QStringLiteral("name"), name},
                       {QStringLiteral("state"), state}, {QStringLiteral("changeable"), changeable},
                       {QStringLiteral("detail"), detail}};
}
} // namespace

QVariantList AppPermissions::requested(const QString &appId)
{
    const QVariantMap app = appById(appId);
    const QString kind = app.value(QStringLiteral("kind")).toString();
    QVariantList result;

    if (kind == QLatin1String("click")) {
        const QString package = app.value(QStringLiteral("owner")).toString();
        const QJsonObject policy = clickAppArmor(appId, package, app.value(QStringLiteral("appName")).toString());
        if (policy.value(QStringLiteral("template")).toString() == QLatin1String("unconfined")) {
            result << requestedEntry(QStringLiteral("unconfined"), QString(), QStringLiteral("granted"), false);
            return result;
        }
        // The trust store answers for the groups it asks about.
        QHash<QString, QString> asked;
        for (const QVariant &p : clickPermissions(app)) {
            const QVariantMap perm = p.toMap();
            asked.insert(perm.value(QStringLiteral("key")).toString(), perm.value(QStringLiteral("state")).toString());
        }
        for (const QJsonValue &group : policy.value(QStringLiteral("policy_groups")).toArray()) {
            const QString name = group.toString();
            if (name.isEmpty())
                continue;
            QString state = QStringLiteral("granted");
            bool changeable = false;
            if ((name == QLatin1String("camera") || name == QLatin1String("microphone")
                 || name == QLatin1String("location")) && asked.contains(name)) {
                state = asked.value(name);
                changeable = true;
            }
            result << requestedEntry(QStringLiteral("group"), name, state, changeable);
        }
        for (const char *key : {"read_path", "write_path"}) {
            for (const QJsonValue &path : policy.value(QLatin1String(key)).toArray())
                result << requestedEntry(QLatin1String(key) == QLatin1String("read_path") ? QStringLiteral("path-read")
                                                                                       : QStringLiteral("path-write"),
                                         path.toString(), QStringLiteral("granted"), false);
        }
        return result;
    }

    if (kind == QLatin1String("snap")) {
        const QString snap = app.value(QStringLiteral("owner")).toString();
        QScopedPointer<QSnapdGetConnectionsRequest> request(
            m_snapd->getConnections(QSnapdClient::SelectAll, snap, QString()));
        request->runSync();
        if (request->error() != QSnapdRequest::NoError) {
            qWarning() << "snapd connections" << snap << request->errorString();
            return result;
        }
        for (int i = 0; i < request->plugCount(); i++) {
            QScopedPointer<QSnapdPlug> plug(request->plug(i));
            if (plug->snap() != snap)
                continue;
            const bool connected = plug->connectedSlotCount() > 0;
            // The plug's name when it is not the interface's.
            const QString detail = plug->name() != plug->interface() ? plug->name() : QString();
            QVariantMap entry = requestedEntry(QStringLiteral("plug"), plug->interface(),
                                               connected ? QStringLiteral("granted") : QStringLiteral("not-granted"),
                                               true, detail);
            entry[QStringLiteral("plug")] = plug->name();
            result << entry;
        }
        return result;
    }

    if (kind == QLatin1String("appimage") || kind == QLatin1String("desktop")) {
        // Not confined: it can use everything the user can.
        result << requestedEntry(QStringLiteral("unconfined"), QString(), QStringLiteral("granted"), false);
        return result;
    }

    if (kind == QLatin1String("flatpak")) {
        const QString flatpakId = app.value(QStringLiteral("owner")).toString();
        if (flatpakAppDir(flatpakId).isEmpty())
            return result;
        for (const char *key : {"shared", "sockets", "devices", "features", "filesystems"}) {
            for (const QString &value : flatpakContext(flatpakId, key))
                result << requestedEntry(QStringLiteral("flatpak"), QLatin1String(key) + QLatin1Char(':') + value,
                                         QStringLiteral("granted"), false);
        }
        return result;
    }
    return result;
}

void AppPermissions::setPlugConnected(const QString &appId, const QString &plugName, bool connected)
{
    const QVariantMap app = appById(appId);
    if (app.value(QStringLiteral("kind")).toString() != QLatin1String("snap"))
        return;
    const QString snap = app.value(QStringLiteral("owner")).toString();
    // An empty slot: snapd picks the system slot of the plug's interface to
    // connect, and every connection of the plug to disconnect.
    QSnapdRequest *change = connected
        ? static_cast<QSnapdRequest *>(m_snapd->connectInterface(snap, plugName, QString(), QString()))
        : static_cast<QSnapdRequest *>(m_snapd->disconnectInterface(snap, plugName, QString(), QString()));
    connect(change, &QSnapdRequest::complete, this, [this, change, appId, plugName] {
        if (change->error() != QSnapdRequest::NoError)
            Q_EMIT changeFailed(appId, plugName, change->errorString());
        Q_EMIT permissionsChanged(appId);
        change->deleteLater();
    });
    change->runAsync();
}

// --- notifications -----------------------------------------------------------------

namespace {
const char notificationSchema[] = "com.lomiri.notifications.settings";

// The settings lomiri-push-service reads for a click app (package and app
// name: /com/lomiri/NotificationSettings/<package>/<app>/), and Lomiri's
// notification server for the apps that notify it directly: snaps, Flatpak
// apps, AppImages and desktop apps under .../dpkg/<snap name, Flatpak id or
// desktop file id>/, as System Settings keeps apps that are not clicks.
GSettings *notificationSettings(const QVariantMap &app)
{
    const QString kind = app.value(QStringLiteral("kind")).toString();
    const QString owner = app.value(QStringLiteral("owner")).toString();
    if (kind.isEmpty() || owner.isEmpty() || owner.contains(QLatin1Char('/')))
        return nullptr;
    GSettingsSchemaSource *source = g_settings_schema_source_get_default();
    GSettingsSchema *schema = source ? g_settings_schema_source_lookup(source, notificationSchema, TRUE) : nullptr;
    if (!schema)
        return nullptr;
    g_settings_schema_unref(schema);
    const QByteArray path = (kind == QLatin1String("click")
                                 ? QStringLiteral("/com/lomiri/NotificationSettings/%1/%2/")
                                       .arg(owner, app.value(QStringLiteral("appName")).toString())
                                 : QStringLiteral("/com/lomiri/NotificationSettings/dpkg/%1/").arg(owner))
                                .toUtf8();
    return g_settings_new_with_path(notificationSchema, path.constData());
}

const char *notificationKey(const QString &key)
{
    if (key == QLatin1String("enabled"))
        return "enable-notifications";
    if (key == QLatin1String("sounds"))
        return "use-sounds-notifications";
    if (key == QLatin1String("vibrations"))
        return "use-vibrations-notifications";
    if (key == QLatin1String("bubbles"))
        return "use-bubbles-notifications";
    if (key == QLatin1String("list"))
        return "use-list-notifications";
    return nullptr;
}
} // namespace

QVariantMap AppPermissions::notifications(const QString &appId) const
{
    QVariantMap result{{QStringLiteral("supported"), false}};
    GSettings *settings = notificationSettings(appById(appId));
    if (!settings)
        return result;
    result[QStringLiteral("supported")] = true;
    for (const char *key : {"enabled", "sounds", "vibrations", "bubbles", "list"})
        result[QLatin1String(key)] = bool(g_settings_get_boolean(settings, notificationKey(QLatin1String(key))));
    g_object_unref(settings);
    return result;
}

void AppPermissions::setNotification(const QString &appId, const QString &key, bool on)
{
    const char *gkey = notificationKey(key);
    GSettings *settings = gkey ? notificationSettings(appById(appId)) : nullptr;
    if (!settings)
        return;
    g_settings_set_boolean(settings, gkey, on);
    // As System Settings' Notifications page: an app that may notify in no
    // way does not notify at all; a way turned on lets it notify again.
    if (key != QLatin1String("enabled")) {
        const bool any = g_settings_get_boolean(settings, "use-sounds-notifications")
                         || g_settings_get_boolean(settings, "use-vibrations-notifications")
                         || g_settings_get_boolean(settings, "use-bubbles-notifications")
                         || g_settings_get_boolean(settings, "use-list-notifications");
        if (!any)
            g_settings_set_boolean(settings, "enable-notifications", FALSE);
        else if (on)
            g_settings_set_boolean(settings, "enable-notifications", TRUE);
    }
    g_settings_sync();
    g_object_unref(settings);
    Q_EMIT notificationsChanged(appId);
}
