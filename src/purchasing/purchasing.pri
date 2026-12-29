QT += quick qml quickcontrols2

SOURCES += \
    $$PWD/qmltypes/inappproductqmltype.cpp \
    $$PWD/qmltypes/inappstoreqmltype.cpp \
    $$PWD/inapp/inappproduct.cpp \
    $$PWD/inapp/inapppurchasebackend.cpp \
    $$PWD/inapp/inappstore.cpp \
    $$PWD/inapp/inapptransaction.cpp

HEADERS += \
    $$PWD/qmltypes/inappproductqmltype.h \
    $$PWD/qmltypes/inappstoreqmltype.h \
    $$PWD/inapp/inappproduct.h \
    $$PWD/inapp/inapppurchasebackend.h \
    $$PWD/inapp/inappstore.h \
    $$PWD/inapp/inapptransaction.h
