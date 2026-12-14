#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <QTimer>

#include "app/MainWindow.hpp"
#include "app/Theme.hpp"
#include "app/TouchInput.hpp"

int main(int argc, char** argv) {
#ifdef Q_OS_ANDROID
    // Pixeles nitidos en pantallas de alta densidad: escalar por factores enteros.
    QApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::Round);
#endif
    QApplication app(argc, argv);
    QApplication::setApplicationName("Xeldi");
    QApplication::setApplicationVersion(XELDI_VERSION);
    QApplication::setOrganizationName("Xeldi");
    QApplication::setDesktopFileName("io.github.tania948.Xeldi");
    QApplication::setWindowIcon(QIcon(":/icons/hicolor/256x256/apps/xeldi.png"));

    QCommandLineParser parser;
    parser.setApplicationDescription("Xeldi: pixel art 2D + construccion 3D en voxeles");
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption shot("screenshot", "Guardar una captura de la ventana y salir (documentacion/CI)", "png");
    QCommandLineOption tablet("tablet", "Interfaz para tablet (tactil y lapiz); siempre activa en Android");
    parser.addOption(shot);
    parser.addOption(tablet);
    parser.addPositionalArgument("archivo", "Proyecto .xeldi a abrir");
    parser.process(app);

    bool tabletMode = parser.isSet(tablet);
#ifdef Q_OS_ANDROID
    tabletMode = true;
#endif
    xeldi::ui::TouchPrefs::instance().setTabletMode(tabletMode);
    xeldi::ui::theme::apply(app, tabletMode);

    xeldi::ui::MainWindow w;
    if (!parser.positionalArguments().isEmpty()) w.openFile(parser.positionalArguments().first());
    else w.loadStartupDocument();
#ifdef Q_OS_ANDROID
    w.showMaximized();
#else
    if (tabletMode) w.resize(1280, 800);  // tamano logico tipico de una tablet de 10" en horizontal
    w.show();
#endif
    if (parser.isSet(shot)) {
        QString path = parser.value(shot);
        QTimer::singleShot(1200, &w, [&w, &app, path] {
            w.grab().save(path);
            app.quit();
        });
    }
    return app.exec();
}
