#include "handleurl.h"
#include <QDebug>
#include <QUrl>

void HandleURL::handleURL(const QUrl &url)
{
    qDebug() << url;
}

HandleURL::HandleURL() {
}

