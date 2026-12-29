#include "virtualdevices/bluezadvertisement.h"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDebug>
#include <QPointer>
#include <QtBluetooth/qbluetoothlocaldevice.h>
#include <QtBluetooth/qlowenergyadvertisingdata.h>
#include <QtBluetooth/qlowenergyadvertisingparameters.h>
#include <QtBluetooth/qlowenergycontroller.h>

class QLowEnergyControllerPrivate;

namespace {
const QString bluezService = QStringLiteral("org.bluez");
const QString managerInterface = QStringLiteral("org.bluez.LEAdvertisingManager1");

// The adapter Qt uses: its default one
QString adapterPath() {
    const QString address = QBluetoothLocalDevice().address().toString();
    for (int i = 0; i < 10; ++i) {
        const QString path = QStringLiteral("/org/bluez/hci%1").arg(i);
        QDBusInterface adapter(bluezService, path, QStringLiteral("org.bluez.Adapter1"), QDBusConnection::systemBus());
        if (adapter.isValid() && adapter.property("Address").toString() == address)
            return path;
    }
    return QString();
}

// Reads the private QLowEnergyController::d_ptr: an explicit instantiation may name private members
using ControllerPrivatePointer = QLowEnergyControllerPrivate *QLowEnergyController::*;
ControllerPrivatePointer controllerPrivate();
template <ControllerPrivatePointer Member> struct ReadPrivate {
    friend ControllerPrivatePointer controllerPrivate() { return Member; }
};
template struct ReadPrivate<&QLowEnergyController::d_ptr>;

// Qt stops accepting connections when its own advertising fails: keep the failure from it.
// Its private class is a QObject (first base), and the parent of the advertiser it has just created
void ignoreAdvertisingErrors(QLowEnergyController *controller) {
    QObject *priv = reinterpret_cast<QObject *>(controller->*controllerPrivate());
    const QObjectList children = priv->children();
    for (QObject *child : children) {
        if (child->inherits("QLeAdvertiser"))
            QObject::disconnect(child, nullptr, priv, nullptr);
    }
}
} // namespace

void BluezAdvertisementAdaptor::Release() { qDebug() << "BlueZ ended the advertising of" << m_localName; }

BluezAdvertisement::BluezAdvertisement(QObject *parent) : QObject(parent) {}

BluezAdvertisement::~BluezAdvertisement() { stop(); }

bool BluezAdvertisement::needed() {
    const QString path = adapterPath();
    if (path.isEmpty())
        return false;
    QDBusInterface manager(bluezService, path, managerInterface, QDBusConnection::systemBus());
    // BlueZ lists the 1M, 2M and coded channels only for an adapter with the extended commands
    return manager.isValid() && !manager.property("SupportedSecondaryChannels").toStringList().isEmpty();
}

void BluezAdvertisement::start(QLowEnergyController *controller, const QLowEnergyAdvertisingParameters &parameters,
                               const QLowEnergyAdvertisingData &data) {
    stop();

    static int count = 0; // BlueZ may still hold the previous path
    m_path = QStringLiteral("/org/qdomyoszwift/advertisement%1").arg(count++);

    QStringList uuids;
    const QList<QBluetoothUuid> services = data.services();
    for (const QBluetoothUuid &uuid : services)
        uuids << uuid.toString(QUuid::WithoutBraces);

    m_exported = new QObject(this);
    new BluezAdvertisementAdaptor(m_exported, data.localName(), uuids);
    QDBusConnection bus = QDBusConnection::systemBus();
    if (!bus.registerObject(m_path, m_exported, QDBusConnection::ExportAdaptors))
        qDebug() << "BlueZ advertising: can't export" << m_path << bus.lastError().message();

    QDBusMessage call = QDBusMessage::createMethodCall(bluezService, adapterPath(), managerInterface,
                                                       QStringLiteral("RegisterAdvertisement"));
    call << QVariant::fromValue(QDBusObjectPath(m_path)) << QVariantMap();
    // Not blocking: BlueZ reads the properties above before it answers. stop() deletes the watcher with its parent
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(call), m_exported);
    const QPointer<QLowEnergyController> server(controller);
    connect(watcher, &QDBusPendingCallWatcher::finished, this,
            [server, parameters, data](QDBusPendingCallWatcher *finished) {
                const QDBusPendingReply<> reply = *finished;
                finished->deleteLater();
                if (!server)
                    return;
                // This makes Qt listen for the apps. Not earlier: if its commands come first, the adapter refuses
                // those of BlueZ instead
                server->startAdvertising(parameters, data);
                if (reply.isError()) {
                    qDebug() << "BlueZ refused to advertise" << data.localName() << reply.error().name()
                             << reply.error().message();
                    return;
                }
                qDebug() << "BlueZ advertises" << data.localName();
                ignoreAdvertisingErrors(server);
            });
}

void BluezAdvertisement::stop() {
    if (!m_exported)
        return;
    QDBusConnection bus = QDBusConnection::systemBus();
    QDBusMessage call = QDBusMessage::createMethodCall(bluezService, adapterPath(), managerInterface,
                                                       QStringLiteral("UnregisterAdvertisement"));
    call << QVariant::fromValue(QDBusObjectPath(m_path));
    bus.send(call);
    bus.unregisterObject(m_path);
    delete m_exported;
    m_exported = nullptr;
}
