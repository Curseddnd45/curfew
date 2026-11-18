QT += core gui qml quick quickcontrols2 dbus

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
    src/backend_text.cpp \
    src/idlesource.cpp \
    src/theme.cpp \
    src/translator.cpp

RESOURCES += src/resources.qrc
