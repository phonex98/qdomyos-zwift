#include <gtest/gtest.h>
#include <utility>

#include "Tools/testsettings.h"
#include "characteristics/characteristicnotifier2acd.h"
#include "characteristics/characteristicwriteprocessor2ad9.h"
#include "devices/elliptical.h"
#include "devices/treadmill.h"
#include "devices/horizontreadmill/horizontreadmill.h"

namespace {
class ControlPointTestTreadmill : public treadmill {
  public:
    void changeSpeed(double value) override { receivedSpeed = value; }
    void changeInclination(double grade, double) override { receivedIncline = grade; }
    void start() override { ++startCalls; }
    void stop(bool pause) override { ++stopCalls; treadmill::stop(pause); }
    bool canStartStop() override { return permitsStartStop; }
    double limitedSpeedForTest(double speed) const { return limitToMaxSpeed(speed); }
    void queueStartForTest() { treadmill::start(); }
    int queuedStart() const { return requestStart; }
    int queuedStop() const { return requestStop; }
    int queuedPause() const { return requestPause; }
    void reportSpeed(double speed) { Speed = speed; }
    bool permitsStartStop = true;
    void reportIncline(double value) { Inclination = value; }
    void setStepCountForTest(double steps) { StepCount = steps; }
    void addStepsForTest(double steps) { StepCount += steps; }
    double receivedSpeed = -1;
    double receivedIncline = -100;
    unsigned startCalls = 0;
    unsigned stopCalls = 0;
};

class ControlPointTestElliptical : public elliptical {
  public:
    bool inclinationAvailableByHardware() override { return true; }
    void changeInclination(double grade, double) override { receivedIncline = grade; }
    double receivedIncline = -100;
};

class FtmsTreadmillControlTest : public ::testing::Test {
  protected:
    TestSettings settings{QStringLiteral("QZTests"), QStringLiteral("FtmsTreadmillControl")};
    ControlPointTestTreadmill treadmill;
    CharacteristicWriteProcessor2AD9 processor{1, 0, &treadmill, nullptr};
    void SetUp() override {
        settings.qsettings.clear(); // a previous run leaves its values on disk
        settings.activate();
    }
};
} // namespace

TEST_F(FtmsTreadmillControlTest, DecodesSpeedTargetsAcrossHighBitByteBoundaries) {
    struct Example {
        const char *packet;
        double speed;
    };
    for (const auto &example : {Example{"027800", 1.2}, Example{"028200", 1.3}, Example{"02c800", 2.0},
                                Example{"020401", 2.6}, Example{"025807", 18.8}}) {
        QByteArray reply;
        ASSERT_EQ(processor.writeProcess(0x2AD9, QByteArray::fromHex(example.packet), reply), CP_OK);
        EXPECT_DOUBLE_EQ(treadmill.receivedSpeed, example.speed) << example.packet;
    }
}

TEST_F(FtmsTreadmillControlTest, LimitsTheSpeedSentToTheBelt) {
    EXPECT_DOUBLE_EQ(treadmill.limitedSpeedForTest(20.5), 20.0); // the default limit
    EXPECT_DOUBLE_EQ(treadmill.limitedSpeedForTest(12.0), 12.0);
    EXPECT_DOUBLE_EQ(treadmill.limitedSpeedForTest(-1), -1); // no request
    settings.qsettings.setValue(QZSettings::treadmill_speed_max, 10.0);
    EXPECT_DOUBLE_EQ(treadmill.limitedSpeedForTest(12.0), 10.0);
}

TEST_F(FtmsTreadmillControlTest, DecodesSignedInclineAndHighBitPositiveTargets) {
    struct Example {
        const char *packet;
        double incline;
    };
    for (const auto &example : {Example{"03c4ff", -6}, Example{"03f6ff", -1}, Example{"030000", 0},
                                Example{"038200", 13}, Example{"039600", 15}}) {
        QByteArray reply;
        ASSERT_EQ(processor.writeProcess(0x2AD9, QByteArray::fromHex(example.packet), reply), CP_OK);
        EXPECT_DOUBLE_EQ(treadmill.receivedIncline, example.incline) << example.packet;
    }
}

TEST_F(FtmsTreadmillControlTest, SharedProcessorPreservesStartForwardingAndQueuesStopOnce) {
    QList<QByteArray> forwarded;
    QObject::connect(&processor, &CharacteristicWriteProcessor2AD9::ftmsCharacteristicChanged,
                     [&forwarded](const QLowEnergyCharacteristic &, const QByteArray &data) {
                         forwarded.append(data);
                     });
    for (const char *packet : {"00", "07", "0801"}) {
        const QByteArray data = QByteArray::fromHex(packet);
        QByteArray reply;
        ASSERT_EQ(processor.writeProcess(0x2AD9, data, reply), CP_OK);
        ASSERT_FALSE(forwarded.isEmpty());
        EXPECT_EQ(forwarded.last(), data);
        EXPECT_EQ(reply, QByteArray::fromHex("80") + data.left(1) + QByteArray::fromHex("01"));
    }
    EXPECT_EQ(forwarded.size(), 3);
    EXPECT_EQ(treadmill.startCalls, 0u);
    EXPECT_EQ(treadmill.stopCalls, 1u);
    EXPECT_EQ(treadmill.queuedStop(), 1);
    EXPECT_EQ(treadmill.queuedPause(), -1);
}

TEST_F(FtmsTreadmillControlTest, PauseThenFinishCancelsPendingStartAtRestAndWhileMoving) {
    for (double speed : {1.0, 0.0}) {
        treadmill.reportSpeed(speed);
        treadmill.queueStartForTest();
        QByteArray reply;
        ASSERT_EQ(processor.writeProcess(0x2AD9, QByteArray::fromHex("0802"), reply), CP_OK);
        EXPECT_EQ(reply, QByteArray::fromHex("800801"));
        EXPECT_EQ(treadmill.queuedStart(), -1);
        EXPECT_EQ(treadmill.queuedStop(), 1);
        EXPECT_EQ(treadmill.queuedPause(), 1);
        reply.clear();
        ASSERT_EQ(processor.writeProcess(0x2AD9, QByteArray::fromHex("0801"), reply), CP_OK);
        EXPECT_EQ(reply, QByteArray::fromHex("800801"));
        EXPECT_EQ(treadmill.queuedStop(), 1);
        EXPECT_EQ(treadmill.queuedPause(), -1);
    }
    EXPECT_EQ(treadmill.stopCalls, 4u);
    EXPECT_EQ(treadmill.startCalls, 0u);
}

TEST_F(FtmsTreadmillControlTest, RejectsMalformedStopAndUnsupportedControl) {
    unsigned forwarded = 0;
    QObject::connect(&processor, &CharacteristicWriteProcessor2AD9::ftmsCharacteristicChanged,
                     [&forwarded](const QLowEnergyCharacteristic &, const QByteArray &) { ++forwarded; });
    treadmill.queueStartForTest();
    for (const char *packet : {"08", "0800", "0803", "080100"}) {
        QByteArray reply;
        ASSERT_EQ(processor.writeProcess(0x2AD9, QByteArray::fromHex(packet), reply), CP_OK);
        EXPECT_EQ(reply, QByteArray::fromHex("800803"));
        EXPECT_EQ(treadmill.queuedStop(), -1);
        EXPECT_EQ(treadmill.queuedStart(), 1);
    }
    treadmill.permitsStartStop = false;
    QByteArray reply;
    ASSERT_EQ(processor.writeProcess(0x2AD9, QByteArray::fromHex("0801"), reply), CP_OK);
    EXPECT_EQ(reply, QByteArray::fromHex("800802"));
    EXPECT_EQ(treadmill.stopCalls, 0u);
    EXPECT_EQ(forwarded, 0u);
}

TEST_F(FtmsTreadmillControlTest, DuplicateFinishLeavesSingleStopPending) {
    for (int i = 0; i < 2; ++i) {
        QByteArray reply;
        ASSERT_EQ(processor.writeProcess(0x2AD9, QByteArray::fromHex("0801"), reply), CP_OK);
        EXPECT_EQ(reply, QByteArray::fromHex("800801"));
        EXPECT_EQ(treadmill.queuedStop(), 1);
        EXPECT_EQ(treadmill.queuedPause(), -1);
        EXPECT_EQ(treadmill.queuedStart(), -1);
    }
}

TEST_F(FtmsTreadmillControlTest, SharedDecoderPreservesEllipticalInclineRouting) {
    ControlPointTestElliptical elliptical;
    CharacteristicWriteProcessor2AD9 ellipticalProcessor(1, 0, &elliptical, nullptr);
    for (const auto &example : {std::pair<const char *, double>{"030a00", 1},
                                {"038200", 13}, {"03c4ff", -6}}) {
        QByteArray reply;
        ASSERT_EQ(ellipticalProcessor.writeProcess(0x2AD9, QByteArray::fromHex(example.first), reply), CP_OK);
        EXPECT_DOUBLE_EQ(elliptical.receivedIncline, example.second);
    }
}

TEST_F(FtmsTreadmillControlTest, PreservesDeclineInVirtualTreadmillTelemetry) {
    settings.qsettings.setValue(QZSettings::bike_cadence_sensor, false);
    settings.qsettings.setValue(QZSettings::real_inclination_to_virtual_treamill_bridge, false);
    CharacteristicNotifier2ACD notifier(&treadmill);
    for (double incline : {-6.0, -1.0, 0.0, 1.0, 15.0}) {
        treadmill.reportIncline(incline);
        QByteArray packet;
        ASSERT_EQ(notifier.notify(packet), CN_OK);
        // FTMS Treadmill Data: flags, speed, average speed (bit 1), total distance (bit 2, 3 bytes), inclination (bit 3)
        const uint8_t *data = reinterpret_cast<const uint8_t *>(packet.constData());
        ASSERT_TRUE(data[0] & 0x08);
        const int offset = 4 + ((data[0] & 0x02) ? 2 : 0) + ((data[0] & 0x04) ? 3 : 0);
        ASSERT_GT(packet.size(), offset + 1);
        EXPECT_DOUBLE_EQ(int16_t(data[offset] | (data[offset + 1] << 8)) / 10.0, incline);
    }
}

TEST_F(FtmsTreadmillControlTest, NewWorkoutStartsStepCountAtZero) {
    treadmill.setStepCountForTest(120.0);
    EXPECT_DOUBLE_EQ(treadmill.currentStepCount().value(), 120.0);

    // A new workout should start at zero even when the device stays connected.
    treadmill.clearStats();
    EXPECT_DOUBLE_EQ(treadmill.currentStepCount().value(), 0.0);

    // Cadence-based steps must continue accumulating from the new session offset.
    treadmill.addStepsForTest(15.0);
    EXPECT_DOUBLE_EQ(treadmill.currentStepCount().value(), 15.0);

    treadmill.clearStats();
    EXPECT_DOUBLE_EQ(treadmill.currentStepCount().value(), 0.0);
    treadmill.addStepsForTest(8.0);
    EXPECT_DOUBLE_EQ(treadmill.currentStepCount().value(), 8.0);
}

TEST_F(FtmsTreadmillControlTest, AdvertisesBroadVirtualFtmsRangesWithoutIdleStop) {
    treadmill.stopWhenIdle();
    EXPECT_EQ(treadmill.stopCalls, 0u);
    const auto control = treadmill.virtualTreadmillControl();
    EXPECT_TRUE(control.enabled);
    EXPECT_EQ(control.speedRange, QByteArray::fromHex("000088130a00"));
    EXPECT_EQ(control.inclineRange, QByteArray::fromHex("0cfef4010100"));
}

// Exercise the actual guard shared by physical speed and incline commands.
class DomyosTcFtmsControlTestAccess {
  public:
    static void select(horizontreadmill &device, bool domyosTc) { device.domyos_tc_treadmill = domyosTc; }
    static void requested(horizontreadmill &device) { device.domyos_tc_ftms_control_requested = true; }
    static bool needsPreamble(horizontreadmill &device) { return device.domyosTcNeedsFtmsPreamble(); }
    static void report(horizontreadmill &device, double machine, double displayed) {
        device.rawSpeed = machine;
        device.Speed = displayed;
    }
    static void disconnect(horizontreadmill &device) {
        device.controllerStateChanged(QLowEnergyController::UnconnectedState);
    }
};

TEST(DomyosTcFtmsControl, FirstTargetAndReconnectRequirePreambleEvenWhenMoving) {
    horizontreadmill device(false, false);
    DomyosTcFtmsControlTestAccess::select(device, true);
    DomyosTcFtmsControlTestAccess::report(device, 8, 8);
    EXPECT_TRUE(DomyosTcFtmsControlTestAccess::needsPreamble(device));
    DomyosTcFtmsControlTestAccess::requested(device);
    EXPECT_FALSE(DomyosTcFtmsControlTestAccess::needsPreamble(device));
    DomyosTcFtmsControlTestAccess::disconnect(device);
    EXPECT_TRUE(DomyosTcFtmsControlTestAccess::needsPreamble(device));
    DomyosTcFtmsControlTestAccess::requested(device);
    EXPECT_FALSE(DomyosTcFtmsControlTestAccess::needsPreamble(device));
}

TEST(DomyosTcFtmsControl, UsesPhysicalSpeedNotExternalSensorSpeed) {
    horizontreadmill device(false, false);
    DomyosTcFtmsControlTestAccess::select(device, true);
    DomyosTcFtmsControlTestAccess::requested(device);
    DomyosTcFtmsControlTestAccess::report(device, 0, 8);
    EXPECT_TRUE(DomyosTcFtmsControlTestAccess::needsPreamble(device));
    DomyosTcFtmsControlTestAccess::report(device, 8, 0);
    EXPECT_FALSE(DomyosTcFtmsControlTestAccess::needsPreamble(device));
}

TEST(DomyosTcFtmsControl, OtherModelsKeepLegacyPreambleDecision) {
    horizontreadmill device(false, false);
    DomyosTcFtmsControlTestAccess::select(device, false);
    DomyosTcFtmsControlTestAccess::requested(device);
    for (double machine : {0.0, 8.0}) {
        DomyosTcFtmsControlTestAccess::report(device, machine, machine);
        EXPECT_TRUE(DomyosTcFtmsControlTestAccess::needsPreamble(device));
    }
}

TEST(TreadmillStepCountTest, SpeedDerivedWalkingCadenceIsAlreadyStepsPerMinute) {
    EXPECT_NEAR(treadmill::stepCountIncrement(2.0, 45.9, 61000, 1.0, true), 46.665, 1e-9);
    EXPECT_NEAR(treadmill::stepCountIncrement(2.0, 45.9, 61000, 1.0), 93.33, 1e-9);
    EXPECT_NEAR(treadmill::stepCountIncrement(2.0, 45.9, 180000, 1.48, true), 203.796, 1e-9);
}

TEST(TreadmillStepCountTest, SpeedDerivedRunningAndExternalSensorThresholds) {
    EXPECT_DOUBLE_EQ(treadmill::stepCountIncrement(7.0, 110, 60000, 1, true), 110);
    EXPECT_DOUBLE_EQ(treadmill::stepCountIncrement(7.0, 110, 60000, 1), 220);
    EXPECT_DOUBLE_EQ(treadmill::stepCountIncrement(7.0, 120, 60000, 1), 120);
    EXPECT_DOUBLE_EQ(treadmill::stepCountIncrement(6.0, 59, 60000, 1), 118);
    EXPECT_DOUBLE_EQ(treadmill::stepCountIncrement(6.0, 60, 60000, 1), 60);
    EXPECT_DOUBLE_EQ(treadmill::stepCountIncrement(0, 45, 60000, 1), 45);
    EXPECT_DOUBLE_EQ(treadmill::stepCountIncrement(2, 0, 60000, 1, true), 0);
}
