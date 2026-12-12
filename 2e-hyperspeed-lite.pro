QT += core gui widgets
CONFIG += c++20 release warn_on

TARGET = 2e-hyperspeed-lite
TEMPLATE = app
DESTDIR = build
OBJECTS_DIR = build/obj
MOC_DIR = build/moc
RCC_DIR = build/rcc

INCLUDEPATH += src

HEADERS += \
    src/protocol.h \
    src/mouse_widget.h \
    src/key_dialog.h \
    src/macro_dialog.h \
    src/main_window.h

SOURCES += \
    src/main.cpp \
    src/protocol.cpp \
    src/mouse_widget.cpp \
    src/key_dialog.cpp \
    src/macro_dialog.cpp \
    src/main_window.cpp

RESOURCES += \
    resources.qrc
