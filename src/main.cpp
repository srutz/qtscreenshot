
#include <QApplication>
#include <QScreen>
#include <QClipboard>
#include <QFontDatabase>
#include <QStyleHints>
#include <QCommandLineParser>
#include <QMessageBox>
#include <QPushButton>
#include <QTimer>
#include <QDesktopServices>
#include <QUrl>
#include "screenshot.h"
#ifdef Q_OS_MACOS
#include <CoreGraphics/CoreGraphics.h>
#include <CoreFoundation/CoreFoundation.h>
#include <unistd.h>

// CGPreflightScreenCaptureAccess() is cached per process and unreliable for unsigned/rebuilt
// binaries. Window names of other apps are only visible with the permission, so use that too.
static bool hasScreenCapturePermission()
{
    if (CGPreflightScreenCaptureAccess())
        return true;
    bool found = false;
    CFArrayRef list = CGWindowListCopyWindowInfo(kCGWindowListOptionOnScreenOnly, kCGNullWindowID);
    if (!list)
        return false;
    const pid_t self = getpid();
    for (CFIndex i = 0; i < CFArrayGetCount(list) && !found; ++i) {
        auto d = (CFDictionaryRef)CFArrayGetValueAtIndex(list, i);
        int pid = 0;
        auto pidRef = (CFNumberRef)CFDictionaryGetValue(d, kCGWindowOwnerPID);
        if (!pidRef || !CFNumberGetValue(pidRef, kCFNumberIntType, &pid) || pid == self)
            continue;
        if (CFDictionaryGetValue(d, kCGWindowName))
            found = true;
    }
    CFRelease(list);
    return found;
}

// Blocks in a modal dialog until Screen Recording permission is granted.
// Returns false if the user chose to quit.
static bool ensureScreenCapturePermission()
{
    if (hasScreenCapturePermission())
        return true;
    CGRequestScreenCaptureAccess(); // triggers the system prompt and registers the app in the list

    QMessageBox box;
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle("Screen Recording permission required");
    box.setText("QtScreenshot needs Screen Recording permission to capture the screen.");
    box.setInformativeText("Enable it in System Settings > Privacy & Security > Screen Recording. "
                           "This dialog closes automatically once the permission is granted. "
                           "If it doesn't, restart the app.");
    auto openBtn = box.addButton("Open System Settings", QMessageBox::ActionRole);
    auto skipBtn = box.addButton("Continue anyway", QMessageBox::AcceptRole);
    box.addButton("Quit", QMessageBox::RejectRole);
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &box, [&]() {
        if (hasScreenCapturePermission())
            box.accept();
    });
    poll.start(1000);
    // "Open System Settings" also closes the box, so re-show it until granted or quit
    while (!hasScreenCapturePermission()) {
        box.exec();
        if (box.clickedButton() == openBtn)
            QDesktopServices::openUrl(QUrl("x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture"));
        else if (box.clickedButton() == skipBtn)
            return true;
        else if (!hasScreenCapturePermission())
            return false; // Quit
    }
    return true;
}
#endif

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    QCommandLineParser parser;
    parser.addHelpOption();
    QCommandLineOption lightOpt("light", "Force light color scheme (default).");
    QCommandLineOption darkOpt("dark", "Force dark color scheme.");
    QCommandLineOption systemOpt("system", "Follow the system color scheme.");
    parser.addOptions({lightOpt, darkOpt, systemOpt});
    parser.process(app);

    Qt::ColorScheme scheme = Qt::ColorScheme::Light;
    if (parser.isSet(darkOpt))
        scheme = Qt::ColorScheme::Dark;
    else if (parser.isSet(systemOpt))
        scheme = Qt::ColorScheme::Unknown;
    QGuiApplication::styleHints()->setColorScheme(scheme);

    QObject::connect(&app, &QApplication::aboutToQuit, []() {
        QApplication::clipboard()->clear();
    });
    int fontId = QFontDatabase::addApplicationFont(":/common/resources/fonts/Lucide.ttf");
    if (fontId != -1) {
        QFontDatabase::applicationFontFamilies(fontId).first();
    } else {
        qWarning("Failed to load icon font.");
        exit(1);
    }   
#ifdef Q_OS_MACOS
    if (!ensureScreenCapturePermission())
        return 0;
#endif
    Screenshot screenshot;
    //screenshot.move(screenshot.screen()->availableGeometry().topLeft() + QPoint(20, 20));
    screenshot.show();
    return app.exec();
}

