
#include "capture.h"
#include "configmanager.h"
#include "toast.h"
#include "portalscreenshot.h"
#include <QGuiApplication>
#include <QApplication>
#include <QScreen>
#include <QPixmap>
#include <QClipboard>
#include <QTimer>

void Capture::captureScreenshot(const Screenshot *screenshot, bool hasSelection, QRect selectionRect, function<void()> onComplete)
{
    auto delay = screenshot->delaySeconds();
    if (delay == 0) {
        captureScreenshotWorker(screenshot, hasSelection, selectionRect, onComplete);
    } else {
        QTimer::singleShot(delay * 1000, screenshot, [=]() {
            captureScreenshotWorker(screenshot, hasSelection, selectionRect, onComplete);
        });
    }
}

void Capture::captureScreenshotWorker(const Screenshot *screenshot, bool hasSelection, QRect selectionRect, function<void()> onComplete)
{
    auto mutable_screenshot = const_cast<Screenshot*>(screenshot);
    mutable_screenshot->hide();
    auto finish = [=](QPixmap image, const QString &error) {
        if (image.isNull()) {
            Toast::showToast(screenshot->overlay(), "Capture failed: " + error, 4000);
        } else {
            QApplication::clipboard()->setPixmap(image);
            auto msg = hasSelection
                ? QString::fromUtf8(u8"📸 Capture complete. Screenshot of size %1 x %2 saved to clipboard.").arg(selectionRect.size().width()).arg(selectionRect.size().height())
                : QString::fromUtf8(u8"📸 Capture complete. Screenshot saved to clipboard.");
            Toast::showToast(screenshot->overlay(), msg, 3000);
            QApplication::beep();
            auto imageList = ImageList::instance();
            QString filename = ConfigManager::instance().filenameMask();
            filename.replace("%d", QDateTime::currentDateTime().toString("yyyy-MM-dd"));
            filename.replace("%t", QDateTime::currentDateTime().toString("yyyy-MM-dd_HH-mm-ss"));
            imageList->addImage(ImageSpec{true, image, filename});
            imageList->setIndex(imageList->size() - 1);
        }
        mutable_screenshot->show();
        onComplete();
    };

    #ifdef Q_OS_MACOS
    const int hideDelayMs = 500; // allow window fade-out animations to finish
#else
    const int hideDelayMs = 200;
#endif
    QTimer::singleShot(hideDelayMs, [=]() {
        auto screen = QGuiApplication::primaryScreen();
        if (!screen) { finish(QPixmap(), "no screen"); return; }
        if (PortalScreenshot::isWayland()) {
            PortalScreenshot::grab([=](QPixmap full, QString error) {
                if (full.isNull() || !hasSelection) { finish(full, error); return; }
                // selection is in logical coords, the portal image is in physical pixels
                double sx = full.width() / double(screen->geometry().width());
                double sy = full.height() / double(screen->geometry().height());
                QRect r(qRound(selectionRect.x() * sx), qRound(selectionRect.y() * sy),
                        qRound(selectionRect.width() * sx), qRound(selectionRect.height() * sy));
                finish(full.copy(r), QString());
            });
        } else {
            finish(hasSelection
                ? screen->grabWindow(0, selectionRect.x(), selectionRect.y(), selectionRect.width(), selectionRect.height())
                : screen->grabWindow(0), QString());
        }
    });
}
