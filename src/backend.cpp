#include "backend.h"

#include <QDate>
#include <QDir>
#include <QLocale>
#include <QString>
#include <QVariantList>

Backend::Backend(QObject *parent, const QString &configDir, const QString &stateDir,
                 IdleSource *idle)
    : QObject(parent),
      m_configDir(configDir.isEmpty() ? QDir::homePath() + "/.config/curfew" : configDir),
      m_stateDir(stateDir.isEmpty() ? QDir::homePath() + "/.local/state/curfew" : stateDir),
      m_idle(idle ? idle : new IdleSource(this)) {
    loadConfig();
    loadState();
    m_lastCreditMs = QDateTime::currentMSecsSinceEpoch();

    const QDate today = QDate::currentDate();
    if (m_day != today) {
        m_day = today;
        m_usedSeconds = 0;
        m_firedWarnings.clear();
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
}

void Backend::tick() {
    rolloverIfNeeded();

    m_idle->poll(); // deliver pending input events before reading the state

    // The clock stops while locked: staring at the lock screen must not drain
    // time Dad just added.
    const bool active = !m_locked && m_idle->isActive();
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();

    if (m_wasActive && !active) {
        // Just went idle. The idle timeout before this event was the user's
        // inactive window, so seconds credited during that grace period were
        // not real usage — give them back, but never more than what this
        // activity period actually credited.
        const qint64 graceEndMs = nowMs - (qint64)m_idle->idleTimeoutMs() * 1000;
        int overCreditSec = static_cast<int>((m_lastCreditMs - graceEndMs) / 1000);
        if (overCreditSec > m_periodCreditedSec)
            overCreditSec = m_periodCreditedSec;
        m_usedSeconds -= overCreditSec;
        m_periodCreditedSec = 0;
        m_lastCreditMs = nowMs;
    } else if (active) {
        // Credit elapsed real time while the user has been active, instead of
        // blindly adding a second per tick.
        if (!m_wasActive)
            m_periodCreditedSec = 0; // a new activity period starts here
        const int sec = static_cast<int>((nowMs - m_lastCreditMs) / 1000);
        if (sec > 0) {
            m_usedSeconds += sec;
            m_periodCreditedSec += sec;
            m_lastCreditMs += sec * 1000;
        }
    } else {
        // Idle (or locked): stop crediting until activity resumes.
        m_lastCreditMs = nowMs;
    }
    m_wasActive = active;

    m_locked = (m_limitSeconds - m_usedSeconds) <= 0;
    if (!m_locked)
        fireWarnings();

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
    m_lastCreditMs = QDateTime::currentMSecsSinceEpoch();
    m_firedWarnings.clear();
    m_limitSeconds = resolveBaseSeconds(today);
    m_locked = (m_limitSeconds - m_usedSeconds) <= 0;
    m_warningActive = false;
    m_warningMinutes = 0;
    m_sincePersist = 0;
    persistState();
    emit configChanged();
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
    emit timeChanged();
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
    for (const int threshold : {30, 15, 5, 1}) {
        if (threshold * 60 >= m_limitSeconds) // threshold must fit the day's limit
            continue;
        if (m_firedWarnings.contains(QString::number(threshold)))
            continue;
        if (remainingMinutes <= threshold) {
            m_firedWarnings.append(QString::number(threshold));
            m_warningMinutes = threshold;
            m_warningActive = true;
            emit warningFired(threshold);
        }
    }
}

void Backend::emitTimeChanged() {
    emit timeChanged();
}
