#pragma once

#include <QByteArray>
#include <QDate>
#include <QDateTime>
#include <QList>
#include <QObject>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include "idlesource.h"

class QLocalServer;
class QLocalSocket;

// Curfew's core: tracks active (non-idle) screen time for the day, applies the
// weekday or holiday limit, warns at 30/15/2 minutes remaining, and locks
// when the time is gone. All dad-gated changes verify a PIN. State and config
// are persisted to disk as JSON (config in ~/.config/curfew, state in
// ~/.local/state/curfew) and survive closing the window.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(int usedSeconds READ usedSeconds NOTIFY timeChanged)
    Q_PROPERTY(int limitSeconds READ limitSeconds NOTIFY timeChanged)
    Q_PROPERTY(int remainingSeconds READ remainingSeconds NOTIFY timeChanged)
    Q_PROPERTY(bool locked READ locked NOTIFY timeChanged)
    Q_PROPERTY(bool graceAvailable READ graceAvailable NOTIFY timeChanged)
    Q_PROPERTY(QString usedText READ usedText NOTIFY timeChanged)
    Q_PROPERTY(QString limitText READ limitText NOTIFY timeChanged)
    Q_PROPERTY(QString remainingText READ remainingText NOTIFY timeChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY timeChanged)
    Q_PROPERTY(QString todayText READ todayText NOTIFY timeChanged)
    Q_PROPERTY(QString activePeriodName READ activePeriodName NOTIFY configChanged)
    Q_PROPERTY(bool pinSet READ pinSet NOTIFY configChanged)
    Q_PROPERTY(bool idleAvailable READ idleAvailable NOTIFY idleChanged)
    Q_PROPERTY(bool allTime READ allTime NOTIFY configChanged)
    Q_PROPERTY(QVariantList weekdayMinutes READ weekdayMinutes NOTIFY configChanged)
    Q_PROPERTY(QVariantList periods READ periods NOTIFY configChanged)
    Q_PROPERTY(bool warningActive READ warningActive NOTIFY warningFired)
    Q_PROPERTY(int warningMinutes READ warningMinutes NOTIFY warningFired)
    Q_PROPERTY(QString warningText READ warningText NOTIFY warningFired)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorChanged)

public:
    explicit Backend(QObject *parent = nullptr,
                     const QString &configDir = QString(),
                     const QString &stateDir = QString(),
                     IdleSource *idle = nullptr,
                     bool manageScreenLock = false);

    static QString ipcSocketPath();
    void setAccentColor(const QString &color) { m_accentColor = color; }

    int usedSeconds() const { return m_usedSeconds; }
    int limitSeconds() const { return m_limitSeconds; }
    int remainingSeconds() const { return m_limitSeconds - m_usedSeconds; }
    bool locked() const { return m_locked; }
    bool graceAvailable() const { return m_locked && !m_graceUsed; }
    QString usedText() const;
    QString limitText() const;
    QString remainingText() const;
    QString statusText() const;
    QString todayText() const;
    QString activePeriodName() const;
    bool pinSet() const { return !m_pinHash.isEmpty(); }
    bool idleAvailable() const { return m_idleAvailable; }
    bool allTime() const { return m_allTime; }
    QVariantList weekdayMinutes() const;
    QVariantList periods() const;
    bool warningActive() const { return m_warningActive; }
    int warningMinutes() const { return m_warningMinutes; }
    QString warningText() const;
    QString errorMessage() const { return m_error; }

    // --- dad-gated actions (each verifies the PIN) ---
    Q_INVOKABLE bool addTime(int minutes, const QString &pin);
    Q_INVOKABLE bool setWeekday(int index, int minutes, const QString &pin);
    Q_INVOKABLE bool addPeriod(const QString &name, const QString &start, const QString &end,
                               int minutes, const QString &pin);
    Q_INVOKABLE bool removePeriod(int index, const QString &pin);
    Q_INVOKABLE bool changePin(const QString &currentPin, const QString &newPin);

    // --- UI helpers (not PIN-gated) ---
    Q_INVOKABLE void setAllTime(bool on);
    Q_INVOKABLE bool useGrace();
    Q_INVOKABLE void clearError();
    Q_INVOKABLE void clearWarning();

    // --- used by the CLI / tests ---
    QString statusJson() const;

signals:
    void timeChanged();
    void configChanged();
    void idleChanged();
    void warningFired(int minutes);
    void errorChanged();

private:
    void tick();
    void rolloverIfNeeded();
    void refreshTodayLimit();
    int resolveBaseSeconds(const QDate &day) const;
    void fireWarnings();
    void notify(const QString &summary, const QString &body, bool urgent);
    void emitTimeChanged();

    bool checkPin(const QString &pin) const;
    int activePeriodIndex(const QDate &day) const;

    void loadConfig();
    void loadState();
    void persistConfig();
    void persistState();

    void startIpcServer();
    void handleIpcConnection();
    void broadcastUnlocked();
    void syncScreenLock();
    void startLockScreen();
    void stopLockScreen();

    static QString hashPin(const QString &salt, const QString &pin);
    static bool writeJsonAtomic(const QString &path, const QByteArray &json);

    // config
    QStringList m_configPaths;   // (used to build dir)
    QString m_configDir;
    QString m_stateDir;
    QVariantList m_weekdayMinutes; // [Mon..Sun], minutes
    QVariantList m_periods;        // list of {name,start,end,minutes}
    bool m_allTime = false;        // count all open time instead of input-only
    QString m_pinHash;
    QString m_pinSalt;

    // state
    QDate m_day;
    int m_usedSeconds = 0;
    int m_limitSeconds = 0;
    QStringList m_firedWarnings;  // warning minutes already fired today
    QString m_activePeriodName;

    // runtime
    IdleSource *m_idle;
    bool m_idleAvailable = false;
    QTimer m_timer;
    bool m_locked = false;
    bool m_notifiedTimeUp = false; // "time's up" notification already sent today
    bool m_graceUsed = false;      // one free 2-minute grace per day
    bool m_warningActive = false;
    int m_warningMinutes = 0;
    QString m_error;
    int m_sincePersist = 0;

    // screen lock / IPC
    bool m_manageScreenLock = false;
    QString m_accentColor = QStringLiteral("#FFD60A");
    QLocalServer *m_ipcServer = nullptr;
    QList<QLocalSocket *> m_ipcSockets;
    QProcess *m_lockProc = nullptr;
    qint64 m_lockStartedMs = 0;
    int m_lockFailures = 0;
};
