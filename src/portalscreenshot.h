#ifndef PORTALSCREENSHOT_H
#define PORTALSCREENSHOT_H

#include <QPixmap>
#include <functional>

// Takes a full-desktop screenshot through xdg-desktop-portal (works on Wayland).
// The callback receives a null pixmap on failure/cancel, with an error string.
class PortalScreenshot {
public:
    static void grab(std::function<void(QPixmap, QString error)> callback);
    static bool isWayland();
};

#endif
