#include "localipaddress.h"
#include <QElapsedTimer>
#include <QMutex>
#include <QMutexLocker>
#include <QNetworkInterface>

namespace {

QList<QNetworkInterface> cachedInterfaces() {
    // The mDNS responder can ask for the local address thousands of times per
    // second. QNetworkInterface::allInterfaces() performs a netlink query on
    // Android, so keep the result briefly instead of rebuilding it per query.
    static QMutex mutex;
    static QElapsedTimer refreshTimer;
    static QList<QNetworkInterface> interfaces;

    QMutexLocker locker(&mutex);
    if (!refreshTimer.isValid() || refreshTimer.elapsed() >= 1000) {
        interfaces = QNetworkInterface::allInterfaces();
        refreshTimer.restart();
    }
    return interfaces;
}

// Best guess of our own IPv4 when there is no peer address to match against.
// Interfaces are scored by type so that virtual adapters (VirtualBox host-only,
// VPNs, ...) don't win over the real Wi-Fi/Ethernet one.
QHostAddress bestLocalIPv4(const QList<QNetworkInterface> &interfaces) {
    QHostAddress best;
    int bestScore = -1;

    for (const QNetworkInterface &networkInterface : interfaces) {
        const auto flags = networkInterface.flags();
        if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::IsRunning) ||
            flags.testFlag(QNetworkInterface::IsLoopBack)) {
            continue;
        }

        int score;
        switch (networkInterface.type()) {
        case QNetworkInterface::Wifi:
            score = 3;
            break;
        case QNetworkInterface::Ethernet:
            score = 2;
            break;
        case QNetworkInterface::Virtual:
            score = 0;
            break;
        default:
            score = 1;
            break;
        }

        const auto entries = networkInterface.addressEntries();
        for (const QNetworkAddressEntry &entry : entries) {
            const QHostAddress address = entry.ip();
            if (address.protocol() != QAbstractSocket::IPv4Protocol || address.isLoopback() ||
                address.isLinkLocal()) {
                continue;
            }
            if (score > bestScore) {
                bestScore = score;
                best = address;
            }
        }
    }
    return best;
}

} // namespace

QHostAddress localipaddress::getIP(const QHostAddress &srcAddress) {
    // Attempt to find the interface that corresponds with the provided
    // address and determine this device's address from the interface
    const auto interfaces = cachedInterfaces();

    if(!srcAddress.isNull()) {
        for (const QNetworkInterface &networkInterface : interfaces) {
            // Same gate as bestLocalIPv4(). A disconnected adapter keeps its APIPA
            // entry, and Wi-Fi Direct/VPN adapters are down but still enumerated;
            // answering an mDNS query with one of those addresses hands the client
            // an address it can never reach, which reads as "connecting" forever.
            const auto flags = networkInterface.flags();
            if (!flags.testFlag(QNetworkInterface::IsUp) || !flags.testFlag(QNetworkInterface::IsRunning) ||
                flags.testFlag(QNetworkInterface::IsLoopBack)) {
                continue;
            }
            const auto entries = networkInterface.addressEntries();
            for (const QNetworkAddressEntry &entry : entries) {
                if (srcAddress.isInSubnet(entry.ip(), entry.prefixLength())) {
                    for (const QNetworkAddressEntry &newEntry : entries) {
                        QHostAddress address = newEntry.ip();
                        if (address.protocol() == QAbstractSocket::IPv4Protocol && !address.isLoopback() &&
                            !address.isLinkLocal()) {
                            qDebug() << "getIP" << address;
                            return address;
                        }
                    }
                }
            }
        }
    }

    // Fallback to the cached interface list when Android Wi-Fi has no IPv4.
    const QHostAddress fallback = bestLocalIPv4(interfaces);
    qDebug() << "getIP fallback" << fallback;
    return fallback;
}

QList<QHostAddress> localipaddress::allIPv4() {
    QList<QHostAddress> addresses;
    const QHostAddress localhost = QHostAddress(QHostAddress::LocalHost);
    for (const QHostAddress &address : QNetworkInterface::allAddresses()) {
        if (address.protocol() == QAbstractSocket::IPv4Protocol && address != localhost) {
            addresses.append(address);
        }
    }
    return addresses;
}
