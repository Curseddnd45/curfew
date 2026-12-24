QT += core gui qml quick quickcontrols2 dbus network

CONFIG += c++17 release
TARGET = curfew
TEMPLATE = app

HEADERS += \
    src/backend.h \
    src/idlesource.h \
    src/theme.h \
    src/translator.h

SOURCES += \
    src/main.cpp \
    src/cli.cpp \
    src/backend.cpp \
    src/backend_actions.cpp \
    src/backend_io.cpp \
    src/backend_lock.cpp \
    src/backend_text.cpp \
    src/idlesource.cpp \
    src/theme.cpp \
    src/translator.cpp \
    src/wlclient/ext_idle_notify_gen.c \
    src/wlclient/wayland_core_gen.c

RESOURCES += src/resources.qrc

INCLUDEPATH += src/wlclient
LIBS += -lwayland-client
