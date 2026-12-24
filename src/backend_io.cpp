#include "backend.h"

#include <QByteArray>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QCryptographicHash>

QString Backend::hashPin(const QString &salt, const QString &pin) {
    const QByteArray input = salt.toUtf8() + "$" + pin.toUtf8();
    return QString::fromLatin1(
        QCryptographicHash::hash(input, QCryptographicHash::Sha256).toHex());
}

bool Backend::writeJsonAtomic(const QString &path, const QByteArray &json) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    const QString tmp = path + ".tmp";
    {
        QFile file(tmp);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return false;
        if (file.write(json) != json.size())
            return false;
        file.close();
    }
    QFile::remove(path);
    return QFile::rename(tmp, path);
}

void Backend::loadConfig() {
    // Seed a full week so a missing or partial config still has sane limits.
    QVariantList defaults;
    for (int i = 0; i < 7; ++i)
        defaults.append(i < 5 ? 120 : 180);
    m_weekdayMinutes = defaults;

    const QString path = m_configDir + "/config.json";
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();

        const QJsonArray wd = root.value("weekday").toArray();
        QVariantList minutes;
        for (int i = 0; i < 7; ++i) {
            const int value = i < wd.size() ? wd.at(i).toInt(0) : (i < 5 ? 120 : 180);
            minutes.append(value);
        }
        m_weekdayMinutes = minutes;

        QVariantList periods;
        for (const QJsonValue &value : root.value("periods").toArray()) {
            const QJsonObject p = value.toObject();
            QVariantMap m;
            m.insert("name", p.value("name").toString());
            m.insert("start", p.value("start").toString());
            m.insert("end", p.value("end").toString());
            m.insert("minutes", p.value("minutes").toInt(0));
            periods.append(m);
        }
        m_periods = periods;
        m_allTime = root.value("allTime").toBool(false);

        m_pinHash = root.value("pinHash").toString();
        m_pinSalt = root.value("pinSalt").toString();
    }
    persistConfig(); // first run: seed the default config on disk
}

void Backend::persistConfig() {
    QJsonObject root;
    root.insert("version", 1);
    QJsonArray wd;
    for (const QVariant &v : m_weekdayMinutes)
        wd.append(v.toInt());
    root.insert("weekday", wd);

    QJsonArray periods;
    for (const QVariant &v : m_periods) {
        const QVariantMap m = v.toMap();
        QJsonObject p;
        p.insert("name", m.value("name").toString());
        p.insert("start", m.value("start").toString());
        p.insert("end", m.value("end").toString());
        p.insert("minutes", m.value("minutes").toInt(0));
        periods.append(p);
    }
    root.insert("periods", periods);
    root.insert("allTime", m_allTime);

    root.insert("pinHash", m_pinHash);
    root.insert("pinSalt", m_pinSalt);

    writeJsonAtomic(m_configDir + "/config.json",
                    QJsonDocument(root).toJson(QJsonDocument::Compact));
}

void Backend::loadState() {
    const QString path = m_stateDir + "/state.json";
    QFile file(path);
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
        m_day = QDate::fromString(root.value("date").toString(), Qt::ISODate);
        m_usedSeconds = root.value("usedSeconds").toInt(0);
        m_limitSeconds = root.value("limitSeconds").toInt(0);
        m_graceUsed = root.value("graceUsed").toBool(false);
        m_firedWarnings.clear();
        for (const QJsonValue &v : root.value("firedWarnings").toArray())
            m_firedWarnings.append(QString::number(v.toInt()));
    }
}

void Backend::persistState() {
    QJsonObject root;
    root.insert("version", 1);
    root.insert("date", m_day.toString(Qt::ISODate));
    root.insert("usedSeconds", m_usedSeconds);
    root.insert("limitSeconds", m_limitSeconds);
    root.insert("graceUsed", m_graceUsed);

    QJsonArray fired;
    for (const QString &v : m_firedWarnings)
        fired.append(v.toInt());
    root.insert("firedWarnings", fired);

    writeJsonAtomic(m_stateDir + "/state.json",
                    QJsonDocument(root).toJson(QJsonDocument::Compact));
}
