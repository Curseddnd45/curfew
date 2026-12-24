#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QStringList>
#include <QUrl>

#include "backend.h"
#include "theme.h"
#include "translator.h"

int runCli(const QStringList &args);

int main(int argc, char *argv[]) {
    QStringList args;
    for (int i = 1; i < argc; ++i)
        args << QString::fromLocal8Bit(argv[i]);

    const QString command = args.isEmpty() ? QStringLiteral("open") : args.first();
    const bool cli = command == "status" || command == "add" || command == "set-weekday"
                     || command == "skill" || command == "help" || command == "--help";
    if (cli)
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QGuiApplication app(argc, argv);
    app.setApplicationName("curfew");
    app.setApplicationVersion("0.1.0");
    app.setDesktopFileName("curfew");
    app.setWindowIcon(QIcon::fromTheme("curfew"));

    QQuickStyle::setStyle("Material");

    Translator translator;
    app.installTranslator(&translator);

    if (cli)
        return runCli(args);

    Theme theme;
    Backend backend(nullptr, QString(), QString(), nullptr, true);
    backend.setAccentColor(theme.accent());

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();
}
