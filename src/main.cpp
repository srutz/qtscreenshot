
#include <QApplication>
#include <QScreen>
#include <QClipboard>
#include <QFontDatabase>
#include <QStyleHints>
#include <QCommandLineParser>
#include "screenshot.h"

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
        QString iconFontFamily = QFontDatabase::applicationFontFamilies(fontId).first();
        qDebug() << "Icon font loaded:" << iconFontFamily;
    } else {
        qWarning("Failed to load icon font.");
        exit(1);
    }   
    Screenshot screenshot;
    //screenshot.move(screenshot.screen()->availableGeometry().topLeft() + QPoint(20, 20));
    screenshot.show();
    return app.exec();
}

