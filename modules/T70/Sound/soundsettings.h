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

#ifndef T70_SOUNDSETTINGS_H
#define T70_SOUNDSETTINGS_H

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QVariantList>

struct pa_context;
struct pa_glib_mainloop;
struct pa_sink_info;
struct pa_server_info;
struct pa_ext_stream_restore_info;

/* PulseAudio for Settings > Sound details: where media plays (a sink, or
 * one port of a sink, as the sound menu offers them) and the volume of each
 * stream role, kept by module-stream-restore as
 * "sink-input-by-media-role:<role>" (the entries the sound menu changes
 * too), in Android's 15 steps. */
class SoundSettings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    // [{ id, label }], in PulseAudio's order.
    Q_PROPERTY(QVariantList outputs READ outputs NOTIFY outputsChanged)
    Q_PROPERTY(QString activeOutput READ activeOutput NOTIFY outputsChanged)
    Q_PROPERTY(int steps READ steps CONSTANT)

public:
    explicit SoundSettings(QObject *parent = nullptr);
    ~SoundSettings() override;

    bool ready() const { return m_ready; }
    QVariantList outputs() const { return m_outputs; }
    QString activeOutput() const { return m_activeOutput; }
    int steps() const { return 15; }

    // Makes the output's sink the default (streams follow it) and, for a
    // port, that port the sink's active one.
    Q_INVOKABLE void selectOutput(const QString &id);
    // The role's volume as a step from 0 to steps(), or -1 if unknown.
    Q_INVOKABLE int roleVolume(const QString &role) const;
    Q_INVOKABLE void setRoleVolume(const QString &role, int step);

Q_SIGNALS:
    void readyChanged();
    void outputsChanged();
    void roleVolumesChanged();

private:
    void connectToServer();
    void scheduleReconnect();
    void refreshOutputs();
    void refreshRoleVolumes();

    static void contextStateCallback(pa_context *c, void *userdata);
    static void subscribeCallback(pa_context *c, int type, unsigned int index, void *userdata);
    static void serverInfoCallback(pa_context *c, const pa_server_info *info, void *userdata);
    static void sinkInfoCallback(pa_context *c, const pa_sink_info *sink, int eol, void *userdata);
    static void restoreReadCallback(pa_context *c, const pa_ext_stream_restore_info *info, int eol, void *userdata);
    static void restoreChangedCallback(pa_context *c, void *userdata);

    pa_glib_mainloop *m_mainloop = nullptr;
    pa_context *m_context = nullptr;
    bool m_ready = false;

    QVariantList m_outputs;
    QString m_activeOutput;
    QVariantList m_scanOutputs;
    QString m_scanActiveOutput;
    QString m_scanDefaultSink;

    // role -> step
    QHash<QString, int> m_roleSteps;
    QHash<QString, int> m_scanRoleSteps;
};

#endif
