#include <gtest/gtest.h>

#include "homeform.h"

// The hints about the type of a console (homeform::consoleTypeHintFound) are for a new install, and "Don't ask again"
// is kept per device.

TEST(ConsoleTypeHint, OnlyANewInstallIsAsked) {
    const QString name = QStringLiteral("TOORX-1234");
    // the first-setup period of a new install
    EXPECT_TRUE(homeform::consoleTypeHintShown(true, QString(), name));
    // an existing install, or the first setup is over: QZ keeps working as before
    EXPECT_FALSE(homeform::consoleTypeHintShown(false, QString(), name));
    // Don't ask again for this console
    EXPECT_FALSE(homeform::consoleTypeHintShown(true, name, name));
    EXPECT_TRUE(homeform::consoleTypeHintShown(true, name, QStringLiteral("TOORX-5678")));
}

TEST(ConsoleTypeHint, DontAskAgainIsPerDevice) {
    QString dismissed;
    EXPECT_FALSE(homeform::consoleTypeHintDismissed(dismissed, QStringLiteral("TOORX-1234")));
    dismissed = homeform::consoleTypeHintDismissedWith(dismissed, QStringLiteral("TOORX-1234"));
    EXPECT_TRUE(homeform::consoleTypeHintDismissed(dismissed, QStringLiteral("TOORX-1234")));
    EXPECT_TRUE(homeform::consoleTypeHintDismissed(dismissed, QStringLiteral("toorx-1234")));
    // another console still asks
    EXPECT_FALSE(homeform::consoleTypeHintDismissed(dismissed, QStringLiteral("TOORX-5678")));
    EXPECT_FALSE(homeform::consoleTypeHintDismissed(dismissed, QStringLiteral("TOORX")));

    dismissed = homeform::consoleTypeHintDismissedWith(dismissed, QStringLiteral("I-CONSOLE+0023"));
    EXPECT_TRUE(homeform::consoleTypeHintDismissed(dismissed, QStringLiteral("TOORX-1234")));
    EXPECT_TRUE(homeform::consoleTypeHintDismissed(dismissed, QStringLiteral("I-CONSOLE+0023")));
    // the same name twice is kept once, an empty name or a name with a comma is not kept
    EXPECT_EQ(homeform::consoleTypeHintDismissedWith(dismissed, QStringLiteral("toorx-1234")), dismissed);
    EXPECT_EQ(homeform::consoleTypeHintDismissedWith(dismissed, QString()), dismissed);
    EXPECT_EQ(homeform::consoleTypeHintDismissedWith(dismissed, QStringLiteral("A,B")), dismissed);
    EXPECT_FALSE(homeform::consoleTypeHintDismissed(dismissed, QString()));
}
