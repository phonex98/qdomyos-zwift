#ifndef BLUEZADVERTISEMENT_H
#define BLUEZADVERTISEMENT_H

#include <QDBusAbstractAdaptor>
#include <QObject>
#include <QStringList>

class QLowEnergyAdvertisingData;
class QLowEnergyAdvertisingParameters;
class QLowEnergyController;

/**
 * @brief Advertises a Qt peripheral through BlueZ on Linux.
 * Qt 5 sends the legacy advertising commands straight to the adapter. On a Bluetooth 5 adapter Linux itself uses the
 * extended ones, and an adapter that got one kind refuses the other until it is reset ("failed with status 12").
 * So BlueZ does the advertising there, and Qt keeps serving the apps that connect.
 */
class BluezAdvertisement : public QObject {
    Q_OBJECT
  public:
    explicit BluezAdvertisement(QObject *parent = nullptr);
    ~BluezAdvertisement() override;

    // True when Linux uses the extended commands on this adapter, so that those of Qt fail
    static bool needed();

    // Replaces controller->startAdvertising()
    void start(QLowEnergyController *controller, const QLowEnergyAdvertisingParameters &parameters,
               const QLowEnergyAdvertisingData &data);
    void stop();

  private:
    QObject *m_exported = nullptr;
    QString m_path;
};

// What BlueZ reads from the app, see org.bluez.LEAdvertisement
class BluezAdvertisementAdaptor : public QDBusAbstractAdaptor {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.LEAdvertisement1")
    Q_PROPERTY(QString Type READ type CONSTANT)
    Q_PROPERTY(QStringList ServiceUUIDs READ serviceUuids CONSTANT)
    Q_PROPERTY(QString LocalName READ localName CONSTANT)
    Q_PROPERTY(bool Discoverable READ discoverable CONSTANT)
  public:
    BluezAdvertisementAdaptor(QObject *parent, const QString &localName, const QStringList &serviceUuids)
        : QDBusAbstractAdaptor(parent), m_localName(localName), m_serviceUuids(serviceUuids) {}
    QString type() const { return QStringLiteral("peripheral"); }
    QStringList serviceUuids() const { return m_serviceUuids; }
    QString localName() const { return m_localName; }
    bool discoverable() const { return true; }

  public slots:
    Q_NOREPLY void Release();

  private:
    QString m_localName;
    QStringList m_serviceUuids;
};

#endif // BLUEZADVERTISEMENT_H
