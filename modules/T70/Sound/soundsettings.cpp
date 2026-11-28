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

#include "soundsettings.h"

#include <QTimer>
#include <QVariantMap>
#include <cmath>
#include <cstring>

#include <pulse/context.h>
#include <pulse/ext-stream-restore.h>
#include <pulse/glib-mainloop.h>
#include <pulse/introspect.h>
#include <pulse/subscribe.h>
#include <pulse/volume.h>

namespace {

const char rolePrefix[] = "sink-input-by-media-role:";

struct RestoreEntry {
    pa_channel_map map;
    bool mute;
    QByteArray device;
};

// Entries as read last, kept to write a role's volume back with the same
// channel map, mute and device.
QHash<QString, RestoreEntry> &restoreEntries()
{
    static QHash<QString, RestoreEntry> entries;
    return entries;
}

void unrefOperation(pa_operation *o)
{
    if (o)
        pa_operation_unref(o);
}

// What a port is, for the page to name it in the user's language: the droid
// HAL's port names are not meant for people.
QString portKind(const pa_sink_port_info *port, bool droid)
{
    const QString name = QString::fromUtf8(port->name);
    if (droid) {
        if (name.contains(QLatin1String("usb")))
            return name.contains(QLatin1String("headset")) ? QStringLiteral("usb-headphones")
                                                         : QStringLiteral("usb-speaker");
        if (name.contains(QLatin1String("headset")) || name.contains(QLatin1String("headphone")))
            return QStringLiteral("headphones");
        if (name.contains(QLatin1String("speaker")))
            return QStringLiteral("speaker");
    }
    return QStringLiteral("device");
}

} // namespace

SoundSettings::SoundSettings(QObject *parent)
    : QObject(parent)
{
    m_mainloop = pa_glib_mainloop_new(nullptr);
    connectToServer();
}

SoundSettings::~SoundSettings()
{
    if (m_context) {
        pa_context_set_state_callback(m_context, nullptr, nullptr);
        pa_context_set_subscribe_callback(m_context, nullptr, nullptr);
        pa_ext_stream_restore_set_subscribe_cb(m_context, nullptr, nullptr);
        pa_context_disconnect(m_context);
        pa_context_unref(m_context);
    }
    if (m_mainloop)
        pa_glib_mainloop_free(m_mainloop);
}

void SoundSettings::connectToServer()
{
    pa_proplist *props = pa_proplist_new();
    pa_proplist_sets(props, PA_PROP_APPLICATION_NAME, "System Settings");
    pa_proplist_sets(props, PA_PROP_APPLICATION_ID, "lomiri-system-settings");
    m_context = pa_context_new_with_proplist(pa_glib_mainloop_get_api(m_mainloop),
                                             "Sound details", props);
    pa_proplist_free(props);
    pa_context_set_state_callback(m_context, contextStateCallback, this);
    if (pa_context_connect(m_context, nullptr, PA_CONTEXT_NOFAIL, nullptr) < 0)
        scheduleReconnect();
}

void SoundSettings::scheduleReconnect()
{
    if (m_context) {
        pa_context_set_state_callback(m_context, nullptr, nullptr);
        pa_context_unref(m_context);
        m_context = nullptr;
    }
    if (m_ready) {
        m_ready = false;
        Q_EMIT readyChanged();
    }
    QTimer::singleShot(2000, this, [this] { connectToServer(); });
}

void SoundSettings::contextStateCallback(pa_context *c, void *userdata)
{
    auto self = static_cast<SoundSettings *>(userdata);
    switch (pa_context_get_state(c)) {
    case PA_CONTEXT_READY:
        pa_context_set_subscribe_callback(c, reinterpret_cast<pa_context_subscribe_cb_t>(subscribeCallback), self);
        unrefOperation(pa_context_subscribe(
            c, pa_subscription_mask_t(PA_SUBSCRIPTION_MASK_SINK | PA_SUBSCRIPTION_MASK_SERVER
                                      | PA_SUBSCRIPTION_MASK_CARD), nullptr, nullptr));
        pa_ext_stream_restore_set_subscribe_cb(c, restoreChangedCallback, self);
        unrefOperation(pa_ext_stream_restore_subscribe(c, 1, nullptr, nullptr));
        self->m_ready = true;
        Q_EMIT self->readyChanged();
        self->refreshOutputs();
        self->refreshRoleVolumes();
        break;
    case PA_CONTEXT_FAILED:
    case PA_CONTEXT_TERMINATED:
        self->scheduleReconnect();
        break;
    default:
        break;
    }
}

void SoundSettings::subscribeCallback(pa_context *, int type, unsigned int, void *userdata)
{
    const int facility = type & PA_SUBSCRIPTION_EVENT_FACILITY_MASK;
    if (facility == PA_SUBSCRIPTION_EVENT_SINK || facility == PA_SUBSCRIPTION_EVENT_SERVER
        || facility == PA_SUBSCRIPTION_EVENT_CARD)
        static_cast<SoundSettings *>(userdata)->refreshOutputs();
}

void SoundSettings::refreshOutputs()
{
    if (!m_context || !m_ready)
        return;
    m_scanOutputs.clear();
    m_scanActiveOutput.clear();
    unrefOperation(pa_context_get_server_info(m_context, serverInfoCallback, this));
}

void SoundSettings::serverInfoCallback(pa_context *c, const pa_server_info *info, void *userdata)
{
    auto self = static_cast<SoundSettings *>(userdata);
    self->m_scanDefaultSink = QString::fromUtf8(info && info->default_sink_name ? info->default_sink_name : "");
    unrefOperation(pa_context_get_sink_info_list(c, sinkInfoCallback, self));
}

void SoundSettings::sinkInfoCallback(pa_context *, const pa_sink_info *sink, int eol, void *userdata)
{
    auto self = static_cast<SoundSettings *>(userdata);
    if (eol != 0) {
        if (self->m_scanOutputs != self->m_outputs || self->m_scanActiveOutput != self->m_activeOutput) {
            self->m_outputs = self->m_scanOutputs;
            self->m_activeOutput = self->m_scanActiveOutput;
            Q_EMIT self->outputsChanged();
        }
        return;
    }
    if (!sink)
        return;

    const char *deviceClass = pa_proplist_gets(sink->proplist, "device.class");
    if (deviceClass && (!strcmp(deviceClass, "abstract") || !strcmp(deviceClass, "filter")
                        || !strcmp(deviceClass, "monitor")))
        return;

    // The droid HAL's sink lists every device of the audio policy as a
    // port; only the ones it reports connected (speaker, wired, USB) are
    // outputs, not Bluetooth SCO, FM or docks, nor the parking port or the
    // combined ones for ringtones.
    const bool droid = sink->driver && strstr(sink->driver, "droid");
    const QString sinkName = QString::fromUtf8(sink->name);
    const bool isDefault = (sinkName == self->m_scanDefaultSink);
    const QString activePort = sink->active_port ? QString::fromUtf8(sink->active_port->name) : QString();
    const QString description = QString::fromUtf8(sink->description ? sink->description : sink->name);

    QVariantList ports;
    QStringList portNames;
    for (uint32_t n = 0; n < sink->n_ports; n++) {
        const pa_sink_port_info *port = sink->ports[n];
        if (port->available == PA_PORT_AVAILABLE_NO || strstr(port->name, "parking") || strchr(port->name, '+'))
            continue;
        if (droid && port->available != PA_PORT_AVAILABLE_YES)
            continue;
        QVariantMap output;
        output[QStringLiteral("id")] = sinkName + QLatin1Char('\t') + QString::fromUtf8(port->name);
        output[QStringLiteral("kind")] = portKind(port, droid);
        output[QStringLiteral("description")] = QString::fromUtf8(port->description ? port->description : port->name);
        ports << output;
        portNames << QString::fromUtf8(port->name);
    }

    if (!droid && ports.size() <= 1) {
        // One output for the whole sink (a Bluetooth or USB device), named
        // after the device.
        QVariantMap output;
        output[QStringLiteral("id")] = ports.size() == 1 ? ports[0].toMap()[QStringLiteral("id")].toString() : sinkName;
        output[QStringLiteral("kind")] = QStringLiteral("device");
        output[QStringLiteral("description")] = description;
        self->m_scanOutputs << output;
        if (isDefault)
            self->m_scanActiveOutput = output[QStringLiteral("id")].toString();
        return;
    }
    for (int n = 0; n < ports.size(); n++) {
        self->m_scanOutputs << ports[n];
        if (isDefault && portNames[n] == activePort)
            self->m_scanActiveOutput = ports[n].toMap()[QStringLiteral("id")].toString();
    }
}

void SoundSettings::selectOutput(const QString &id)
{
    if (!m_context || !m_ready || id.isEmpty())
        return;
    const QStringList parts = id.split(QLatin1Char('\t'));
    const QByteArray sink = parts[0].toUtf8();
    if (parts.size() > 1)
        unrefOperation(pa_context_set_sink_port_by_name(m_context, sink.constData(),
                                                        parts[1].toUtf8().constData(), nullptr, nullptr));
    unrefOperation(pa_context_set_default_sink(m_context, sink.constData(), nullptr, nullptr));
}

void SoundSettings::refreshRoleVolumes()
{
    if (!m_context || !m_ready)
        return;
    m_scanRoleSteps.clear();
    unrefOperation(pa_ext_stream_restore_read(m_context, restoreReadCallback, this));
}

void SoundSettings::restoreChangedCallback(pa_context *, void *userdata)
{
    static_cast<SoundSettings *>(userdata)->refreshRoleVolumes();
}

void SoundSettings::restoreReadCallback(pa_context *, const pa_ext_stream_restore_info *info, int eol, void *userdata)
{
    auto self = static_cast<SoundSettings *>(userdata);
    if (eol != 0) {
        if (self->m_scanRoleSteps != self->m_roleSteps) {
            self->m_roleSteps = self->m_scanRoleSteps;
            Q_EMIT self->roleVolumesChanged();
        }
        return;
    }
    if (!info || !info->name || strncmp(info->name, rolePrefix, sizeof(rolePrefix) - 1))
        return;
    const QString role = QString::fromUtf8(info->name + sizeof(rolePrefix) - 1);
    restoreEntries()[role] = RestoreEntry{info->channel_map, info->mute != 0, QByteArray(info->device)};
    if (info->volume.channels > 0) {
        const double fraction = double(pa_cvolume_avg(&info->volume)) / PA_VOLUME_NORM;
        self->m_scanRoleSteps[role] = qBound(0, int(std::lround(fraction * self->steps())), self->steps());
    }
}

int SoundSettings::roleVolume(const QString &role) const
{
    return m_roleSteps.value(role, -1);
}

void SoundSettings::setRoleVolume(const QString &role, int step)
{
    if (!m_context || !m_ready)
        return;
    step = qBound(0, step, steps());
    const QByteArray name = QByteArray(rolePrefix) + role.toUtf8();

    pa_ext_stream_restore_info info;
    memset(&info, 0, sizeof(info));
    info.name = name.constData();
    QByteArray device;
    auto it = restoreEntries().constFind(role);
    if (it != restoreEntries().constEnd() && pa_channel_map_valid(&it->map)) {
        info.channel_map = it->map;
        info.mute = it->mute;
        device = it->device;
    } else {
        pa_channel_map_init_mono(&info.channel_map);
    }
    info.device = device.isEmpty() ? nullptr : device.constData();
    // A step is the position of Android's volume slider, which PulseAudio's
    // volume is as a fraction of PA_VOLUME_NORM (the droid sink plays it
    // with the stock gain table).
    pa_cvolume_set(&info.volume, info.channel_map.channels,
                   pa_volume_t(std::lround(double(PA_VOLUME_NORM) * step / steps())));
    unrefOperation(pa_ext_stream_restore_write(m_context, PA_UPDATE_REPLACE, &info, 1, 1, nullptr, nullptr));
    m_roleSteps[role] = step;
    Q_EMIT roleVolumesChanged();
}
