#include "idlesource.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QStringList>
#include <QVariant>

namespace {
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

IdleSource::IdleSource(QObject *parent) : QObject(parent) {
    for (const QString &path : sessionCandidates()) {
        bool ok = false;
        readIdleHint(path, &ok);
        if (ok) {
            m_sessionPath = path;
            m_available = true;
            return;
        }
    }
}

bool IdleSource::isActive() const {
    if (!m_available)
        return true; // fallback: assume active, count all open time
    bool ok = false;
    const bool idle = readIdleHint(m_sessionPath, &ok);
    if (!ok)
        return true; // read failed: count it rather than silently drop time
    return !idle;
}
