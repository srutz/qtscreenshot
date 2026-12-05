

#include "toast.h"
#include <QMainWindow>
#include <QLabel>
#include <QVBoxLayout>
#include <QTimer>
#include <QDebug>
#include <QApplication>


static QMainWindow* getMainWindow(const QWidget *widget) {
    return qobject_cast<QMainWindow *>(widget->window());
}


Toast::Toast(const QString &message, int duration, QWidget *parent)
    : QWidget(parent)
{
    // with a parent the toast is a child widget inside that window. Compositors
    // (Wayland) ignore the position of separate top-level windows, so only
    // toasts without a visible parent window use the top-level variant
    if (!parent) {
        setWindowFlags(Qt::FramelessWindowHint | Qt::Tool | Qt::WindowStaysOnTopHint);
        setAttribute(Qt::WA_ShowWithoutActivating);
    }
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    auto layout = new QVBoxLayout(this);
    auto label = new QLabel(message, this);
    label->setStyleSheet("color: white; background-color: rgba(0, 0, 0, 0.85); padding: 10px; border-radius: 5px;");
    label->setAlignment(Qt::AlignCenter);
    layout->addWidget(label, Qt::AlignCenter);
    layout->setContentsMargins(0, 0, 0, 0);
    setLayout(layout);
    QTimer::singleShot(duration, this, &Toast::deleteLater);
}

void Toast::showAtBottomCenterOf(QWidget *parentWindow)
{
    if (!parentWindow)
        return;
    QRect parentGeometry = parentWindow->geometry();
    int x = parentGeometry.x() + (parentGeometry.width() - this->width()) / 2;
    int y = parentGeometry.y() + parentGeometry.height() - this->height() - 24;
    move(x, y);
    show();
}

void Toast::showToast(const QWidget *widget, const QString &message, int duration)
{
    // Show a toast notification at the bottom center of the main window
    auto mainWindow = getMainWindow(widget);
    if (mainWindow && mainWindow->isVisible()) {
        auto toast = new Toast(message, duration, mainWindow);
        auto label = toast->findChild<QLabel*>();
        label->setWordWrap(true);
        label->setMaximumWidth(qMax(200, mainWindow->width() - 48));
        toast->adjustSize();
        const int x = (mainWindow->width() - toast->width()) / 2;
        const int y = mainWindow->height() - toast->height() - 24;
        toast->move(x, y);
        toast->show();
        toast->raise();
        return;
    }
    Toast *toast = new Toast(message, duration);
    toast->resize(300, 80);
    toast->showAtBottomCenterOf(widget->window());
}


