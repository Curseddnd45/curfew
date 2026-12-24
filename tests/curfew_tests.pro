QT += core gui quick quickcontrols2 testlib dbus network
CONFIG += c++17 testcase
TARGET = curfew_tests
TEMPLATE = app

INCLUDEPATH += ../src ../src/wlclient

HEADERS += ../src/backend.h ../src/idlesource.h ../src/theme.h ../src/translator.h

SOURCES += curfew_tests.cpp \
    ../src/backend.cpp \
    ../src/backend_actions.cpp \
    ../src/backend_io.cpp \
    ../src/backend_lock.cpp \
    ../src/backend_text.cpp \
    ../src/idlesource.cpp \
    ../src/theme.cpp \
    ../src/translator.cpp \
    ../src/wlclient/ext_idle_notify_gen.c \
    ../src/wlclient/wayland_core_gen.c

LIBS += -lwayland-client
