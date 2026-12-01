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

#ifndef EXTRAS_APPPERMISSIONS_H
#define EXTRAS_APPPERMISSIONS_H

#include <QObject>
#include <QVariantList>
#include <QVariantMap>

class QSnapdClient;

/* The permissions of the installed apps, as Android's permission manager
 * shows them, over the three kinds of apps Ubuntu Touch runs and the place
 * each keeps them:
 *
 *  - click apps: camera, microphone and location through the trust store
 *    (CameraService, PulseAudio, LomiriLocationService: the user answers
 *    when the app first asks, and can change it); the rest is the AppArmor
 *    policy groups in the app's manifest, fixed when it was installed.
 *  - snaps: the interfaces their plugs connect (camera, audio-record,
 *    location-observe, home, removable-media, network, bluez, ...),
 *    connected and disconnected through snapd.
 *  - Flatpak apps: the [Context] permissions in their metadata, changed by
 *    the user's override file, and the portal permission store for camera
 *    and location (asked when the app first uses them).
 *
 * Running in the background (not suspended when not in front) is Lomiri's
 * lifecycle exemption, for every kind. */
class AppPermissions : public QObject
{
    Q_OBJECT
    // [{ id, name, icon, kind: "click" | "snap" | "flatpak" }], by name.
    Q_PROPERTY(QVariantList apps READ apps NOTIFY appsChanged)
    // Whether the app list is being read (on a worker thread).
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    // The permission keys, in the order to show them.
    Q_PROPERTY(QStringList permissionKeys READ permissionKeys CONSTANT)

public:
    explicit AppPermissions(QObject *parent = nullptr);
    ~AppPermissions() override;

    QVariantList apps() const { return m_apps; }
    bool loading() const { return m_loading; }
    QStringList permissionKeys() const;

    Q_INVOKABLE void refresh();
    // [{ key, state, changeable }] for the app. state is one of
    //   "allowed", "denied"      changeable
    //   "ask"                    not answered yet; asked on first use
    //   "always", "never"        fixed when the app was installed
    // Keys the app has no use for are left out.
    // The app list's id for an app id from elsewhere (Lomiri: pkg_app,
    // a desktop file id, a snap name), or empty.
    Q_INVOKABLE QString findApp(const QString &appId) const;
    Q_INVOKABLE QVariantList permissions(const QString &appId);
    // Apps using a permission: [{ id, name, icon, kind, state, changeable }].
    Q_INVOKABLE QVariantList appsWithPermission(const QString &key);
    Q_INVOKABLE void setPermission(const QString &appId, const QString &key, bool allowed);

    Q_INVOKABLE bool backgroundAllowed(const QString &appId) const;
    Q_INVOKABLE void setBackgroundAllowed(const QString &appId, bool allowed);

    // Everything the app asks for, as installed: a click app's AppArmor
    // policy groups (and extra paths), a snap's plugs, a Flatpak app's
    // sandbox permissions. [{ kind: "group" | "path-read" | "path-write" |
    // "plug" | "flatpak", name, detail, state: "granted" | "not-granted" |
    // the permissions() states, changeable }]; for a click app that is not
    // confined, one entry of kind "unconfined".
    Q_INVOKABLE QVariantList requested(const QString &appId);
    // Connects or disconnects one of a snap's plugs.
    Q_INVOKABLE void setPlugConnected(const QString &appId, const QString &plug, bool connected);

    // The app's notification settings, which Lomiri's notification service
    // (lomiri-push-service: notifications posted through it, as click apps
    // do) follows: { supported, enabled, sounds, vibrations, bubbles, list }.
    Q_INVOKABLE QVariantMap notifications(const QString &appId) const;
    // key: "enabled", "sounds", "vibrations", "bubbles" or "list".
    Q_INVOKABLE void setNotification(const QString &appId, const QString &key, bool on);

Q_SIGNALS:
    void appsChanged();
    void loadingChanged();
    void permissionsChanged(const QString &appId);
    void notificationsChanged(const QString &appId);
    // A change that needs snapd or the portal failed (or was cancelled at
    // the password prompt).
    void changeFailed(const QString &appId, const QString &key, const QString &message);

private:
    QVariantMap appById(const QString &appId) const;

    QVariantList clickPermissions(const QVariantMap &app);
    QVariantList snapPermissions(const QVariantMap &app);
    QVariantList flatpakPermissions(const QVariantMap &app);

    void setClickPermission(const QVariantMap &app, const QString &key, bool allowed);
    void setSnapPermission(const QVariantMap &app, const QString &key, bool allowed);
    void setFlatpakPermission(const QVariantMap &app, const QString &key, bool allowed);

    QVariantList m_apps;
    bool m_loading = false;
    bool m_refreshAgain = false;
    QSnapdClient *m_snapd = nullptr;
};

#endif
