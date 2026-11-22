#pragma once

#include <QObject>
#include <QString>
#include <cstdint>

struct wl_display;
struct wl_registry;
struct ext_idle_notification_v1;

// Reports whether the user is actively using the computer (typing, using the
// mouse), so a second is counted only while they really are.
//
// Preferred source: the Wayland compositor's ext_idle_notify_v1 protocol,
// which tracks real keyboard/mouse input — the user cannot fake activity by
// leaving a program running, and idle inhibitors (e.g. video players) do not
// hide inactivity.
// Fallback source: logind (org.freedesktop.login1, system bus), which works
// on X11 but cannot see input on Wayland.
// If neither is reachable, Curfew counts every second the app is open and
// reports available() == false.
class IdleSource : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)

public:
    // Seconds without keyboard/mouse input before the compositor reports the
    // user as idle. Tweak here if you want the cutoff sooner or later.
    static constexpr uint32_t kIdleTimeoutMs = 3000;

    explicit IdleSource(QObject *parent = nullptr);
    ~IdleSource() override;

    bool available() const { return m_waylandOk || m_logindOk; }

    // True while the user is active (input within the idle window).
    // Always true when no source is available.
    bool isActive() const;

    uint32_t idleTimeoutMs() const { return kIdleTimeoutMs; }

    // Deliver pending compositor input events. Call once per tick, before
    // reading isActive().
    void poll();

    // Wayland event callbacks (plain C signatures; owner travels in `data`).
    // Public because they are the C entry points stored by the Wayland library.
    static void wlGlobal(void *data, struct wl_registry *registry, uint32_t name,
                         const char *interface, uint32_t version);
    static void wlGlobalRemoved(void *data, struct wl_registry *registry, uint32_t name);
    static void wlIdled(void *data, struct ext_idle_notification_v1 *notification);
    static void wlResumed(void *data, struct ext_idle_notification_v1 *notification);

signals:
    void availableChanged();

private:
    void tryLogind();
    void dropWayland();

    // Wayland source (ext_idle_notify_v1).
    struct wl_display *m_display = nullptr;
    void *m_manager = nullptr;
    void *m_seat = nullptr;
    void *m_notification = nullptr;
    bool m_waylandOk = false;
    bool m_idle = false; // protocol: starts not-idle; the compositor flips it

    // logind fallback source.
    QString m_sessionPath;
    bool m_logindOk = false;
};
