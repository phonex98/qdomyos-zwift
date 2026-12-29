QT += gui bluetooth widgets xml positioning quick networkauth websockets texttospeech location multimedia sql
QTPLUGIN += qavfmediaplayer
QT+= charts

QT += serialport
linux: QT += dbus

INCLUDEPATH += $$PWD/src/qmdnsengine/src/include

#QMAKE_CXXFLAGS += -Werror=suggest-override
