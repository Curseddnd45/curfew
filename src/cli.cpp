#include <cstdio>

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QMap>
#include <QStringList>
#include <QTextStream>

#include "backend.h"

namespace {
QMap<QString, QString> parseOptions(const QStringList &args) {
    QMap<QString, QString> out;
    for (int i = 1; i < args.size(); ++i) {
        const QString &arg = args.at(i);
        if (!arg.startsWith("--"))
            continue;
        const QString key = arg.mid(2);
        if (i + 1 < args.size() && !args.at(i + 1).startsWith("--"))
            out.insert(key, args.at(++i));
        else
            out.insert(key, QStringLiteral("true"));
    }
    return out;
}

QString okJson(bool ok) {
    return ok ? QStringLiteral("{\"ok\":true}") : QStringLiteral("{\"ok\":false}");
}

// Hand the request to the running Curfew window so its in-memory state and
// lock screen update immediately. Returns false in *handled when no window
// is listening (then the caller edits the files directly).
bool tryIpcAdd(int minutes, const QString &pin, bool *handled) {
    *handled = false;
    QLocalSocket socket;
    socket.connectToServer(Backend::ipcSocketPath());
    if (!socket.waitForConnected(300))
        return false;

    QJsonObject request;
    request.insert("cmd", QStringLiteral("add"));
    request.insert("minutes", minutes);
    request.insert("pin", pin);
    socket.write(QJsonDocument(request).toJson(QJsonDocument::Compact) + "\n");
    socket.flush();

    QByteArray reply;
    while (true) {
        while (!reply.contains('\n')) {
            if (!socket.waitForReadyRead(1500))
                return false;
            reply += socket.readAll();
        }
        const QByteArray line = reply.left(reply.indexOf('\n')).trimmed();
        reply.remove(0, reply.indexOf('\n') + 1);
        const QJsonObject response = QJsonDocument::fromJson(line).object();
        if (!response.contains("ok"))
            continue; // skip broadcast events such as "unlocked"
        *handled = true;
        return response.value("ok").toBool();
    }
}
}

int runCli(const QStringList &args) {
    QTextStream out(stdout);
    const QString command = args.isEmpty() ? QString() : args.first();
    const QMap<QString, QString> opts = parseOptions(args);
    const bool json = opts.value("json") == QStringLiteral("true");

    if (command == "help" || command == "--help") {
        out << "curfew — screen-time limit\n\n"
               "  curfew open\n"
               "  curfew status [--json]\n"
               "  curfew add --minutes N --pin PIN [--json]\n"
               "  curfew set-weekday --day 0..6 --minutes N --pin PIN [--json]\n"
               "  curfew skill install\n";
        return 0;
    }

    if (command == "skill" && args.value(1) == "install") {
        const QString dir = QDir::homePath() + "/.agents/skills/curfew";
        QDir().mkpath(dir);
        QFile file(dir + "/SKILL.md");
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return 1;
        file.write("# Curfew\n\n"
                   "Screen-time limit with a dad-set PIN.\n\n"
                   "- `curfew status --json` — used/limit/remaining, locked flag.\n"
                   "- `curfew add --minutes 30 --pin 1234 --json` — grant time.\n"
                   "- `curfew set-weekday --day 0 --minutes 60 --pin 1234` — Mon limit.\n");
        out << "Installed skill to " << dir << "/SKILL.md\n";
        return 0;
    }

    if (command == "status") {
        Backend backend;
        if (json)
            out << backend.statusJson() << "\n";
        else
            out << "Used " << backend.usedText() << " of " << backend.limitText() << " — "
                << backend.statusText() << "\n";
        return 0;
    }

    if (command == "add") {
        bool handled = false;
        const bool ok = tryIpcAdd(opts.value("minutes").toInt(), opts.value("pin"), &handled);
        bool success = ok;
        if (!handled) {
            Backend backend;
            success = backend.addTime(opts.value("minutes").toInt(), opts.value("pin"));
        }
        out << (json ? okJson(success) : success ? QStringLiteral("ok") : QStringLiteral("failed"))
            << "\n";
        return success ? 0 : 1;
    }

    if (command == "set-weekday") {
        Backend backend;
        const bool ok = backend.setWeekday(opts.value("day").toInt(),
                                           opts.value("minutes").toInt(),
                                           opts.value("pin"));
        out << (json ? okJson(ok) : ok ? QStringLiteral("ok") : QStringLiteral("failed"))
            << "\n";
        return ok ? 0 : 1;
    }

    out << "Unknown command: " << command << "\n";
    return 1;
}
