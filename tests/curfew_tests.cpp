#include <QDate>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "theme.h"
#include "translator.h"

class CurfewTests : public QObject {
    Q_OBJECT

private slots:
    void defaultsSeedWeekdays()
    {
        QTemporaryDir cfg, state;
        Backend backend(nullptr, cfg.path(), state.path());
        const QVariantList minutes = backend.weekdayMinutes();
        QCOMPARE(minutes.size(), 7);
        QCOMPARE(minutes.at(0).toInt(), 120); // Monday
        QCOMPARE(minutes.at(5).toInt(), 180); // Saturday
        QCOMPARE(minutes.at(6).toInt(), 180); // Sunday
    }

    void pinGatesAddTime()
    {
        QTemporaryDir cfg, state;
        Backend backend(nullptr, cfg.path(), state.path());
        QVERIFY(!backend.pinSet());
        QVERIFY(backend.changePin(QString(), "1234"));
        QVERIFY(backend.pinSet());
        const int before = backend.limitSeconds();
        QVERIFY(!backend.addTime(30, "0000")); // wrong PIN
        QVERIFY(backend.addTime(30, "1234"));  // right PIN
        QCOMPARE(backend.limitSeconds(), before + 30 * 60);
    }

    void holidayPeriodOverridesWeekday()
    {
        QTemporaryDir cfg, state;
        const QDate today = QDate::currentDate();
        QJsonObject root;
        QJsonArray periods;
        QJsonObject p;
        p.insert("name", "Holiday");
        p.insert("start", today.addDays(-1).toString(Qt::ISODate));
        p.insert("end", today.addDays(1).toString(Qt::ISODate));
        p.insert("minutes", 300);
        periods.append(p);
        root.insert("periods", periods);
        write(cfg.path() + "/config.json", QJsonDocument(root).toJson());

        Backend backend(nullptr, cfg.path(), state.path());
        QCOMPARE(backend.limitSeconds(), 300 * 60);
        QCOMPARE(backend.activePeriodName(), QString("Holiday"));
    }

    void zeroLimitLocks()
    {
        QTemporaryDir cfg, state;
        QJsonObject root;
        QJsonArray weekdays;
        for (int i = 0; i < 7; ++i)
            weekdays.append(0);
        root.insert("weekday", weekdays);
        write(cfg.path() + "/config.json", QJsonDocument(root).toJson());

        Backend backend(nullptr, cfg.path(), state.path());
        QCOMPARE(backend.limitSeconds(), 0);
        QVERIFY(backend.locked());
    }

    void addTimeUnlocks()
    {
        QTemporaryDir cfg, state;
        QJsonObject root;
        QJsonArray weekdays;
        for (int i = 0; i < 7; ++i)
            weekdays.append(0);
        root.insert("weekday", weekdays);
        write(cfg.path() + "/config.json", QJsonDocument(root).toJson());

        Backend backend(nullptr, cfg.path(), state.path());
        QVERIFY(backend.locked());
        QVERIFY(backend.changePin(QString(), "1"));
        QVERIFY(backend.addTime(10, "1"));
        QVERIFY(!backend.locked());
        QCOMPARE(backend.remainingSeconds(), 600);
    }

    void graceGivesTwoMinutesOncePerDay()
    {
        QTemporaryDir cfg, state;
        QJsonObject root;
        QJsonArray weekdays;
        for (int i = 0; i < 7; ++i)
            weekdays.append(0);
        root.insert("weekday", weekdays);
        write(cfg.path() + "/config.json", QJsonDocument(root).toJson());

        Backend backend(nullptr, cfg.path(), state.path());
        QVERIFY(backend.locked());
        QVERIFY(backend.graceAvailable());
        QVERIFY(backend.useGrace());
        QVERIFY(!backend.locked());
        QCOMPARE(backend.remainingSeconds(), 120);
        QVERIFY(!backend.graceAvailable());
        QVERIFY(!backend.useGrace()); // cannot stack

        Backend reloaded(nullptr, cfg.path(), state.path());
        QVERIFY(!reloaded.graceAvailable()); // still used on the same day
    }

    void weekdayChangeUpdatesTodayRemaining()
    {
        QTemporaryDir cfg, state;
        Backend backend(nullptr, cfg.path(), state.path());
        QVERIFY(backend.changePin(QString(), "1234"));
        const int todayIndex = QDate::currentDate().dayOfWeek() - 1; // 0 = Monday
        const int before = backend.weekdayMinutes().at(todayIndex).toInt();
        QCOMPARE(backend.limitSeconds(), before * 60);

        QVERIFY(backend.setWeekday(todayIndex, 60, "1234"));
        QCOMPARE(backend.limitSeconds(), 60 * 60); // dad's new limit applies today
        QCOMPARE(backend.remainingSeconds(), 60 * 60);
    }

    void allTimeModeSwitchPersists()
    {
        QTemporaryDir cfg, state;
        {
            Backend backend(nullptr, cfg.path(), state.path());
            QVERIFY(!backend.allTime()); // default: count only while input is active
            backend.setAllTime(true);
            QVERIFY(backend.allTime());
        }
        Backend reloaded(nullptr, cfg.path(), state.path());
        QVERIFY(reloaded.allTime());
        reloaded.setAllTime(false);
        QVERIFY(!reloaded.allTime());
    }

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
    }

    void themeReadsAccent()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml", "accent = \"#112233\"\n");
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.accentForeground(), QString("white"));
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json");
        const QString command = dir.filePath("hyprctl");
        write(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner
                                                   | QFile::ExeOwner));
        write(response, "{\"int\":0}");

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        write(response, "{\"int\":6}");
        QTRY_COMPARE(theme.radius(), 6);
    }

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "pt-BR\n");
        write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})");
        write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorPicksPluralForms()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "ru\n");
        write(dir.path() + "/en.json",
              R"({"%n clips": {"one": "%n clip", "other": "%n clips"}})");
        write(dir.path() + "/ru.json",
              R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        QCOMPARE(Translator::pluralCategory("ar", 11), QString("many"));
        QCOMPARE(Translator::pluralCategory("ja", 1), QString("other"));
    }

private:
    static void write(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }
};

QTEST_MAIN(CurfewTests)
#include "curfew_tests.moc"
