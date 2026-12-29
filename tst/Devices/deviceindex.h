#pragma once

#include <vector>
#include <QMap>
#include <QString>

/**
 * @brief Provides an index of test data for supported devices.
 */
class DeviceIndex
{
    static std::vector<QString> allDevices;
    static QMap<QString, QString> allIdentifiers;

    /**
     * @brief Adds a device variant to the index.
     * @param name The friendly name of the device variant.
     * @param identifier The programmatic identifier of the device variant. This should be a valid C++ variable name.
     * @return
     */
    static const QString AddDevice(const QString& name, const QString& identifier);

    DeviceIndex();
public:

    /**
     * @brief Returns a vector of the device friendly name constants.
     * @return
     */
    static const std::vector<QString> DeviceNames() {
        return allDevices;
    }

    /**
     * @brief Gets the identifier for the specified friendly name.
     * @param deviceName
     * @return
     */
    static const QString Identifier(const QString& deviceName);

#define DEFINE_DEVICE(ProductKey, ProductName) static const QString ProductKey;


    DEFINE_DEVICE(ApexBike, "Apex Bike");
    DEFINE_DEVICE(AntBike, "Ant Bike");
    DEFINE_DEVICE(BKoolBike, "BKool Bike");
    DEFINE_DEVICE(CSafeRower, "CSafe Rower");
    DEFINE_DEVICE(CSCBike_Named, "CSC Bike (Named)");
    DEFINE_DEVICE(CSCSpeedBike, "CSC Speed Sensor Bike");
    DEFINE_DEVICE(CSCBike, "CSC Bike");
    DEFINE_DEVICE(Chronobike, "Chronobike");
    DEFINE_DEVICE(ComputrainerBike, "Computrainer Bike");
    DEFINE_DEVICE(Concept2SkiErg, "Concept2 Ski Erg");
    DEFINE_DEVICE(CyclopsPhantomBike, "Cyclops Phantom Bike");
    DEFINE_DEVICE(DynamaxSprintFTMSBike, "Dynamax Sprint FTMS Bike");
    DEFINE_DEVICE(DomyosBike, "Domyos Bike");
    DEFINE_DEVICE(DomyosRower, "Domyos Rower");
    DEFINE_DEVICE(EchelonConnectSportBike, "Echelon Connect Sport Bike");
    DEFINE_DEVICE(EchelonRower, "Echelon Rower");
    DEFINE_DEVICE(EliteSterzoSmart, "Elite Sterzo Smart");
    DEFINE_DEVICE(FTMSAccessory, "FTMS Accessory");
    DEFINE_DEVICE(FTMSBikeHammer, "FTMS Bike Hammer 64123");
    DEFINE_DEVICE(FTMSBikeIConsole, "FTMS Bike IConsole");
    DEFINE_DEVICE(FTMSBikeHammerRacerS, "FTMS Bike Hammer Racer S");
    DEFINE_DEVICE(FTMSBikeHS5000L, "FTMS Bike HS-5000L");
    DEFINE_DEVICE(FTMSBikePooboo, "FTMS Bike Pooboo");
    DEFINE_DEVICE(FTMSBike, "FTMS Bike");
    DEFINE_DEVICE(FTMSBike2, "FTMS Bike 2");
    DEFINE_DEVICE(FTMSBike3, "FTMS Bike 3");
    DEFINE_DEVICE(FTMSBikeHorizon5R, "FTMS Bike Horizon 5.0R");
    DEFINE_DEVICE(FTMSKICKRCORE, "FTMS KICKR CORE");
    DEFINE_DEVICE(FTMSRower, "FTMS Rower");
    DEFINE_DEVICE(FakeBike, "Fake Bike");
    DEFINE_DEVICE(FakeRower, "Fake Rower");
    DEFINE_DEVICE(FakeTreadmill, "Fake Treadmill");
    DEFINE_DEVICE(FitPlusBike_MRK_NoSettings, "FitPlus Bike (MRK, no settings)");
    DEFINE_DEVICE(FitPlusRower_MRK_R28, "FitPlus Rower (Merach R28)");
    DEFINE_DEVICE(FitPlusRower_MRK_R02, "FitPlus Rower (Merach R02)");
    DEFINE_DEVICE(FitPlusF5, "FitPlus F5");
    DEFINE_DEVICE(FitPlusVirtufitEtappeX100, "FitPlus VirtuFit Etappe 2.0i (X100)");
    DEFINE_DEVICE(FlywheelBike, "Flywheel Bike");
    DEFINE_DEVICE(FlywheelLifeFitnessIC8, "Flywheel Life Fitness IC8");
    DEFINE_DEVICE(FlywheelTomahawkIC7, "Flywheel Tomahawk IC7");
    DEFINE_DEVICE(HorizonGR7Bike, "Horizon GR7 Bike");
    DEFINE_DEVICE(HorizonTreadmill_AdidasFTMS, "Horizon Treadmill (Adidas FTMS)");
    DEFINE_DEVICE(HorizonTreadmill_Bodytone, "Horizon Treadmill (Bodytone)");
    DEFINE_DEVICE(HorizonTreadmill_DomyosTC, "Horizon Treadmill (Domyos TC)");
    DEFINE_DEVICE(HorizonTreadmill_Sportstech, "Horizon Treadmill (Sportstech)");
    DEFINE_DEVICE(HorizonTreadmill_UrevoS2, "Horizon Treadmill (Urevo SpaceWalk S2)");
    DEFINE_DEVICE(HorizonTreadmill, "Horizon Treadmill");
    DEFINE_DEVICE(InspireBike, "Inspire Bike");
    DEFINE_DEVICE(KeepBike, "Keep Bike");
    DEFINE_DEVICE(KettlerClassicBike, "Kettler Classic Bike");
    DEFINE_DEVICE(KettlerCoachRower, "Kettler Coach S Rower");
    DEFINE_DEVICE(KingsmithFTMSTreadmill, "Kingsmith FTMS Treadmill");
    DEFINE_DEVICE(KingsmithHDFTMSTreadmill, "Kingsmith KS-HD FTMS Treadmill");
    DEFINE_DEVICE(KingsmithFTMSBike, "Kingsmith FTMS Bike");
    DEFINE_DEVICE(KingsmithFTMSRower, "Kingsmith FTMS Rower");
    DEFINE_DEVICE(M3IBike, "M3I Bike");
    DEFINE_DEVICE(MCFBike, "MCF Bike");
    DEFINE_DEVICE(MepanelBike, "Mepanel Bike");
    DEFINE_DEVICE(NPECableBike, "NPE Cable Bike");
    DEFINE_DEVICE(NPECableBike_Excluding_FlywheelLifeFitnessIC8, "NPECable Bike (excluding Flywheel Life Fitness IC8)");
    DEFINE_DEVICE(NautilusBike, "Nautilus Bike");
    DEFINE_DEVICE(NordictrackIFitADBBike, "Nordictrack IFit ADB Bike");
    DEFINE_DEVICE(PafersBike, "Pafers Bike");
    DEFINE_DEVICE(PitpatBike, "Pitpat Bike");
    DEFINE_DEVICE(ProFormRower, "ProForm Rower");
    DEFINE_DEVICE(ProFormWifiBike, "ProForm Wifi Bike");
    DEFINE_DEVICE(ProFormTelnetBike, "ProForm Telnet Bike");
    DEFINE_DEVICE(ProformBike, "Proform Bike");
    DEFINE_DEVICE(RenphoBike_ToorxFTMS, "Renpho Bike (Toorx FTMS)");
    DEFINE_DEVICE(RenphoBike, "Renpho Bike");
    DEFINE_DEVICE(RenphoBike2, "Renpho Bike 2");
    DEFINE_DEVICE(Schwinn170Bike, "Schwinn 170 Bike");
    DEFINE_DEVICE(SchwinnIC4Bike, "Schwinn IC4 Bike");
    DEFINE_DEVICE(SkandikaWiryBike, "Skandika Wiry Bike");
    DEFINE_DEVICE(SmartRowRower, "Smart Row Rower");
    DEFINE_DEVICE(SnodeBikeFS, "Snode Bike FS");
    DEFINE_DEVICE(SoleBike, "Sole Bike");
    DEFINE_DEVICE(SoleFTMSTreadmillModels, "Sole FTMS Treadmill Models");
    DEFINE_DEVICE(SoleFTMSBikeModels, "Sole FTMS Bike Models");
    DEFINE_DEVICE(SoleFTMSRower, "Sole FTMS Rower");
    DEFINE_DEVICE(SportsPlusBike, "Sports Plus Bike");
    DEFINE_DEVICE(SportsPlusRower, "Sports Plus Rower");
    DEFINE_DEVICE(SportsTechBike, "Sports Tech Bike");
    DEFINE_DEVICE(StagesBike_Assioma_PowerSensorDisabled, "Stages Bike (Assioma / Power Sensor disabled)");
    DEFINE_DEVICE(StagesBike, "Stages Bike");
    DEFINE_DEVICE(StagesPowerBike, "Stages Power Bike");
    DEFINE_DEVICE(StrydeRunTreadmill_PowerSensor, "StrydeRun Treadmill / Power Sensor");
    DEFINE_DEVICE(StrydeRunTreadmill_PowerSensor2, "StrydeRun Treadmill / Power Sensor 2");
    DEFINE_DEVICE(TacxNeoBike, "Tacx Neo Bike");
    DEFINE_DEVICE(TacxNeo2Bike, "Tacx Neo 2 Bike");
    DEFINE_DEVICE(BodySculpture203, "Body Sculpture BC7330G");
    DEFINE_DEVICE(ToorxAppGateUSBBike_EnabledInSettings, "Toorx AppGate USB Bike (Enabled in settings)");
    DEFINE_DEVICE(ToorxAppGateUSBBike, "Toorx AppGate USB Bike");
    DEFINE_DEVICE(TrixterXDreambike, "Trixter X-Dream Bike");
    DEFINE_DEVICE(UltrasportBike, "Ultrasport Bike");
    DEFINE_DEVICE(XcxBike, "XCX Bike");
    DEFINE_DEVICE(VolavaBike, "Volava Bike");
    DEFINE_DEVICE(VolavaFTMSBike, "Volava FTMS Bike");
    DEFINE_DEVICE(BodytoneActiveBike, "Bodytone Active Bike");
    DEFINE_DEVICE(BodyBikeSmartPlus, "BODY BIKE Smart+");
    DEFINE_DEVICE(MyxBikeSensor, "MYX Bike Sensor");
    DEFINE_DEVICE(WahooKickrSnapBike_KICKRCORE, "Wahoo KICKR CORE");
    DEFINE_DEVICE(WahooKickrSarisTrainer, "Wahoo Kickr Saris Trainer");
    DEFINE_DEVICE(WahooKickrSnapBike, "Wahoo Kickr Snap Bike");
    DEFINE_DEVICE(YesoulBike, "Yesoul Bike");
    DEFINE_DEVICE(ZwiftRunpod, "Zwift Runpod");
    DEFINE_DEVICE(iConceptBike, "iConcept Bike");
    DEFINE_DEVICE(SnodeBikeTF, "Snode Bike TF");



#undef DEFINE_DEVICE


};
