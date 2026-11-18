#pragma once

#include <QObject>
#include <QString>

// Asks logind (org.freedesktop.login1, on the system bus) whether the current
// session is idle. That is the OS's own idle signal, so Curfew never fakes
// activity: a second is counted only while logind reports the session as not
// idle. Without a reachable logind it falls back to counting every second the
// app is open and reports available() == false.
class IdleSource : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)

public:
    explicit IdleSource(QObject *parent = nullptr);

    bool available() const { return m_available; }

    // True while the session looks active (screen on, within the idle window).
    // Always true in fallback mode.
    bool isActive() const;

signals:
    void availableChanged();

private:
    QString m_sessionPath;
    bool m_available = false;
};
