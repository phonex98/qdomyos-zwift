#include "virtualdevice.h"
#include <QBluetoothLocalDevice>
#include <QDebug>
#include <QLowEnergyController>
#include <QLowEnergyService>

virtualdevice::virtualdevice(QObject *parent)
    : QObject{parent}
{

}

virtualdevice::~virtualdevice() {
    qDebug() << "Deleting virtual device";
}

// BLUETOOTH_CONNECT only: it is what reading the adapter and the GATT server need. BLUETOOTH_SCAN may still be
// denied with it granted (Don't allow on the first request at start, Allow on the next one): then the scan asks
// for it again by itself (qt-patches/android/5.15.0/0006). Below Android 12 the permission does not exist and
// would read as denied.
bool virtualdevice::bluetoothPermissionDenied() {
    return false;
}

// Without an adapter (Android emulators, Waydroid) the GATT server cannot open and Android aborts QZ,
// so a virtual device then runs as with virtual_device_bluetooth off. Also used by bluetooth.cpp.
// Without the permission the adapter cannot be used either, and allDevices() must not be called: it reads
// the name and the address of the adapter, both throw a SecurityException, and Qt 5 leaves it pending,
// so the next JNI call aborts QZ (QTBUG-122135, fixed in Qt 6.7.1).
bool virtualdevice::noBluetoothAdapter() {
#if !defined(WIN32)
    return bluetoothPermissionDenied() || QBluetoothLocalDevice::allDevices().isEmpty();
#else
    return false;
#endif
}

QString virtualdevice::nameOnAir(const QString &name) {
    return name;
}

bool virtualdevice::waitForClose(QLowEnergyController *controller, const std::function<void()> &next) {
    Q_UNUSED(controller)
    Q_UNUSED(next)
    return false;
}

void virtualdevice::followApps(const QList<QLowEnergyService *> &services) {
    Q_UNUSED(services)
}
