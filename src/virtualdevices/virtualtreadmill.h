#ifndef VIRTUALTREADMILL_H
#define VIRTUALTREADMILL_H

#include <QObject>

#include <QtBluetooth/qlowenergyadvertisingdata.h>
#include <QtBluetooth/qlowenergyadvertisingparameters.h>
#include <QtBluetooth/qlowenergycharacteristic.h>
#include <QtBluetooth/qlowenergycharacteristicdata.h>
#include <QtBluetooth/qlowenergycontroller.h>
#include <QtBluetooth/qlowenergydescriptordata.h>
#include <QtBluetooth/qlowenergyservice.h>
#include <QtBluetooth/qlowenergyservicedata.h>
#include <QtCore/qbytearray.h>
#include <QtCore/qcoreapplication.h>

#include <QtCore/qlist.h>
#include <QtCore/qloggingcategory.h>
#include <QtCore/qscopedpointer.h>
#include <QtCore/qtimer.h>
#include "treadmill.h"
#include "devices/dircon/dirconmanager.h"
#include "virtualdevice.h"
#if defined(Q_OS_LINUX)
#include "virtualdevices/bluezadvertisement.h"
#endif

class virtualtreadmill : public virtualdevice {
    Q_OBJECT
  public:
    virtualtreadmill(bluetoothdevice *t, bool noHeartService);
    ~virtualtreadmill() override;
    bool connected() override;
    const DirconManager *dircon() const override { return dirconManager; }
    bool autoInclinationEnabled() { return m_autoInclinationEnabled; }
    void relayEchelonPacket(const QBluetoothUuid &sourceUuid, const QByteArray &value);
    void clearControlPointWrites();

  private:
    QLowEnergyController *leController = nullptr;
    QLowEnergyService *serviceFTMS = nullptr;
    QLowEnergyService *serviceRSC = nullptr;
    QLowEnergyService *serviceHR = nullptr;
    QLowEnergyService *serviceDIS = nullptr;
    QLowEnergyService *serviceWahoo = nullptr;
    QLowEnergyService *serviceEchelon = nullptr;
    QLowEnergyService *serviceEchelonDFU = nullptr;

#if defined(Q_OS_LINUX)
    QLowEnergyService *genericAccessServer = nullptr;
    QLowEnergyService *genericAttributeService = nullptr;
    BluezAdvertisement *bluezAdvertisement = nullptr;
    void startAdvertising(const QLowEnergyAdvertisingParameters &pars,
                          const QLowEnergyAdvertisingData &scanResponse = QLowEnergyAdvertisingData());
#endif       

    QLowEnergyAdvertisingData advertisingData;
    
    QLowEnergyServiceData serviceDataFTMS;
    QLowEnergyServiceData serviceDataRSC;
    QLowEnergyServiceData serviceDataHR;
    QLowEnergyServiceData serviceDataDIS;
    QLowEnergyServiceData serviceDataWahoo;
    QLowEnergyServiceData serviceDataEchelon;
    QLowEnergyServiceData serviceDataEchelonDFU;

#if defined(Q_OS_LINUX)
    QLowEnergyServiceData genericAccessServerData;
    QLowEnergyServiceData genericAttributeServiceData;
#endif      
    
    QTimer treadmillTimer;
    bluetoothdevice *treadMill;

    uint64_t lastSlopeChanged = 0;
    uint64_t lastSpeedChanged = 0;

    CharacteristicWriteProcessor2AD9 *writeP2AD9 = 0;
    CharacteristicNotifier2AD2 *notif2AD2 = 0;
    CharacteristicNotifier2AD9 *notif2AD9 = 0;
    CharacteristicNotifier2A53 *notif2A53 = 0;
    CharacteristicNotifier2ACD *notif2ACD = 0;
    CharacteristicNotifier2A37 *notif2A37 = 0;
    DirconManager *dirconManager = 0;

    bool noHeartService = false;

    bool m_autoInclinationEnabled = false;
    bool forwardControlPointWrites = false;
    bool echelonInitDone = false;
    bool echelonLastRunning = false;
    qint32 echelonLastSpeed = -1;
    int echelonLastInclination = -1;

    bool ftmsServiceEnable();
    bool ftmsTreadmillEnable();
    bool RSCEnable();
    bool garminFootPod() const;
    bool isEchelonVirtualEnabled() const;
    void writeEchelonCharacteristic(const QLowEnergyCharacteristic &characteristic, const QByteArray &value);
    void echelonWriteStatus();
    void echelonWriteSpeed();
    void echelonWriteInclination();
    void echelonWriteRunningState();

  signals:
    void debug(QString string);
    void changeInclination(double grade, double percentage);
    void ftmsCharacteristicChanged(const QLowEnergyCharacteristic &characteristic, const QByteArray &newValue);

  private slots:
    void wahooCharacteristicChanged(const QLowEnergyCharacteristic &characteristic, const QByteArray &newValue);
    void characteristicChanged(const QLowEnergyCharacteristic &characteristic, const QByteArray &newValue);
    void treadmillProvider();
    void reconnect();
    void slopeChanged();
    void dirconChangedInclination(double grade, double percentage);
};

#endif // VIRTUALTREADMILL_H
