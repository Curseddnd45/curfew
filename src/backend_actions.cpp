#include "backend.h"

#include <QByteArray>
#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>

bool Backend::checkPin(const QString &pin) const {
    if (m_pinHash.isEmpty() || pin.trimmed().isEmpty())
        return false;
    return hashPin(m_pinSalt, pin) == m_pinHash;
}

int Backend::activePeriodIndex(const QDate &day) const {
    int best = -1;
    QDate bestStart, bestEnd;
    for (int i = 0; i < m_periods.size(); ++i) {
        const QVariantMap m = m_periods.at(i).toMap();
        const QDate start = QDate::fromString(m.value("start").toString(), Qt::ISODate);
        const QDate end = QDate::fromString(m.value("end").toString(), Qt::ISODate);
        if (!start.isValid() || !end.isValid() || day < start || day > end)
            continue;
        if (best < 0 || start > bestStart || (start == bestStart && end > bestEnd)) {
            best = i;
            bestStart = start;
            bestEnd = end;
        }
    }
    return best;
}

bool Backend::addTime(int minutes, const QString &pin) {
    if (!checkPin(pin)) {
        m_error = tr("Wrong PIN.");
        emit errorChanged();
        return false;
    }
    if (minutes <= 0)
        return false;
    m_limitSeconds += minutes * 60;
    m_firedWarnings.clear(); // fresh countdown after more time is granted
    m_warningActive = false;
    m_notifiedTimeUp = false;
    const bool wasLocked = m_locked;
    m_locked = (m_limitSeconds - m_usedSeconds) <= 0;
    m_error.clear();
    emit timeChanged();
    persistState();
    if (m_locked != wasLocked)
        syncScreenLock();
    return true;
}

bool Backend::setWeekday(int index, int minutes, const QString &pin) {
    if (!checkPin(pin)) {
        m_error = tr("Wrong PIN.");
        emit errorChanged();
        return false;
    }
    if (index < 0 || index >= 7 || minutes < 0)
        return false;
    m_weekdayMinutes.replace(index, minutes);
    m_error.clear();
    emit configChanged();
    persistConfig();
    refreshTodayLimit(); // dad's new allowance applies to today immediately
    return true;
}

bool Backend::addPeriod(const QString &name, const QString &start, const QString &end,
                        int minutes, const QString &pin) {
    if (!checkPin(pin)) {
        m_error = tr("Wrong PIN.");
        emit errorChanged();
        return false;
    }
    const QDate s = QDate::fromString(start, Qt::ISODate);
    const QDate e = QDate::fromString(end, Qt::ISODate);
    if (name.trimmed().isEmpty() || !s.isValid() || !e.isValid() || s > e || minutes < 0)
        return false;

    QVariantMap m;
    m.insert("name", name);
    m.insert("start", s.toString(Qt::ISODate));
    m.insert("end", e.toString(Qt::ISODate));
    m.insert("minutes", minutes);
    m_periods.append(m);
    m_error.clear();
    emit configChanged();
    persistConfig();
    refreshTodayLimit(); // new/changed period applies to today immediately
    return true;
}

bool Backend::removePeriod(int index, const QString &pin) {
    if (!checkPin(pin)) {
        m_error = tr("Wrong PIN.");
        emit errorChanged();
        return false;
    }
    if (index < 0 || index >= m_periods.size())
        return false;
    m_periods.removeAt(index);
    m_error.clear();
    emit configChanged();
    persistConfig();
    refreshTodayLimit(); // removed period falls back to the weekday schedule now
    return true;
}

bool Backend::changePin(const QString &currentPin, const QString &newPin) {
    if (newPin.trimmed().isEmpty())
        return false;
    if (!m_pinHash.isEmpty() && !checkPin(currentPin)) {
        m_error = tr("Wrong PIN.");
        emit errorChanged();
        return false;
    }
    const QByteArray salt =
        QByteArray::number(QRandomGenerator::global()->generate()) +
        QByteArray::number(QRandomGenerator::global()->generate()) +
        QByteArray::number(QRandomGenerator::global()->generate()) +
        QByteArray::number(QRandomGenerator::global()->generate());
    m_pinSalt = QString::fromUtf8(salt);
    m_pinHash = hashPin(m_pinSalt, newPin);
    m_error.clear();
    emit configChanged();
    persistConfig();
    return true;
}

void Backend::setAllTime(bool on) {
    if (m_allTime == on)
        return;
    m_allTime = on;
    emit configChanged();
    persistConfig();
}

bool Backend::useGrace() {
    if (m_graceUsed || !m_locked)
        return false;
    m_graceUsed = true;
    m_limitSeconds += 2 * 60;
    m_firedWarnings.clear();
    m_warningActive = false;
    m_notifiedTimeUp = false;
    const bool wasLocked = m_locked;
    m_locked = (m_limitSeconds - m_usedSeconds) <= 0;
    m_error.clear();
    emit timeChanged();
    persistState();
    if (m_locked != wasLocked)
        syncScreenLock();
    return true;
}

void Backend::clearError() {
    if (m_error.isEmpty())
        return;
    m_error.clear();
    emit errorChanged();
}

void Backend::clearWarning() {
    if (!m_warningActive)
        return;
    m_warningActive = false;
    emit warningFired(m_warningMinutes);
}

QString Backend::statusJson() const {
    QJsonObject o;
    o.insert("date", m_day.toString(Qt::ISODate));
    o.insert("usedSeconds", m_usedSeconds);
    o.insert("limitSeconds", m_limitSeconds);
    o.insert("remainingSeconds", qMax(0, m_limitSeconds - m_usedSeconds));
    o.insert("locked", m_locked);
    o.insert("activePeriod", activePeriodName());
    o.insert("pinSet", !m_pinHash.isEmpty());
    o.insert("idleAvailable", m_idleAvailable);
    o.insert("allTime", m_allTime);
    return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact));
}
