#include "androidstatusbar.h"
#include <QQmlEngine>
#include <QDebug>
#include <QGuiApplication>
#include <QFont>
#include <QMutex>

AndroidStatusBar* AndroidStatusBar::m_instance = nullptr;

// The JNI callbacks below run on the Android UI thread. The object lives on the Qt thread and is
// deleted with the QML engine when main() returns, while the activity can outlive it: if the
// activity is paused at that moment (e.g. the screen is off), Qt finishes it only once it is resumed.
static QBasicMutex instanceMutex;

AndroidStatusBar::AndroidStatusBar(QObject *parent) : QObject(parent)
{
    QMutexLocker locker(&instanceMutex);
    m_instance = this;
}

AndroidStatusBar::~AndroidStatusBar()
{
    QMutexLocker locker(&instanceMutex);
    if (m_instance == this)
        m_instance = nullptr;
}

AndroidStatusBar* AndroidStatusBar::instance()
{
    return m_instance;
}

void AndroidStatusBar::registerQmlType()
{
    qmlRegisterSingletonType<AndroidStatusBar>("AndroidStatusBar", 1, 0, "AndroidStatusBar",
        [](QQmlEngine *engine, QJSEngine *scriptEngine) -> QObject* {
            Q_UNUSED(engine)
            Q_UNUSED(scriptEngine)
            return new AndroidStatusBar();
        });
}

int AndroidStatusBar::apiLevel() const
{
    return 0;
}

double AndroidStatusBar::systemFontScale() const
{
    return 1.0;
}

bool AndroidStatusBar::systemDarkMode() const
{
    return true;
}

void AndroidStatusBar::setSystemBarsColor(const QColor &color, bool dark, bool modern) const
{
    Q_UNUSED(color)
    Q_UNUSED(dark)
    Q_UNUSED(modern)
}

void AndroidStatusBar::setSystemBarsHidden(bool hidden) const
{
    Q_UNUSED(hidden)
}

void AndroidStatusBar::setBackGestureExclusion(int x, int y, int width, int height) const
{
    Q_UNUSED(x)
    Q_UNUSED(y)
    Q_UNUSED(width)
    Q_UNUSED(height)
}

QVariantMap AndroidStatusBar::safeAreaInsets() const
{
    double top = 0, bottom = 0, left = 0, right = 0, width = 0, height = 0;
    return QVariantMap{{QStringLiteral("top"), top},     {QStringLiteral("bottom"), bottom},
                       {QStringLiteral("left"), left},   {QStringLiteral("right"), right},
                       {QStringLiteral("width"), width}, {QStringLiteral("height"), height}};
}

void AndroidStatusBar::onInsetsChanged(int top, int bottom, int left, int right, int waterfallTop,
                                        int waterfallBottom, int waterfallLeft, int waterfallRight)
{
    if (m_top != top || m_bottom != bottom || m_left != left || m_right != right ||
        m_waterfallTop != waterfallTop || m_waterfallBottom != waterfallBottom ||
        m_waterfallLeft != waterfallLeft || m_waterfallRight != waterfallRight) {
        m_top = top;
        m_bottom = bottom;
        m_left = left;
        m_right = right;
        m_waterfallTop = waterfallTop;
        m_waterfallBottom = waterfallBottom;
        m_waterfallLeft = waterfallLeft;
        m_waterfallRight = waterfallRight;
        qDebug() << "Insets changed - Top:" << m_top << "Bottom:" << m_bottom << "Left:" << m_left
                 << "Right:" << m_right << "WaterfallTop:" << m_waterfallTop
                 << "WaterfallBottom:" << m_waterfallBottom << "WaterfallLeft:" << m_waterfallLeft
                 << "WaterfallRight:" << m_waterfallRight;
        emit insetsChanged();
    }
}

void AndroidStatusBar::onSystemBarSideInsetsChanged(int left, int right)
{
    if (m_systemBarLeft != left || m_systemBarRight != right) {
        m_systemBarLeft = left;
        m_systemBarRight = right;
        qDebug() << "System bar side insets changed - Left:" << m_systemBarLeft << "Right:" << m_systemBarRight;
        emit insetsChanged();
    }
}

