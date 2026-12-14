#include "app/Viewport3D.hpp"

#include <QMouseEvent>
#include <QPainter>
#include <QPointingDevice>
#include <QTabletEvent>
#include <QTouchEvent>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

#include "app/QtBridge.hpp"
#include "app/Theme.hpp"
#include "engine3d/CameraMath.hpp"

namespace xeldi::ui {

Viewport3D::Viewport3D(Editor& ed, QWidget* parent) : QWidget(parent), ed_(ed) {
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAttribute(Qt::WA_AcceptTouchEvents);
    setMinimumSize(200, 200);
    setCursor(Qt::CrossCursor);
    connect(&TouchPrefs::instance(), &TouchPrefs::changed, this, qOverload<>(&QWidget::update));
    sub_ = ed_.subscribe([this](unsigned f) {
        if (f & (ChangeScene3D | ChangeDocument | ChangeHistory | ChangeSelection)) update();
    });
}

Viewport3D::~Viewport3D() { ed_.unsubscribe(sub_); }

void Viewport3D::setPixelScale(int s) {
    scale_ = std::clamp(s, 1, 4);
    update();
}

PointerInput Viewport3D::toRender(QPointF p, bool primary) const {
    return PointerInput{float(p.x() / scale_), float(p.y() / scale_), 1.0f, primary};
}

void Viewport3D::paintEvent(QPaintEvent*) {
    const auto& d = ed_.doc();
    RenderOptions opt;
    opt.hoverCell = hover_;
    opt.gridHalfExtent = std::max(16, std::max(d.width, d.height) / 2);
    const Image& img = renderer_.render(d.scene, d.scene.camera, rw(), rh(), opt);
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.drawImage(QRect(0, 0, rw() * scale_, rh() * scale_), toQImage(img));
    if (rw() * scale_ < width() || rh() * scale_ < height()) {
        p.fillRect(QRect(rw() * scale_, 0, width(), height()), theme::kWorkspace);
        p.fillRect(QRect(0, rh() * scale_, width(), height()), theme::kWorkspace);
    }

    // Etiqueta de vista + plano activo (estilo ventanita retro).
    const auto& cam = d.scene.camera;
    QString view = cam.ortho ? tr("Ortográfica") : tr("Perspectiva");
    const Workplane* pl = d.scene.activeWorkplane < int(d.scene.workplanes.size())
                              ? &d.scene.workplanes[d.scene.activeWorkplane] : nullptr;
    QString text = view + "  ·  " + (pl ? qs(pl->name) : tr("sin plano"));
    QFontMetrics fm(font());
    QRect box(10, 10, fm.horizontalAdvance(text) + 20, fm.height() + 10);
    p.setPen(QPen(theme::kPlum, 2));
    p.setBrush(QColor(0xFF, 0xF8, 0xFA, 230));
    p.drawRoundedRect(box, 8, 8);
    p.setPen(theme::kText);
    p.drawText(box, Qt::AlignCenter, text);

    QString help = TouchPrefs::instance().tabletMode()
                       ? (TouchPrefs::instance().stylusOnly()
                              ? tr("Lápiz: herramienta · 1 dedo: orbitar · 2 dedos: zoom y mover")
                              : tr("1 dedo: herramienta · 2 dedos: zoom y mover · 3 dedos: orbitar"))
                       : tr("Rueda: zoom · Botón central/derecho: orbitar · Shift: desplazar");
    p.setPen(QColor(0x8C, 0x74, 0x80));
    p.drawText(QRect(10, height() - fm.height() - 8, width() - 20, fm.height() + 4), Qt::AlignLeft, help);
    p.setPen(QPen(theme::kPlum, 2));
    p.setBrush(Qt::NoBrush);
    p.drawRect(rect().adjusted(1, 1, -1, -1));
}

void Viewport3D::updateHover(QPointF pos) {
    auto h = ed_.hoverCell(float(pos.x() / scale_), float(pos.y() / scale_), rw(), rh());
    if (h != hover_) {
        hover_ = h;
        if (h) emit statusText(tr("Celda %1, %2, %3").arg(h->x).arg(h->y).arg(h->z));
        else emit statusText(QString());
        update();
    }
}

void Viewport3D::mousePressEvent(QMouseEvent* e) {
    setFocus();
    lastMouse_ = e->position().toPoint();
    bool alt = e->modifiers() & Qt::AltModifier;
    bool shift = e->modifiers() & Qt::ShiftModifier;
    if (e->button() == Qt::MiddleButton || e->button() == Qt::RightButton || (e->button() == Qt::LeftButton && alt)) {
        drag_ = shift ? Drag::Pan : Drag::Orbit;
        setCursor(drag_ == Drag::Pan ? Qt::ClosedHandCursor : Qt::SizeAllCursor);
        return;
    }
    if (e->button() == Qt::LeftButton) {
        drag_ = Drag::Tool;
        ed_.beginStroke3D(toRender(e->position(), !(e->modifiers() & Qt::ControlModifier)), rw(), rh());
    }
}

void Viewport3D::mouseMoveEvent(QMouseEvent* e) {
    QPoint pos = e->position().toPoint();
    QPoint delta = pos - lastMouse_;
    lastMouse_ = pos;
    auto& cam = ed_.camera();
    switch (drag_) {
        case Drag::Orbit:
            orbitCamera(cam, -delta.x() * 0.5f, delta.y() * 0.5f);
            ed_.cameraChanged();
            return;
        case Drag::Pan:
            panCamera(cam, float(delta.x()), float(delta.y()), height());
            ed_.cameraChanged();
            return;
        case Drag::Tool:
            ed_.moveStroke3D(toRender(e->position(), !(e->modifiers() & Qt::ControlModifier)), rw(), rh());
            updateHover(e->position());
            return;
        case Drag::None:
            updateHover(e->position());
            return;
    }
}

void Viewport3D::mouseReleaseEvent(QMouseEvent*) {
    if (drag_ == Drag::Tool) ed_.endStroke3D();
    drag_ = Drag::None;
    setCursor(Qt::CrossCursor);
}

void Viewport3D::wheelEvent(QWheelEvent* e) {
    float steps = e->angleDelta().y() / 120.0f;
    zoomCamera(ed_.camera(), std::pow(0.88f, steps));
    ed_.cameraChanged();
}

void Viewport3D::leaveEvent(QEvent*) {
    hover_.reset();
    update();
}

bool Viewport3D::event(QEvent* e) {
    switch (e->type()) {
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd:
        case QEvent::TouchCancel:
            return touchEvent(static_cast<QTouchEvent*>(e));
        default:
            return QWidget::event(e);
    }
}

void Viewport3D::tabletEvent(QTabletEvent* e) {
    e->accept();
    TouchPrefs::instance().noteStylusSeen();
    float pressure = float(std::clamp(e->pressure(), 0.0, 1.0));
    auto in = [&] {
        PointerInput p = toRender(e->position(), !isEraserTip(e) && !(e->buttons() & Qt::RightButton));
        p.pressure = pressure;
        return p;
    };
    switch (e->type()) {
        case QEvent::TabletPress:
            if (touchMode_ == TouchMode::Tool) ed_.cancelStroke3D();
            touchMode_ = TouchMode::None;
            setFocus();
            stylusDown_ = true;
            ed_.beginStroke3D(in(), rw(), rh());
            break;
        case QEvent::TabletMove:
            if (stylusDown_) ed_.moveStroke3D(in(), rw(), rh());
            updateHover(e->position());
            break;
        case QEvent::TabletRelease:
            if (stylusDown_) ed_.endStroke3D();
            stylusDown_ = false;
            break;
        default:
            break;
    }
}

bool Viewport3D::touchEvent(QTouchEvent* e) {
    if (e->device() && e->device()->type() != QInputDevice::DeviceType::TouchScreen) return QWidget::event(e);
    if (e->type() == QEvent::TouchCancel) {
        if (touchMode_ == TouchMode::Tool) ed_.cancelStroke3D();
        touchMode_ = TouchMode::None;
        touch_.reset();
        return true;
    }
    if (stylusDown_) return true;
    if (e->type() == QEvent::TouchBegin) {
        touch_.reset();
        touchMode_ = TouchMode::None;
        setFocus();
    }
    int prev = touch_.fingers();
    int n = touch_.update(e->points());
    const bool stylusOnly = TouchPrefs::instance().stylusOnly();
    auto& cam = ed_.camera();

    if (touchMode_ == TouchMode::None && n >= 1) {
        if (n == 1 && !stylusOnly) {
            touchMode_ = TouchMode::Tool;
            ed_.beginStroke3D(toRender(touch_.centroid(), true), rw(), rh());
        } else {
            touchMode_ = n == 1 ? TouchMode::Orbit : TouchMode::Navigate;
        }
    } else if (touchMode_ == TouchMode::Tool && n >= 2) {
        ed_.cancelStroke3D();
        touchMode_ = TouchMode::Navigate;
    } else if (touchMode_ == TouchMode::Tool && n == 1) {
        ed_.moveStroke3D(toRender(touch_.centroid(), true), rw(), rh());
        updateHover(touch_.centroid());
    } else if (n >= 1 && n == prev) {
        QPointF d = touch_.deltaCentroid();
        // 1 dedo (con rechazo de palma) o 3 dedos: orbitar. 2 dedos: pellizco + mover.
        if ((touchMode_ == TouchMode::Orbit && n == 1) || n >= 3) {
            orbitCamera(cam, float(-d.x() * 0.5), float(d.y() * 0.5));
        } else if (n == 2) {
            double s = touch_.deltaScale();
            if (std::fabs(s - 1.0) > 1e-4) zoomCamera(cam, float(1.0 / s));
            panCamera(cam, float(d.x()), float(d.y()), height());
        }
        if (n >= 2) touchMode_ = TouchMode::Navigate;
        ed_.cameraChanged();
    }

    if (e->type() == QEvent::TouchEnd || n == 0) {
        if (touchMode_ == TouchMode::Tool) {
            ed_.endStroke3D();
        } else if (touch_.isTap()) {  // 2 dedos = deshacer, 3 = rehacer
            if (touch_.maxFingers() == 2) ed_.undo();
            else if (touch_.maxFingers() == 3) ed_.redo();
        }
        touchMode_ = TouchMode::None;
        touch_.reset();
    }
    return true;
}

}  // namespace xeldi::ui
