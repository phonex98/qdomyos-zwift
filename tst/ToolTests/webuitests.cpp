#include "webui.h"

#include <QDir>
#include <QTemporaryDir>
#include <gtest/gtest.h>
#include <limits>

// The web interface takes file names and settings from the network: a name must stay in its folder and a value must
// fit its setting
class WebUiTest : public ::testing::Test {
  protected:
    void SetUp() override {
        previous = QDir::currentPath();
        QDir::setCurrent(dir.path());
    }
    void TearDown() override {
        QDir::setCurrent(previous);
        qunsetenv("ZWIFT_BRIDGE_WEB_PASSWORD");
    }
    QTemporaryDir dir;
    QString previous;
};

TEST_F(WebUiTest, KeepsFilesInTheirFolder) {
    const QString folder = QDir(QStringLiteral("training")).absolutePath() + QStringLiteral("/");
    EXPECT_EQ(WebUi::filePath("training", "Run.zwo"), folder + "Run.zwo");
    EXPECT_EQ(WebUi::filePath("training", "run/Garmin/Long run.FIT"), folder + "run/Garmin/Long run.FIT");
    for (const char *name : {"", "..", "../Run.zwo", "a/../../Run.zwo", "/etc/Run.zwo", "Run.sh", "../training2/Run.zwo"})
        EXPECT_TRUE(WebUi::filePath("training", name).isEmpty()) << name;
    EXPECT_TRUE(WebUi::filePath("..", "Run.zwo").isEmpty());
    EXPECT_TRUE(WebUi::filePath("profiles", "Run.zwo").isEmpty());
}

TEST_F(WebUiTest, TakesOnlyValuesOfTheTypeOfTheSetting) {
    const QJsonObject flag{{"qmlType", "bool"}}, text{{"qmlType", "string"}};
    const QJsonObject whole{{"qmlType", "int"}}, real{{"qmlType", "real"}};
    EXPECT_EQ(WebUi::settingValue(flag, true), QVariant(true));
    EXPECT_FALSE(WebUi::settingValue(flag, "true").isValid());
    EXPECT_EQ(WebUi::settingValue(text, "a"), QVariant("a"));
    EXPECT_FALSE(WebUi::settingValue(text, 1).isValid());
    EXPECT_EQ(WebUi::settingValue(whole, 7), QVariant(7));
    EXPECT_FALSE(WebUi::settingValue(whole, 1e12).isValid());
    EXPECT_EQ(WebUi::settingValue(real, 12.5), QVariant(12.5));
    EXPECT_FALSE(WebUi::settingValue(real, "12.5").isValid());
    EXPECT_FALSE(WebUi::settingValue(real, std::numeric_limits<double>::infinity()).isValid());
}

TEST_F(WebUiTest, ChecksThePassword) {
    EXPECT_TRUE(WebUi::sessionToken().isEmpty());
    EXPECT_FALSE(WebUi::passwordMatches(""));
    qputenv("ZWIFT_BRIDGE_WEB_PASSWORD", "right");
    EXPECT_TRUE(WebUi::passwordMatches("right"));
    EXPECT_FALSE(WebUi::passwordMatches("wrong"));
    EXPECT_FALSE(WebUi::sessionToken().contains("right"));
}
