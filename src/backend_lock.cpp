#include "backend.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QLocalServer>
#include <QLocalSocket>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTimer>

#include <unistd.h>

QString Backend::ipcSocketPath() {
    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    if (!runtime.isEmpty())
        return runtime + "/curfew.sock";
    return QDir::tempPath() + "/curfew-" + QString::number(::geteuid()) + ".sock";
}

void Backend::startIpcServer() {
    const QString path = ipcSocketPath();

    // Never steal the socket from a Curfew that is already running.
    QLocalSocket probe;
    probe.connectToServer(path);
    if (probe.waitForConnected(200))
        return;

    QLocalServer::removeServer(path);
    m_ipcServer = new QLocalServer(this);
    m_ipcServer->setSocketOptions(QLocalServer::UserAccessOption);
    if (!m_ipcServer->listen(path)) {
        m_ipcServer->deleteLater();
        m_ipcServer = nullptr;
        return;
    }
    connect(m_ipcServer, &QLocalServer::newConnection, this, &Backend::handleIpcConnection);
}

void Backend::handleIpcConnection() {
    while (m_ipcServer && m_ipcServer->hasPendingConnections()) {
        QLocalSocket *socket = m_ipcServer->nextPendingConnection();
        if (!socket)
            break;
        m_ipcSockets.append(socket);

        connect(socket, &QLocalSocket::readyRead, this, [this, socket] {
            QByteArray buffer = socket->property("curfewBuffer").toByteArray();
            buffer += socket->readAll();
            int newline;
            while ((newline = buffer.indexOf('\n')) >= 0) {
                const QByteArray line = buffer.left(newline).trimmed();
                buffer.remove(0, newline + 1);
                if (line.isEmpty())
                    continue;

                QJsonParseError parseError;
                const QJsonObject request =
                    QJsonDocument::fromJson(line, &parseError).object();
                if (parseError.error != QJsonParseError::NoError)
                    continue;

                const QString cmd = request.value("cmd").toString();
                if (cmd == QStringLiteral("status")) {
                    QJsonObject reply;
                    reply.insert("graceAvailable", graceAvailable());
                    socket->write(QJsonDocument(reply).toJson(QJsonDocument::Compact) + "\n");
                    socket->flush();
                    continue;
                }

                bool ok = false;
                if (cmd == QStringLiteral("add"))
                    ok = addTime(request.value("minutes").toInt(),
                                 request.value("pin").toString());
                else if (cmd == QStringLiteral("grace"))
                    ok = useGrace();

                QJsonObject reply;
                reply.insert("ok", ok);
                socket->write(QJsonDocument(reply).toJson(QJsonDocument::Compact) + "\n");
                socket->flush();
            }
            socket->setProperty("curfewBuffer", buffer);
        });
        connect(socket, &QLocalSocket::disconnected, this, [this, socket] {
            m_ipcSockets.removeAll(socket);
            socket->deleteLater();
        });
    }
}

void Backend::broadcastUnlocked() {
    if (!m_ipcSockets.isEmpty()) {
        const QByteArray message = QByteArrayLiteral("{\"event\":\"unlocked\"}\n");
        for (QLocalSocket *socket : m_ipcSockets) {
            if (!socket || socket->state() != QLocalSocket::ConnectedState)
                continue;
            socket->write(message);
            socket->flush();
        }
    }
}

void Backend::syncScreenLock() {
    if (!m_manageScreenLock)
        return;

    if (m_locked) {
        if (!m_lockProc)
            startLockScreen();
    } else {
        broadcastUnlocked();
        stopLockScreen();
    }
}

void Backend::startLockScreen() {
    if (m_lockProc || !m_manageScreenLock)
        return;
    // Without a PIN nobody could add time and unlock, so keep the in-window
    // overlay instead of taking over the whole screen.
    if (!pinSet())
        return;

    const QString quickshell = QStandardPaths::findExecutable("quickshell");
    if (quickshell.isEmpty())
        return; // no session-lock client available; in-window overlay remains

    const QString runtime = qEnvironmentVariable("XDG_RUNTIME_DIR");
    const QString base = runtime.isEmpty()
        ? QDir::tempPath() + "/curfew-" + QString::number(::geteuid())
        : runtime + "/curfew";
    const QString dir = base + "-lock";
    QDir().mkpath(dir);
    const QString qmlPath = dir + "/shell.qml";
    QFile source(QStringLiteral(":/lock/LockScreen.qml"));
    if (!source.open(QIODevice::ReadOnly))
        return;
    const QByteArray qml = source.readAll();
    QFile target(qmlPath);
    if (!target.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    if (target.write(qml) != qml.size())
        return;
    target.close();

    auto *proc = new QProcess(this);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("CURFEW_SOCKET"), ipcSocketPath());
    env.insert(QStringLiteral("CURFEW_ACCENT"), m_accentColor);
    env.insert(QStringLiteral("QT_QUICK_CONTROLS_STYLE"), QStringLiteral("Material"));
    proc->setProcessEnvironment(env);
    proc->setProgram(quickshell);
    proc->setArguments({QStringLiteral("-p"), qmlPath});
    proc->setProcessChannelMode(QProcess::ForwardedErrorChannel);

    connect(proc, &QProcess::finished, this, [this, proc](int, QProcess::ExitStatus) {
        if (m_lockProc != proc)
            return;
        m_lockProc = nullptr;
        proc->deleteLater();
        const qint64 ranMs = QDateTime::currentMSecsSinceEpoch() - m_lockStartedMs;
        if (ranMs > 5000)
            m_lockFailures = 0;
        if (m_locked && m_manageScreenLock) {
            ++m_lockFailures;
            if (m_lockFailures <= 3)
                QTimer::singleShot(1000, this, &Backend::syncScreenLock);
        }
    });

    m_lockStartedMs = QDateTime::currentMSecsSinceEpoch();
    m_lockProc = proc;
    proc->start();
}

void Backend::stopLockScreen() {
    QProcess *proc = m_lockProc;
    if (!proc)
        return;

    // Give the QML lock screen a moment to release the session lock and quit.
    QTimer::singleShot(500, this, [this, proc] {
        if (m_lockProc != proc || m_locked)
            return;
        proc->terminate();
        QTimer::singleShot(500, proc, [proc] {
            if (proc->state() != QProcess::NotRunning)
                proc->kill();
        });
    });
}
