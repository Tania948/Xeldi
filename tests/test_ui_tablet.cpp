// Prueba de la interfaz de tablet (offscreen): dedos, gestos y lapiz con
// eventos sinteticos de Qt, como llegarian en Android.
#include <QApplication>
#include <QDockWidget>
#include <QPointingDevice>
#include <QTabletEvent>
#include <QTest>
#include <QToolButton>
#include <QToolBar>

#include "Test.hpp"
#include "app/CanvasView2D.hpp"
#include "app/MainWindow.hpp"
#include "app/Theme.hpp"
#include "app/TouchInput.hpp"
#include "app/Viewport3D.hpp"

using namespace xeldi;
using namespace xeldi::ui;

static int g_argc = 1;
static char g_arg0[] = "test_ui_tablet";
static char* g_argv[] = {g_arg0, nullptr};

// Centro en el widget del pixel (x, y) del lienzo, justo despues de fitToView().
static QPoint pixelPos(CanvasView2D* c, const Document& d, int x, int y) {
    float z = c->zoom();
    double ox = (c->width() - d.width * z) / 2.0, oy = (c->height() - d.height * z) / 2.0;
    return QPoint(int(ox + (x + 0.5) * z), int(oy + (y + 0.5) * z));
}

static void sendTablet(QWidget* w, const QPointingDevice* dev, QEvent::Type t, QPointF p, qreal pressure,
                       Qt::MouseButtons buttons) {
    Qt::MouseButton b = t == QEvent::TabletMove ? Qt::NoButton : Qt::LeftButton;
    QTabletEvent e(t, dev, p, w->mapToGlobal(p), pressure, 0, 0, 0, 0, 0, Qt::NoModifier, b, buttons);
    QApplication::sendEvent(w, &e);
}

TEST("interfaz de tablet: dedos, pellizco, toques y lapiz") {
    QApplication app(g_argc, g_argv);
    TouchPrefs::instance().setTabletMode(true);
    theme::apply(app, true);
    QPointingDevice* screen = QTest::createTouchDevice(QInputDevice::DeviceType::TouchScreen);
    QPointingDevice pen("lapiz", 1001, QInputDevice::DeviceType::Stylus, QPointingDevice::PointerType::Pen,
                        QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 3);
    QPointingDevice eraser("goma", 1001, QInputDevice::DeviceType::Stylus, QPointingDevice::PointerType::Eraser,
                           QInputDevice::Capability::Position | QInputDevice::Capability::Pressure, 1, 3);
    {
        MainWindow w;
        CHECK(w.isTabletLayout());
        w.resize(1280, 800);
        w.show();
        QApplication::processEvents();
        CHECK(w.findChild<QToolButton*>("menuButton") != nullptr);
        CHECK_EQ(int(w.findChildren<QDockWidget*>().size()), 5);

        auto* canvas = w.findChild<CanvasView2D*>();
        auto* view3d = w.findChild<Viewport3D*>();
        CHECK(canvas && view3d);
        Editor& ed = w.editor();
        ed.setDocument(Document::createBlank(32, 32));
        QApplication::processEvents();  // que se aplique el layout antes de calcular posiciones
        w.grab();
        canvas->fitToView();
        const Document& d = ed.doc();
        ed.setPrimaryColor(0xE86A92FFu);
        ed.setTool2D(Tool2D::Pencil);
        ed.setBrushSize(1);

        // 1 dedo dibuja.
        QTest::touchEvent(canvas, screen).press(0, pixelPos(canvas, d, 4, 4));
        QApplication::processEvents();
        QTest::touchEvent(canvas, screen).move(0, pixelPos(canvas, d, 10, 4));
        QApplication::processEvents();
        QTest::touchEvent(canvas, screen).release(0, pixelPos(canvas, d, 10, 4));
        QApplication::processEvents();
        const Image* cel = d.cel(ed.currentLayer(), 0);
        CHECK(cel && cel->pixel(7, 4) == 0xE86A92FFu);
        CHECK(ed.history().canUndo());

        // Toque con 2 dedos = deshacer.
        QTest::touchEvent(canvas, screen).press(0, QPoint(100, 100)).press(1, QPoint(200, 100));
        QApplication::processEvents();
        QTest::touchEvent(canvas, screen).release(0, QPoint(100, 100)).release(1, QPoint(200, 100));
        QApplication::processEvents();
        CHECK(d.cel(ed.currentLayer(), 0) == nullptr || d.cel(ed.currentLayer(), 0)->isFullyTransparent());
        CHECK(ed.history().canRedo());

        // Toque con 3 dedos = rehacer.
        QTest::touchEvent(canvas, screen).press(0, QPoint(100, 100)).press(1, QPoint(150, 100)).press(2, QPoint(200, 100));
        QApplication::processEvents();
        QTest::touchEvent(canvas, screen).release(0, QPoint(100, 100)).release(1, QPoint(150, 100)).release(2, QPoint(200, 100));
        QApplication::processEvents();
        CHECK(d.cel(ed.currentLayer(), 0) && d.cel(ed.currentLayer(), 0)->pixel(7, 4) == 0xE86A92FFu);

        // Pellizco con 2 dedos = zoom, sin pintar ni tocar el historial.
        auto undoLabel = ed.history().undoLabel();
        float z0 = canvas->zoom();
        QPoint c(canvas->width() / 2, canvas->height() / 2);
        QTest::touchEvent(canvas, screen).press(0, c - QPoint(40, 0)).press(1, c + QPoint(40, 0));
        QApplication::processEvents();
        for (int i = 1; i <= 10; ++i)
            QTest::touchEvent(canvas, screen).move(0, c - QPoint(40 + i * 12, 0)).move(1, c + QPoint(40 + i * 12, 0));
        QApplication::processEvents();
        QTest::touchEvent(canvas, screen).release(0, c - QPoint(160, 0)).release(1, c + QPoint(160, 0));
        QApplication::processEvents();
        CHECK(canvas->zoom() > z0 * 2.5f);
        CHECK(std::fabs(canvas->zoom() - std::round(canvas->zoom())) < 0.01f);  // zoom entero = pixeles nitidos
        CHECK(ed.history().undoLabel() == undoLabel);

        // Lapiz: dibuja, y activa el rechazo de palma.
        canvas->fitToView();
        CHECK(!TouchPrefs::instance().stylusOnly());
        ed.actions().trigger("edit.undo");
        sendTablet(canvas, &pen, QEvent::TabletPress, pixelPos(canvas, d, 2, 20), 0.6, Qt::LeftButton);
        sendTablet(canvas, &pen, QEvent::TabletMove, pixelPos(canvas, d, 8, 20), 0.6, Qt::LeftButton);
        sendTablet(canvas, &pen, QEvent::TabletRelease, pixelPos(canvas, d, 8, 20), 0, Qt::NoButton);
        CHECK(d.cel(ed.currentLayer(), 0) && d.cel(ed.currentLayer(), 0)->pixel(5, 20) == 0xE86A92FFu);
        CHECK(TouchPrefs::instance().stylusOnly());

        // Goma del lapiz: borra y deja la herramienta como estaba.
        sendTablet(canvas, &eraser, QEvent::TabletPress, pixelPos(canvas, d, 2, 20), 1, Qt::LeftButton);
        sendTablet(canvas, &eraser, QEvent::TabletMove, pixelPos(canvas, d, 8, 20), 1, Qt::LeftButton);
        sendTablet(canvas, &eraser, QEvent::TabletRelease, pixelPos(canvas, d, 8, 20), 0, Qt::NoButton);
        CHECK(d.cel(ed.currentLayer(), 0) == nullptr || d.cel(ed.currentLayer(), 0)->pixel(5, 20) == 0);
        CHECK(ed.tool2D() == Tool2D::Pencil);

        // Con "solo el lapiz dibuja", 1 dedo mueve el lienzo y no pinta.
        auto labelBefore = ed.history().undoLabel();
        QTest::touchEvent(canvas, screen).press(0, pixelPos(canvas, d, 16, 10));
        QApplication::processEvents();
        QTest::touchEvent(canvas, screen).move(0, pixelPos(canvas, d, 20, 10));
        QApplication::processEvents();
        QTest::touchEvent(canvas, screen).release(0, pixelPos(canvas, d, 20, 10));
        QApplication::processEvents();
        CHECK(ed.history().undoLabel() == labelBefore);
        CHECK(d.cel(ed.currentLayer(), 0) == nullptr || d.cel(ed.currentLayer(), 0)->pixel(18, 10) == 0);

        // 3D: sin rechazo de palma, 1 dedo coloca voxeles; toque con 2 dedos deshace.
        CHECK(ed.actions().trigger("touch.stylus_only"));
        CHECK(!TouchPrefs::instance().stylusOnly());
        std::size_t vox = ed.doc().scene.voxels.voxelCount();
        QPoint vc(view3d->width() / 2, view3d->height() / 2);
        QTest::touchEvent(view3d, screen).press(0, vc);
        QApplication::processEvents();
        QTest::touchEvent(view3d, screen).release(0, vc);
        QApplication::processEvents();
        CHECK(ed.doc().scene.voxels.voxelCount() != vox);
        QTest::touchEvent(view3d, screen).press(0, vc).press(1, vc + QPoint(80, 0));
        QApplication::processEvents();
        QTest::touchEvent(view3d, screen).release(0, vc).release(1, vc + QPoint(80, 0));
        QApplication::processEvents();
        CHECK_EQ(ed.doc().scene.voxels.voxelCount(), vox);

        // 3D: 2 dedos que se separan = zoom de camara, sin voxeles nuevos.
        float dist0 = ed.camera().distance;
        QTest::touchEvent(view3d, screen).press(0, vc - QPoint(30, 0)).press(1, vc + QPoint(30, 0));
        QApplication::processEvents();
        for (int i = 1; i <= 6; ++i)
            QTest::touchEvent(view3d, screen).move(0, vc - QPoint(30 + i * 15, 0)).move(1, vc + QPoint(30 + i * 15, 0));
        QApplication::processEvents();
        QTest::touchEvent(view3d, screen).release(0, vc - QPoint(120, 0)).release(1, vc + QPoint(120, 0));
        QApplication::processEvents();
        CHECK(ed.camera().distance < dist0);
        CHECK_EQ(ed.doc().scene.voxels.voxelCount(), vox);
        w.grab();
    }
}

TEST_MAIN()
