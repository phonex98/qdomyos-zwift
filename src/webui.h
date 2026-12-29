#ifndef WEBUI_H
#define WEBUI_H

#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QTimer>

class homeform;
class TemplateInfoSender;

// The web interface of the Docker version (inner_templates/webui): the app has no window there, and a page in the
// browser shows its tiles, questions, workouts and settings instead. The page sends {msg: "ui", id, do, ...} over the
// WebSocket of the inner web server and gets {msg: "R_ui", id, ok, data or error}; the state of the home page goes to
// it as {msg: "ui_state"} whenever it changes.
class WebUi : public QObject {
    Q_OBJECT
  public:
    // The port of the web interface (ZWIFT_BRIDGE_WEB_PORT), 0: it is off, as in the desktop app
    static int port();
    // The cookie a browser needs when ZWIFT_BRIDGE_WEB_PASSWORD is set; empty: no password
    static QByteArray sessionToken();
    static bool passwordMatches(const QByteArray &password);

    WebUi(homeform *app, QObject *window);

    // The file of a list ("training", "gpx", "fit", "settings", "profiles"): empty when the path leaves its folder
    static QString filePath(const QString &kind, const QString &name);
    // A value from the page as the type of the setting; invalid when it is not one
    static QVariant settingValue(const QJsonObject &setting, const QJsonValue &value);

  public slots:
    void request(const QJsonObject &request, TemplateInfoSender *sender);

  private slots:
    void sendState();
    void toast(const QString &text);

  private:
    QJsonObject handle(const QString &action, const QJsonObject &request);
    QJsonObject state();
    QJsonArray dialogs();
    QJsonObject settings();
    QJsonObject setSetting(const QJsonObject &request);
    QJsonObject files(const QString &kind);
    QJsonObject fileAction(const QString &action, const QJsonObject &request);
    QJsonObject history(const QJsonObject &request);
    QJsonObject historyAction(const QString &action, const QJsonObject &request);
    QJsonObject tileAction(const QJsonObject &request);
    QObject *tile(const QJsonObject &request, bool hidden);
    void openHomePage();
    void send(const QJsonObject &message);

    homeform *app;
    QObject *window;
    QObject *home = nullptr;
    QObject *rating = nullptr;
    QList<QPointer<QObject>> questions;
    QHash<QString, QJsonObject> catalog;
    QPointer<TemplateInfoSender> sender;
    QTimer timer;
    QElapsedTimer lastRequest;
    QByteArray lastState;
};

#endif // WEBUI_H
