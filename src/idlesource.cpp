#include "idlesource.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QDebug>
#include <QStringList>
#include <QVariant>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <poll.h>

#include "wlclient/ext_idle_notify_gen.h"
#include "wlclient/wayland-client.h"

namespace {

// TEMP-DEBUG: file-based logging (immune to stderr buffering / Qt handlers).
void dbg(const char *line) {
    FILE *f = std::fopen("/tmp/opencode/curfew_idle.log", "a");
    if (!f)
        return;
    std::fprintf(f, "%s\n", line);
    std::fclose(f);
}

// How long (in milliseconds) without keyboard/mouse input before the compositor
// reports the user as idle. Zero means "as soon as input stops" (the protocol
// explicitly allows a zero timeout), so no extra time is counted after you
// stop using the computer.
constexpr uint32_t kIdleTimeoutMs = 0;

// Candidate paths for the caller's own logind session. logind exposes a
// symbolic "self" path plus numeric auto_/_<id> paths; try each so this works
// across systemd versions.
QStringList sessionCandidates() {
    QStringList paths;
    paths << "/org/freedesktop/login1/session/self";
    const QString id = qEnvironmentVariable("XDG_SESSION_ID");
    if (!id.isEmpty()) {
        paths << "/org/freedesktop/login1/session/auto_" + id;
        paths << "/org/freedesktop/login1/session/_" + id;
    }
    return paths;
}

// Reads the read-only IdleHint boolean via org.freedesktop.DBus.Properties.Get.
// Returns the idle state and sets ok when the call answered.
bool readIdleHint(const QString &path, bool *ok) {
    QDBusMessage call = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.login1"), path,
        QStringLiteral("org.freedesktop.DBus.Properties"), QStringLiteral("Get"));
    call << QStringLiteral("org.freedesktop.login1.Session") << QStringLiteral("IdleHint");
    const QDBusMessage reply = QDBusConnection::systemBus().call(call, QDBus::Block, 200);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        *ok = false;
        return false;
    }
    const QVariant value = reply.arguments().first();
    *ok = true;
    if (value.canConvert<QDBusVariant>())
        return value.value<QDBusVariant>().variant().toBool();
    return value.toBool();
}

}

// Wayland event callbacks. They are plain C functions; the owning IdleSource
// travels in the `data` argument.
void IdleSource::wlGlobal(void *data, struct wl_registry *registry, uint32_t name,
                          const char *interface, uint32_t version) {
    auto *self = static_cast<IdleSource *>(data);
    if (std::strcmp(interface, "ext_idle_notifier_v1") == 0) {
        self->m_manager = wl_registry_bind(registry, name,
                                           &ext_idle_notifier_v1_interface, version);
    } else if (std::strcmp(interface, "wl_seat") == 0 && self->m_seat == nullptr) {
        self->m_seat = wl_registry_bind(registry, name, &wl_seat_interface, version);
    }
}

void IdleSource::wlGlobalRemoved(void *data, struct wl_registry *registry, uint32_t name) {
    Q_UNUSED(data)
    Q_UNUSED(registry)
    Q_UNUSED(name)
}

void IdleSource::wlIdled(void *data, struct ext_idle_notification_v1 *notification) {
    Q_UNUSED(notification)
    // TEMP-DEBUG
    dbg("event: IDLED");
    static_cast<IdleSource *>(data)->m_idle = true;
}

void IdleSource::wlResumed(void *data, struct ext_idle_notification_v1 *notification) {
    Q_UNUSED(notification)
    // TEMP-DEBUG
    dbg("event: RESUMED");
    static_cast<IdleSource *>(data)->m_idle = false;
}

// Listener arrays hold only function pointers. The Wayland library keeps a
// pointer to the array (it does not copy it), so these must outlive every
// proxy that uses them: static storage, not a stack local.
const struct wl_registry_listener kRegistryListener = {
    &IdleSource::wlGlobal, &IdleSource::wlGlobalRemoved};
const struct ext_idle_notification_v1_listener kNotificationListener = {
    &IdleSource::wlIdled, &IdleSource::wlResumed};

IdleSource::IdleSource(QObject *parent) : QObject(parent) {
    // Preferred: the compositor's own account of keyboard/mouse activity.
    m_display = wl_display_connect(nullptr);
    if (m_display) {
        struct wl_registry *registry = wl_display_get_registry(m_display);
        wl_registry_add_listener(registry, &kRegistryListener, this);
        wl_display_roundtrip(m_display);

        if (m_manager && m_seat) {
            auto *manager = static_cast<struct ext_idle_notifier_v1 *>(m_manager);
            auto *seat = static_cast<struct wl_seat *>(m_seat);
            if (ext_idle_notifier_v1_get_version(manager) >= 2)
                // Input-only source: keyboard and mouse, ignoring idle inhibitors.
                m_notification =
                    ext_idle_notifier_v1_get_input_idle_notification(manager, kIdleTimeoutMs, seat);
            else
                m_notification =
                    ext_idle_notifier_v1_get_idle_notification(manager, kIdleTimeoutMs, seat);

            if (m_notification) {
                auto *notification =
                    static_cast<struct ext_idle_notification_v1 *>(m_notification);
                ext_idle_notification_v1_add_listener(notification, &kNotificationListener, this);
                wl_display_roundtrip(m_display);
                m_waylandOk = true;
            }
        }
    }

    if (!m_waylandOk) {
        // No usable compositor source: disconnect (if anything connected) and
        // fall back to logind.
        dropWayland();
    }
    // TEMP-DEBUG
    if (m_waylandOk)
        dbg("setup: wayland OK");
    else
        dbg(m_logindOk ? "setup: wayland FAILED, using logind"
                       : "setup: NO SOURCE");
}

IdleSource::~IdleSource() {
    if (m_display)
        wl_display_disconnect(m_display);
}

bool IdleSource::isActive() const {
    if (m_waylandOk)
        return !m_idle;
    if (!m_logindOk)
        return true; // no source: count rather than silently drop time
    bool ok = false;
    const bool idle = readIdleHint(m_sessionPath, &ok);
    if (!ok)
        return true; // read failed: count it rather than silently drop time
    return !idle;
}

void IdleSource::poll() {
    if (!m_display)
        return;

    // Standard non-blocking Wayland step: read whatever the compositor has
    // sent, then deliver it to the idle/resumed callbacks above.
    struct pollfd pfd = { wl_display_get_fd(m_display), POLLIN, 0 };
    if (wl_display_prepare_read(m_display) != 0) {
        // Reading is not possible right now (events already queued).
        wl_display_cancel_read(m_display);
        wl_display_dispatch_pending(m_display);
    } else {
        ::poll(&pfd, 1, 0); // 0 ms timeout: only pick up what is already waiting
        wl_display_read_events(m_display);
        wl_display_dispatch_pending(m_display);
    }

    if (wl_display_get_error(m_display) != 0)
        dropWayland(); // connection lost (compositor restarted, etc.)

    // TEMP-DEBUG
    if (m_waylandOk)
        dbg(m_idle ? "tick: idle (not counting)" : "tick: ACTIVE (counting)");
}

void IdleSource::tryLogind() {
    for (const QString &path : sessionCandidates()) {
        bool ok = false;
        readIdleHint(path, &ok);
        if (ok) {
            m_sessionPath = path;
            m_logindOk = true;
            return;
        }
    }
}

void IdleSource::dropWayland() {
    if (m_display) {
        wl_display_disconnect(m_display);
        m_display = nullptr;
    }
    m_manager = nullptr;
    m_seat = nullptr;
    m_notification = nullptr;
    m_waylandOk = false;
    tryLogind();
    emit availableChanged(); // the UI warning text depends on this
}
