#include "backend.h"

#include <QDate>
#include <QLocale>
#include <QString>
#include <QVariantList>

namespace {
QString formatDuration(int seconds) {
    seconds = qMax(0, seconds);
    const int h = seconds / 3600;
    const int m = (seconds % 3600) / 60;
    const int s = seconds % 60;
    if (h > 0)
        return QString("%1:%2:%3").arg(h).arg(m, 2, 10, QChar('0')).arg(s, 2, 10, QChar('0'));
    return QString("%1:%2").arg(m).arg(s, 2, 10, QChar('0'));
}
}

QString Backend::usedText() const { return formatDuration(m_usedSeconds); }

QString Backend::limitText() const { return formatDuration(m_limitSeconds); }

QString Backend::remainingText() const {
    return formatDuration(m_limitSeconds - m_usedSeconds);
}

QString Backend::statusText() const { return m_locked ? tr("Locked") : tr("Active"); }

QString Backend::todayText() const { return QLocale().toString(m_day, QLocale::LongFormat); }

QString Backend::activePeriodName() const {
    const int period = activePeriodIndex(m_day);
    if (period < 0)
        return QString();
    return m_periods.at(period).toMap().value("name").toString();
}

QVariantList Backend::weekdayMinutes() const { return m_weekdayMinutes; }

QVariantList Backend::periods() const { return m_periods; }

QString Backend::warningText() const {
    if (!m_warningActive)
        return QString();
    return tr("%n minutes left", "minutes-remaining", m_warningMinutes);
}
