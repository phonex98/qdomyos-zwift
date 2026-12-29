#include "webui.h"
#include "homeform.h"
#include "qzsettings.h"
#include "templateinfosender.h"
#include "workoutmodel.h"
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QJsonDocument>
#include <QMetaMethod>
#include <QMessageBox>
#include <QQmlContext>
#include <QSettings>
#include <QTemporaryDir>
#include <cmath>

namespace {
constexpr double maxSpeedWithoutQuestion = 20.0; // km/h
constexpr int maxUploadBytes = 20 * 1024 * 1024;

QJsonObject failed(const QString &error) { return {{QStringLiteral("error"), error}}; }
QJsonObject done(const QJsonValue &data = true) { return {{QStringLiteral("data"), data}}; }

QStringList suffixes(const QString &kind) {
    if (kind == QStringLiteral("training"))
        return {QStringLiteral("zwo"), QStringLiteral("xml"), QStringLiteral("fit"), QStringLiteral("mrc"),
                QStringLiteral("erg"), QStringLiteral("json"), QStringLiteral("xsr")};
    if (kind == QStringLiteral("gpx") || kind == QStringLiteral("fit"))
        return {kind};
    if (kind == QStringLiteral("settings") || kind == QStringLiteral("profiles"))
        return {QStringLiteral("qzs")};
    return {};
}

QDir folder(const QString &kind) {
    QDir dir(QFileInfo(homeform::getWritableAppDir() + kind).absoluteFilePath());
    dir.mkpath(QStringLiteral("."));
    return dir;
}

bool call(QObject *object, const char *method, const QVariant &argument = QVariant()) {
    if (!object)
        return false;
    if (!argument.isValid())
        return QMetaObject::invokeMethod(object, method, Qt::DirectConnection);
    if (argument.type() == QVariant::Url)
        return QMetaObject::invokeMethod(object, method, Qt::DirectConnection, Q_ARG(QUrl, argument.toUrl()));
    return QMetaObject::invokeMethod(object, method, Qt::DirectConnection, Q_ARG(QString, argument.toString()));
}
} // namespace

int WebUi::port() { return qEnvironmentVariableIntValue("ZWIFT_BRIDGE_WEB_PORT"); }

QByteArray WebUi::sessionToken() {
    const QByteArray password = qgetenv("ZWIFT_BRIDGE_WEB_PASSWORD");
    if (password.isEmpty())
        return QByteArray();
    return QCryptographicHash::hash("zwift-bridge:" + password, QCryptographicHash::Sha256).toHex();
}

bool WebUi::passwordMatches(const QByteArray &password) {
    // the hashes are compared, so the time taken says nothing about the password
    return QCryptographicHash::hash("zwift-bridge:" + password, QCryptographicHash::Sha256).toHex() == sessionToken();
}

WebUi::WebUi(homeform *app, QObject *window) : QObject(app), app(app), window(window) {
    home = window->findChild<QObject *>(QStringLiteral("home"));
    // the page has one look, the modern one: its questions and the theme of the charts and the editor come with it
    if (QObject *ui = window->property("ui").value<QObject *>())
        QMetaObject::invokeMethod(ui, "setOption", Q_ARG(QVariant, QStringLiteral("ui_modern")), Q_ARG(QVariant, true));
    const auto children = window->findChildren<QObject *>();
    for (QObject *child : children) {
        const QMetaObject *meta = child->metaObject();
        // UiMessageDialog.qml and UiInfoPopup.qml
        if (meta->indexOfMethod("answer(QVariant)") >= 0 && meta->indexOfProperty("informativeText") >= 0)
            questions.append(child);
        else if (meta->indexOfProperty("classicLabelWidth") >= 0)
            questions.append(child);
        else if (meta->indexOfMethod("completeWorkout(QVariant,QVariant)") >= 0)
            rating = child;
    }
    qDebug() << QStringLiteral("web interface: questions mirrored") << questions.size() << (rating != nullptr);

    QFile file(QStringLiteral(":/settings-catalog.json"));
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonArray settings =
            QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("settings")).toArray();
        for (const QJsonValue &setting : settings) {
            const QJsonObject object = setting.toObject();
            if (object.value(QStringLiteral("visible")).toBool())
                catalog.insert(object.value(QStringLiteral("key")).toString(), object);
        }
    }

    connect(app, &homeform::toastShown, this, &WebUi::toast);
    connect(&timer, &QTimer::timeout, this, &WebUi::sendState);
    timer.start(500);
}

QString WebUi::filePath(const QString &kind, const QString &name) {
    if (suffixes(kind).isEmpty() || name.isEmpty())
        return QString();
    const QDir dir = folder(kind);
    const QString path = QDir::cleanPath(dir.filePath(name));
    if (!path.startsWith(dir.absolutePath() + QStringLiteral("/")) ||
        !suffixes(kind).contains(QFileInfo(path).suffix().toLower()))
        return QString();
    return path;
}

QVariant WebUi::settingValue(const QJsonObject &setting, const QJsonValue &value) {
    const QString type = setting.value(QStringLiteral("qmlType")).toString();
    if (type == QStringLiteral("bool"))
        return value.isBool() ? QVariant(value.toBool()) : QVariant();
    if (type == QStringLiteral("string"))
        return value.isString() ? QVariant(value.toString()) : QVariant();
    if (!value.isDouble() || !std::isfinite(value.toDouble()))
        return QVariant();
    if (type != QStringLiteral("int"))
        return value.toDouble();
    if (std::abs(value.toDouble()) > 2147483647.0)
        return QVariant();
    return qRound(value.toDouble());
}

void WebUi::send(const QJsonObject &message) {
    if (sender)
        sender->send(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void WebUi::request(const QJsonObject &request, TemplateInfoSender *from) {
    const QString action = request.value(QStringLiteral("do")).toString();
    sender = from;
    lastRequest.start();
    if (action == QStringLiteral("hello"))
        lastState.clear();
    QJsonObject answer = handle(action, request);
    answer[QStringLiteral("msg")] = QStringLiteral("R_ui");
    answer[QStringLiteral("id")] = request.value(QStringLiteral("id"));
    send(answer);
    // the page shows the effect of a button right away
    if (action != QStringLiteral("ping"))
        QTimer::singleShot(50, this, &WebUi::sendState);
}

void WebUi::toast(const QString &text) {
    if (!text.isEmpty())
        send({{QStringLiteral("msg"), QStringLiteral("ui_toast")}, {QStringLiteral("text"), text}});
}

void WebUi::sendState() {
    // the page asks every few seconds: nothing is built or sent while none is open
    if (!lastRequest.isValid() || lastRequest.elapsed() > 10000)
        return;
    const QJsonObject content = state();
    const QByteArray now = QJsonDocument(content).toJson(QJsonDocument::Compact);
    if (now == lastState)
        return;
    lastState = now;
    send({{QStringLiteral("msg"), QStringLiteral("ui_state")}, {QStringLiteral("content"), content}});
}

QJsonArray WebUi::dialogs() {
    QJsonArray out;
    for (int i = 0; i < questions.size(); i++) {
        QObject *dialog = questions.at(i);
        if (!dialog || !dialog->property("visible").toBool())
            continue;
        const QString title = dialog->property("title").toString();
        const QString text = dialog->property("text").toString();
        const QString more = dialog->property("informativeText").toString();
        QJsonArray buttons;
        const int shown = dialog->property("buttons").toInt();
        auto add = [&](int button, const char *label, const QString &standard) {
            if (!(shown & button))
                return;
            const QString own = dialog->property(label).toString();
            buttons.append(QJsonObject{{QStringLiteral("button"), button},
                                       {QStringLiteral("text"), own.isEmpty() ? standard : own}});
        };
        // the values of the buttons of Qt.labs.platform's MessageDialog are those of QMessageBox
        add(QMessageBox::Cancel, "cancelText", tr("Cancel"));
        add(QMessageBox::No, "noText", tr("No"));
        add(QMessageBox::Yes, "yesText", tr("Yes"));
        add(QMessageBox::Ok, "okText", tr("OK"));
        if (buttons.isEmpty()) // UiInfoPopup.qml
            buttons.append(QJsonObject{{QStringLiteral("button"), 0}, {QStringLiteral("text"), tr("OK")}});
        out.append(QJsonObject{{QStringLiteral("dialog"), i},
                               {QStringLiteral("title"), title.isEmpty() ? text : title},
                               {QStringLiteral("text"), title.isEmpty() ? more : text + QStringLiteral("\n\n") + more},
                               {QStringLiteral("destructive"), dialog->property("destructive").toBool()},
                               {QStringLiteral("buttons"), buttons}});
    }
    return out;
}

static QJsonObject tileState(QObject *object, int index) {
    static const char *const names[] = {"name",        "icon",        "value",          "secondLine",
                                        "writable",    "largeButton", "largeButtonLabel", "largeButtonColor",
                                        "valueFontColor", "plusName", "minusName",      "identificator",
                                        "chartMetric", "chartFull",   "chartMinutes",   "cellColumns",
                                        "cellRows",    "averagesShown", "averages",     "visibleItem"};
    QJsonObject out{{QStringLiteral("index"), index}};
    for (const char *name : names)
        out.insert(QLatin1String(name), QJsonValue::fromVariant(object->property(name)));
    return out;
}

QJsonObject WebUi::state() {
    static const char *const names[] = {
        "device",       "startText",      "startIcon",       "stopText",        "info",
        "signal",       "profileName",    "workoutName",     "instructorName",  "autoResistance",
        "mapsVisible",  "miles_unit",     "fitImportRunning", "heartRateSensorSuggestions", "heartRateSensorOfferOnTap",
        "machineHeartRateOffer", "consoleTypeHint", "targetPowerReleaseVisible", "getPelotonAuthUrl"};
    QJsonObject out;
    for (const char *name : names)
        out.insert(QLatin1String(name), QJsonValue::fromVariant(app->property(name)));
    out[QStringLiteral("search")] = app->bluetoothSearchStatus();
    out[QStringLiteral("rating")] = rating && rating->property("visible").toBool();
    out[QStringLiteral("dialogs")] = dialogs();
    out[QStringLiteral("garminMfa")] = app->property("garminMfaRequested").toBool();
    QJsonArray tiles;
    const auto list =
        app->getEngine()->rootContext()->contextProperty(QStringLiteral("appModel")).value<QList<QObject *>>();
    for (int i = 0; i < list.size(); i++)
        tiles.append(tileState(list.at(i), i));
    out[QStringLiteral("tiles")] = tiles;
    return out;
}

QJsonObject WebUi::settings() {
    QSettings stored;
    QJsonObject values;
    QJsonArray secretsSet;
    for (auto it = catalog.constBegin(); it != catalog.constEnd(); ++it) {
        const QVariant value = stored.value(it.key());
        if (!value.isValid())
            continue;
        const QString type = it.value().value(QStringLiteral("qmlType")).toString();
        // a password or a token never goes to the page, only whether there is one
        if (QZSettings::isSensitiveSettingKey(it.key())) {
            if (!value.toString().isEmpty() &&
                value.toString() != it.value().value(QStringLiteral("defaultValue")).toString())
                secretsSet.append(it.key());
        } else if (type == QStringLiteral("bool")) {
            values.insert(it.key(), value.toBool());
        } else if (type == QStringLiteral("string")) {
            values.insert(it.key(), value.toString());
        } else {
            values.insert(it.key(), value.toDouble());
        }
    }
    QJsonArray secrets;
    for (auto it = catalog.constBegin(); it != catalog.constEnd(); ++it)
        if (QZSettings::isSensitiveSettingKey(it.key()))
            secrets.append(it.key());
    QJsonObject lists;
    for (const char *name : {"bluetoothDevices", "metrics", "tile_order"})
        lists.insert(QStringLiteral("rootItem.") + QLatin1String(name), QJsonValue::fromVariant(app->property(name)));
    return done(QJsonObject{{QStringLiteral("values"), values},
                            {QStringLiteral("secrets"), secrets},
                            {QStringLiteral("secretsSet"), secretsSet},
                            {QStringLiteral("lists"), lists}});
}

QJsonObject WebUi::setSetting(const QJsonObject &request) {
    const QString key = request.value(QStringLiteral("key")).toString();
    if (!catalog.contains(key))
        return failed(tr("Unknown setting"));
    const QVariant value = settingValue(catalog.value(key), request.value(QStringLiteral("value")));
    if (!value.isValid())
        return failed(tr("This value does not fit the setting"));
    if (key == QZSettings::treadmill_speed_max) {
        if (value.toDouble() <= 0)
            return failed(tr("The maximum speed must be above 0"));
        if (value.toDouble() > maxSpeedWithoutQuestion && !request.value(QStringLiteral("sure")).toBool())
            return failed(QStringLiteral("sure"));
    }
    QSettings stored;
    stored.setValue(key, value);
    if (stored.status() != QSettings::NoError)
        return failed(tr("The setting could not be saved"));

    // what the settings page of the app does as well after a change
    if (key == QZSettings::app_language)
        app->setAppLanguage(value.toString());
    else if (key == QZSettings::heart_rate_belt_name)
        app->reconnectHeartRateBelt(value.toString());
    // the tiles and their units, as when the settings page is left
    app->sortTiles();
    if (key.startsWith(QStringLiteral("ui_"))) {
        if (QObject *ui = window->property("ui").value<QObject *>())
            QMetaObject::invokeMethod(ui, "setOption", Q_ARG(QVariant, key), Q_ARG(QVariant, value));
    }
    return done();
}

QJsonObject WebUi::files(const QString &kind) {
    if (suffixes(kind).isEmpty())
        return failed(tr("Unknown folder"));
    const QDir dir = folder(kind);
    QFileInfoList found;
    QDirIterator it(dir.absolutePath(), QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        if (suffixes(kind).contains(it.fileInfo().suffix().toLower()))
            found.append(it.fileInfo());
    }
    QJsonArray out;
    for (const QFileInfo &file : qAsConst(found))
        out.append(QJsonObject{{QStringLiteral("name"), dir.relativeFilePath(file.absoluteFilePath())},
                               {QStringLiteral("size"), file.size()},
                               {QStringLiteral("time"), file.lastModified().toMSecsSinceEpoch()}});
    return done(out);
}

QJsonObject WebUi::fileAction(const QString &action, const QJsonObject &request) {
    const QString kind = request.value(QStringLiteral("kind")).toString();
    const QString name = request.value(QStringLiteral("name")).toString();
    const QString path = filePath(kind, name);
    if (path.isEmpty())
        return failed(tr("This file does not belong here"));
    const QUrl url = QUrl::fromLocalFile(path);

    if (action == QStringLiteral("upload")) {
        const QByteArray data = QByteArray::fromBase64(request.value(QStringLiteral("data")).toString().toLatin1());
        if (data.isEmpty() || data.size() > maxUploadBytes)
            return failed(tr("The file is empty or larger than 20 MB"));
        const bool import = kind == QStringLiteral("fit");
        QTemporaryDir temporary;
        const QString target = import ? temporary.filePath(QFileInfo(path).fileName()) : path;
        if (!import && QFile::exists(target) && !request.value(QStringLiteral("sure")).toBool())
            return failed(QStringLiteral("sure"));
        QFile file(target);
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.flush())
            return failed(tr("The file could not be saved"));
        file.close();
        if (import)
            app->importFitFile(QUrl::fromLocalFile(target));
        return done();
    }
    if (!QFileInfo(path).isFile())
        return failed(tr("The file is no longer there"));
    if (action == QStringLiteral("download")) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return failed(tr("The file could not be read"));
        return done(QString::fromLatin1(file.readAll().toBase64()));
    }
    if (action == QStringLiteral("delete"))
        return QFile::remove(path) ? done() : failed(tr("The file could not be deleted"));

    const char *method = nullptr;
    if (kind == QStringLiteral("training"))
        method = action == QStringLiteral("preview") ? "trainprogram_preview" : "trainprogram_open_clicked";
    else if (kind == QStringLiteral("gpx") && action == QStringLiteral("open"))
        method = "gpx_open_clicked";
    else if (suffixes(kind).first() == QStringLiteral("qzs") && action == QStringLiteral("open"))
        method = "loadSettings";
    if (!method || !call(app, method, url))
        return failed(tr("This file cannot be opened"));
    if (kind == QStringLiteral("training") && action == QStringLiteral("start"))
        call(app, "trainprogram_autostart_requested");
    return done();
}

QJsonObject WebUi::history(const QJsonObject &request) {
    WorkoutModel *model = qobject_cast<WorkoutModel *>(
        app->getEngine()->rootContext()->contextProperty(QStringLiteral("workoutModel")).value<QObject *>());
    if (!model)
        return failed(tr("The history is not ready yet"));
    const QString date = request.value(QStringLiteral("date")).toString();
    if (date.isEmpty())
        model->clearDateFilter();
    else
        model->setDateFilter(date);
    QJsonArray rows;
    const auto roles = model->roleNames();
    for (int i = 0; i < model->rowCount(); i++) {
        QJsonObject row;
        for (auto it = roles.constBegin(); it != roles.constEnd(); ++it)
            row.insert(QString::fromLatin1(it.value()), model->data(model->index(i), it.key()).toString());
        rows.append(row);
    }
    return done(QJsonObject{{QStringLiteral("rows"), rows},
                            {QStringLiteral("loading"), model->isLoading() || model->isDatabaseProcessing()},
                            {QStringLiteral("currentStreak"), model->currentStreak()},
                            {QStringLiteral("longestStreak"), model->longestStreak()},
                            {QStringLiteral("streakMessage"), model->streakMessage()}});
}

QJsonObject WebUi::historyAction(const QString &action, const QJsonObject &request) {
    WorkoutModel *model = qobject_cast<WorkoutModel *>(
        app->getEngine()->rootContext()->contextProperty(QStringLiteral("workoutModel")).value<QObject *>());
    if (!model)
        return failed(tr("The history is not ready yet"));
    const int id = request.value(QStringLiteral("workout")).toInt(-1);
    if (action == QStringLiteral("history_delete"))
        return model->deleteWorkout(id) ? done() : failed(tr("The workout could not be deleted"));
    if (action == QStringLiteral("history_load"))
        return model->loadTrainingProgram(id) ? done() : failed(tr("This workout has no training program"));
    const QString path = model->getWorkoutDetails(id).value(QStringLiteral("filePath")).toString();
    QFile file(path);
    if (path.isEmpty() || !file.exists())
        return failed(tr("The file of this workout is no longer there"));
    if (action == QStringLiteral("history_open")) {
        call(app, "fitfile_preview_clicked", QUrl::fromLocalFile(path));
        return done(QJsonObject{{QStringLiteral("program"), model->hasTrainingProgram(id)}});
    }
    if (action == QStringLiteral("history_garmin")) {
        app->uploadHistoricalWorkoutToGarmin(path);
        return done();
    }
    if (!file.open(QIODevice::ReadOnly))
        return failed(tr("The file could not be read"));
    return done(QJsonObject{{QStringLiteral("name"), QFileInfo(path).fileName()},
                            {QStringLiteral("data"), QString::fromLatin1(file.readAll().toBase64())}});
}

QObject *WebUi::tile(const QJsonObject &request, bool hidden) {
    QList<QObject *> list;
    if (hidden) {
        const QVariantList all = app->hiddenTiles();
        for (const QVariant &object : all)
            list.append(object.value<QObject *>());
    } else {
        list = app->getEngine()->rootContext()->contextProperty(QStringLiteral("appModel")).value<QList<QObject *>>();
    }
    const int index = request.value(QStringLiteral("index")).toInt(-1);
    // the tiles may have changed since the page was drawn: the identificator confirms the place
    if (index < 0 || index >= list.size() ||
        list.at(index)->property("identificator").toString() != request.value(QStringLiteral("tile")).toString())
        return nullptr;
    return list.at(index);
}

QJsonObject WebUi::tileAction(const QJsonObject &request) {
    const QString what = request.value(QStringLiteral("what")).toString();
    if (what == QStringLiteral("hidden")) {
        QJsonArray out;
        const QVariantList all = app->hiddenTiles();
        for (int i = 0; i < all.size(); i++)
            out.append(tileState(all.at(i).value<QObject *>(), i));
        return done(out);
    }
    QObject *object = tile(request, what == QStringLiteral("add"));
    if (!object)
        return failed(tr("The tiles have changed, try again"));
    if (what == QStringLiteral("add") || what == QStringLiteral("remove")) {
        app->setTileEnabled(object, what == QStringLiteral("add"));
        app->sortTiles();
    } else if (what == QStringLiteral("move")) {
        const int from = request.value(QStringLiteral("index")).toInt();
        app->moveTile(object->property("name").toString(), request.value(QStringLiteral("to")).toInt(from), from);
        app->sortTiles();
    } else if (what == QStringLiteral("cells")) {
        app->setTileCells(object, qBound(1, request.value(QStringLiteral("columns")).toInt(1), 2),
                          qBound(0.5, request.value(QStringLiteral("rows")).toDouble(1), 2.0));
    } else if (what == QStringLiteral("averages")) {
        app->setTileAveragesShown(object, request.value(QStringLiteral("shown")).toBool());
    } else if (what == QStringLiteral("chart")) {
        app->setTileChart(object, request.value(QStringLiteral("style")).toString(),
                          request.value(QStringLiteral("minutes")).toInt());
    } else if (what == QStringLiteral("chartable")) {
        return done(!app->tileChartMetric(object).isEmpty());
    } else {
        return failed(tr("Unknown request"));
    }
    return done();
}

// The unseen window goes back to its home page, as the page of the last workout is still open there
void WebUi::openHomePage() {
    for (int i = 0; i < 20; i++) {
        QVariant left;
        if (!QMetaObject::invokeMethod(window, "navigateBack", Q_RETURN_ARG(QVariant, left), Q_ARG(QVariant, false)) ||
            !left.toBool())
            return;
    }
}

QJsonObject WebUi::handle(const QString &action, const QJsonObject &request) {
    const QString name = request.value(QStringLiteral("name")).toString();
    if (action == QStringLiteral("ping"))
        return done();
    if (action == QStringLiteral("hello")) {
        QQmlContext *context = app->getEngine()->rootContext();
        return done(QJsonObject{
            {QStringLiteral("version"), QCoreApplication::applicationVersion()},
            {QStringLiteral("commit"), context->contextProperty(QStringLiteral("qzBuildCommit")).toString()},
            {QStringLiteral("built"), context->contextProperty(QStringLiteral("qzBuildUtc")).toString()}});
    }

    if (action == QStringLiteral("start")) {
        const bool running = app->property("startIcon").toString().endsWith(QStringLiteral("pause.png"));
        // two pages open: a Start pressed on the one that is behind must not pause the workout, nor the reverse
        if (request.value(QStringLiteral("pause")).toBool() != running)
            return failed(tr("The workout has already changed, look at the page again"));
        if (!running && request.value(QStringLiteral("free")).toBool()) {
            openHomePage();
            app->startWithoutWorkout();
            return done();
        }
        if (!running && app->workoutChoiceNeeded())
            return done(QStringLiteral("choose"));
        if (!running)
            openHomePage();
        call(app, "Start");
        return done();
    }
    if (action == QStringLiteral("stop")) {
        if (app->confirmStopEnabled() && !request.value(QStringLiteral("sure")).toBool())
            return failed(QStringLiteral("sure"));
        openHomePage();
        // the stop of the home page, which also asks about the workout and draws the charts of the email
        if (!call(home, "inner_stop"))
            call(app, "Stop");
        return done();
    }
    if (action == QStringLiteral("rate")) {
        if (!rating || !rating->property("visible").toBool())
            return done();
        QMetaObject::invokeMethod(rating, "completeWorkout",
                                  Q_ARG(QVariant, qBound(-1, request.value(QStringLiteral("rpe")).toInt(-1), 10)),
                                  Q_ARG(QVariant, qBound(-1, request.value(QStringLiteral("feel")).toInt(-1), 100)));
        return done();
    }
    if (action == QStringLiteral("tile_button")) {
        const QString kind = request.value(QStringLiteral("kind")).toString();
        if (kind != QStringLiteral("plus") && kind != QStringLiteral("minus") && kind != QStringLiteral("large"))
            return failed(tr("Unknown request"));
        if (request.value(QStringLiteral("sure")).toBool()) {
            app->applyResistanceTileWithAutoResistanceOff(kind, name);
            return done();
        }
        const int result = app->resistanceTilePressed(kind, name);
        if (result == 2)
            return failed(QStringLiteral("sure"));
        if (result == 0)
            call(app, kind == QStringLiteral("plus") ? "Plus" : kind == QStringLiteral("minus") ? "Minus" : "LargeButton",
                 name);
        return done();
    }
    if (action == QStringLiteral("tile"))
        return tileAction(request);
    if (action == QStringLiteral("answer")) {
        QObject *dialog = questions.value(request.value(QStringLiteral("dialog")).toInt(-1));
        if (!dialog || !dialog->property("visible").toBool())
            return done(); // answered meanwhile, on another page
        const int button = request.value(QStringLiteral("button")).toInt();
        if (dialog->property("buttons").isValid())
            QMetaObject::invokeMethod(dialog, "answer", Q_ARG(QVariant, button));
        else
            call(dialog, "close");
        return done();
    }
    if (action == QStringLiteral("shortcut"))
        return done(app->handleKeyboardShortcut(request.value(QStringLiteral("keys")).toString()));
    if (action == QStringLiteral("chart")) {
        QJsonArray points;
        const QList<double> values = app->metricHistory(request.value(QStringLiteral("metric")).toString(),
                                                        qBound(0, request.value(QStringLiteral("seconds")).toInt(), 86400));
        // a small chart: a point for each of its pixels is enough
        const int step = qMax(1, values.size() / 200);
        for (int i = 0; i < values.size(); i += step)
            points.append(std::isfinite(values.at(i)) ? QJsonValue(values.at(i)) : QJsonValue());
        return done(points);
    }

    if (action == QStringLiteral("settings"))
        return settings();
    if (action == QStringLiteral("set"))
        return setSetting(request);

    const QString kind = request.value(QStringLiteral("kind")).toString();
    if (action == QStringLiteral("files"))
        return files(kind);
    for (const char *known : {"upload", "download", "delete", "preview", "open", "start_file"})
        if (action == QLatin1String(known))
            return fileAction(action == QStringLiteral("start_file") ? QStringLiteral("start") : action, request);

    if (action == QStringLiteral("history"))
        return history(request);
    if (action.startsWith(QStringLiteral("history_")))
        return historyAction(action, request);

    if (action == QStringLiteral("setup")) {
        app->setCurrentSetupShown(request.value(QStringLiteral("shown")).toBool());
        return done(QJsonValue::fromVariant(app->property("currentSetup")));
    }
    if (action == QStringLiteral("setup_forget")) {
        app->removePreviousDevice(name);
        return done(QJsonValue::fromVariant(app->property("currentSetup")));
    }
    if (action == QStringLiteral("save_profile")) {
        if (name.trimmed().isEmpty() || filePath(QStringLiteral("profiles"), name + QStringLiteral(".qzs")).isEmpty() ||
            name.contains(QLatin1Char('/')))
            return failed(tr("Give the profile a name without /"));
        app->saveProfile(name.trimmed());
        return done();
    }
    if (action == QStringLiteral("speed_goal")) {
        const int index = request.value(QStringLiteral("index")).toInt(1);
        if (request.contains(QStringLiteral("kmh"))) {
            const double kmh = request.value(QStringLiteral("kmh")).toDouble();
            const int minutes = request.value(QStringLiteral("minutes")).toInt();
            if (kmh <= 0 || kmh > 1000 || minutes < 1 || minutes > 1439)
                return failed(tr("Enter a speed above 0 and 1 to 1439 minutes"));
            if (index == 2)
                app->configureRequiredSpeedTarget2(kmh, minutes);
            else if (index == 3)
                app->configureRequiredSpeedTarget3(kmh, minutes);
            else
                app->configureRequiredSpeedTarget(kmh, minutes);
        }
        return done(QJsonObject{
            {QStringLiteral("kmh"), index == 2   ? app->requiredSpeedTargetAverageKmh2()
                                    : index == 3 ? app->requiredSpeedTargetAverageKmh3()
                                                 : app->requiredSpeedTargetAverageKmh()},
            {QStringLiteral("minutes"), index == 2   ? app->requiredSpeedTargetDurationMinutes2()
                                        : index == 3 ? app->requiredSpeedTargetDurationMinutes3()
                                                     : app->requiredSpeedTargetDurationMinutes()}});
    }
    if (action == QStringLiteral("heart_sensor")) {
        if (name.isEmpty())
            app->heartRateSensorSuggestionDismiss(request.value(QStringLiteral("never")).toBool());
        else
            app->heartRateSensorSuggestionConnect(name, request.value(QStringLiteral("address")).toString());
        return done();
    }
    if (action == QStringLiteral("hint_dismiss")) {
        app->consoleTypeHintDismiss(request.value(QStringLiteral("never")).toBool());
        return done();
    }
    if (action == QStringLiteral("garmin_code")) {
        app->garmin_submit_mfa_code(request.value(QStringLiteral("code")).toString());
        return done();
    }
    if (action == QStringLiteral("peloton_address")) {
        app->handleOAuthCallbackFromQml(request.value(QStringLiteral("address")).toString());
        return done();
    }
    if (action == QStringLiteral("search")) {
        app->bluetoothSearchNow();
        app->reconnectHeartRateBelt();
        return done();
    }
    // the menu entries and buttons that need nothing else
    if (action == QStringLiteral("call")) {
        for (const char *known :
             {"Lap", "toggleAutoResistance", "releaseTargetPower", "gpx_save_clicked", "fit_save_clicked", "restart",
              "restoreSettings", "clearFiles", "garmin_connect_login", "garmin_connect_logout", "peloton_logout",
              "machineHeartRateUse", "machineHeartRateDismiss"})
            if (name == QLatin1String(known))
                return call(app, known) ? done() : failed(tr("Unknown request"));
        if (name == QStringLiteral("saveSettings")) {
            app->saveSettings(QUrl());
            return done();
        }
        if (name == QStringLiteral("peloton_connect_clicked"))
            return call(window, "peloton_connect_clicked") ? done() : failed(tr("Unknown request"));
        if (name == QStringLiteral("accounts"))
            return done(QJsonObject{{QStringLiteral("peloton"), app->isPelotonLoggedIn()},
                                    {QStringLiteral("garmin"), app->isGarminUploadConfigured()}});
    }
    return failed(tr("Unknown request"));
}
