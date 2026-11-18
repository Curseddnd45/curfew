#include <cstdio>

#include <QDir>
#include <QFile>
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

    Backend backend;

    if (command == "status") {
        if (json)
            out << backend.statusJson() << "\n";
        else
            out << "Used " << backend.usedText() << " of " << backend.limitText() << " — "
                << backend.statusText() << "\n";
        return 0;
    }

    if (command == "add") {
        const bool ok = backend.addTime(opts.value("minutes").toInt(), opts.value("pin"));
        out << (json ? okJson(ok) : ok ? QStringLiteral("ok") : QStringLiteral("failed"))
            << "\n";
        return ok ? 0 : 1;
    }

    if (command == "set-weekday") {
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
