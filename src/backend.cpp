#include "backend.h"

#include <QDate>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDir>
#include <QLocale>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

Backend::Backend(QObject *parent, const QString &configDir, const QString &stateDir,
                 IdleSource *idle, bool manageScreenLock)
    : QObject(parent),
      m_configDir(configDir.isEmpty() ? QDir::homePath() + "/.config/curfew" : configDir),
      m_stateDir(stateDir.isEmpty() ? QDir::homePath() + "/.local/state/curfew" : stateDir),
      m_idle(idle ? idle : new IdleSource(this)),
      m_manageScreenLock(manageScreenLock) {
    loadConfig();
    loadState();

    const QDate today = QDate::currentDate();
    if (m_day != today) {
        m_day = today;
        m_usedSeconds = 0;
        m_firedWarnings.clear();
        m_graceUsed = false;
        m_limitSeconds = resolveBaseSeconds(today);
        persistState();
    }
    m_locked = (m_limitSeconds - m_usedSeconds) <= 0;

    m_idleAvailable = m_idle->available();
    connect(m_idle, &IdleSource::availableChanged, this, [this] {
        m_idleAvailable = m_idle->available();
        emit idleChanged();
    });

    m_timer.setInterval(1000);
    connect(&m_timer, &QTimer::timeout, this, &Backend::tick);
    m_timer.start();

    if (m_manageScreenLock) {
        startIpcServer();
        syncScreenLock();
    }
}

void Backend::tick() {
    rolloverIfNeeded();

    m_idle->poll(); // deliver pending input events before reading the state

    // The clock stops while locked: staring at the lock screen must not drain
    // time Dad just added.
    if (!m_locked && (m_allTime || m_idle->isActive()))
        ++m_usedSeconds;

    const bool wasLocked = m_locked;
    m_locked = (m_limitSeconds - m_usedSeconds) <= 0;
    if (m_locked && !wasLocked && !m_notifiedTimeUp) {
        m_notifiedTimeUp = true;
        notify(tr("Time's up"), tr("Curfew has locked the screen. Ask Dad to add time."), true);
    }
    if (!m_locked)
        fireWarnings();
    if (m_locked != wasLocked)
        syncScreenLock();

    if (++m_sincePersist >= 15) {
        m_sincePersist = 0;
        persistState();
    }
    emit timeChanged();
}

void Backend::rolloverIfNeeded() {
    const QDate today = QDate::currentDate();
    if (m_day == today)
        return;
    m_day = today;
    m_usedSeconds = 0;
    m_firedWarnings.clear();
    m_graceUsed = false;
    m_limitSeconds = resolveBaseSeconds(today);
    m_locked = (m_limitSeconds - m_usedSeconds) <= 0;
    m_warningActive = false;
    m_warningMinutes = 0;
    m_notifiedTimeUp = false;
    m_sincePersist = 0;
    persistState();
    emit configChanged();
    syncScreenLock();
}

// Re-resolve today's limit from the (possibly just-changed) config and push the
// new numbers downstream. Called when the dad updates the schedule so the
// countdown reflects the new allowance immediately, not just after restart.
void Backend::refreshTodayLimit() {
    m_limitSeconds = resolveBaseSeconds(m_day);
    m_locked = (m_limitSeconds - m_usedSeconds) <= 0;
    m_firedWarnings.clear();
    m_warningActive = false;
    m_warningMinutes = 0;
    m_notifiedTimeUp = false;
    emit timeChanged();
    syncScreenLock();
}

int Backend::resolveBaseSeconds(const QDate &day) const {
    const int period = activePeriodIndex(day);
    if (period >= 0)
        return m_periods.at(period).toMap().value("minutes").toInt(0) * 60;
    const int weekday = day.dayOfWeek() - 1; // 0 = Monday .. 6 = Sunday
    if (weekday < 0 || weekday >= m_weekdayMinutes.size())
        return 0;
    return m_weekdayMinutes.at(weekday).toInt(0) * 60;
}

void Backend::fireWarnings() {
    const int remaining = m_limitSeconds - m_usedSeconds;
    if (remaining <= 0)
        return;
    const int remainingMinutes = remaining / 60;
    for (const int threshold : {30, 15, 2}) {
        if (threshold * 60 >= m_limitSeconds) // threshold must fit the day's limit
            continue;
        if (m_firedWarnings.contains(QString::number(threshold)))
            continue;
        if (remainingMinutes <= threshold) {
            m_firedWarnings.append(QString::number(threshold));
            m_warningMinutes = threshold;
            m_warningActive = true;
            emit warningFired(threshold);
            notify(tr("Curfew"), warningText(), false);
        }
    }
}

// Show a desktop notification in the corner of the screen through the
// freedesktop notification service (mako, swaync, dunst, ...). If there is no
// notification daemon running, this quietly does nothing.
void Backend::notify(const QString &summary, const QString &body, bool urgent) {
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    QDBusInterface iface(QStringLiteral("org.freedesktop.Notifications"),
                         QStringLiteral("/org/freedesktop/Notifications"),
                         QStringLiteral("org.freedesktop.Notifications"), bus);
    if (!iface.isValid())
        return;
    QVariantMap hints;
    hints.insert(QStringLiteral("urgency"), urgent ? 2 : 1); // 2 = critical, 1 = normal
    iface.call(QStringLiteral("Notify"), QStringLiteral("Curfew"), 0u, QString(),
               summary, body, QStringList(), hints, 8000);
}

void Backend::emitTimeChanged() {
    emit timeChanged();
}
