#include "portalscreenshot.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>
#include <QFile>
#include <QGuiApplication>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <memory>

bool PortalScreenshot::isWayland()
{
    return QGuiApplication::platformName().startsWith("wayland");
}

namespace {
// Receives the portal's Response signal for one request.
class ResponseHandler : public QObject {
    Q_OBJECT
public:
    std::function<void(QPixmap, QString)> callback;
    bool done = false;

    void finish(const QPixmap &pm, const QString &err)
    {
        if (done) return;
        done = true;
        auto cb = callback;
        cb(pm, err);
        deleteLater();
    }
public slots:
    void onResponse(uint code, const QVariantMap &results)
    {
        if (code != 0) {
            finish(QPixmap(), code == 1 ? "Screenshot cancelled" : "Screenshot failed");
            return;
        }
        QUrl url(results.value("uri").toString());
        QPixmap pm(url.toLocalFile());
        if (!url.isEmpty()) QFile::remove(url.toLocalFile()); // portal leaves a copy in ~/Pictures
        finish(pm, pm.isNull() ? "Could not load portal screenshot" : QString());
    }
};
}

void PortalScreenshot::grab(std::function<void(QPixmap, QString)> callback)
{
    auto bus = QDBusConnection::sessionBus();
    // Predict the request object path so we can subscribe before the call (avoids a race).
    QString sender = bus.baseService().mid(1).replace('.', '_');
    QString token = "qtss" + QUuid::createUuid().toString(QUuid::Id128);
    QString path = QString("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, token);

    auto handler = new ResponseHandler;
    handler->callback = callback;
    bus.connect("org.freedesktop.portal.Desktop", path, "org.freedesktop.portal.Request",
                "Response", handler, SLOT(onResponse(uint, QVariantMap)));

    auto msg = QDBusMessage::createMethodCall("org.freedesktop.portal.Desktop",
        "/org/freedesktop/portal/desktop", "org.freedesktop.portal.Screenshot", "Screenshot");
    QVariantMap options{{"handle_token", token}, {"interactive", false}};
    msg << QString() << options;

    auto watcher = new QDBusPendingCallWatcher(bus.asyncCall(msg), handler);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, handler, [handler](QDBusPendingCallWatcher *w) {
        QDBusPendingReply<QDBusObjectPath> reply = *w;
        if (reply.isError())
            handler->finish(QPixmap(), "Portal error: " + reply.error().message());
        w->deleteLater();
    });
    // Safety timeout (e.g. permission dialog ignored).
    QTimer::singleShot(60000, handler, [handler] { handler->finish(QPixmap(), "Portal screenshot timed out"); });
}

#include "portalscreenshot.moc"
