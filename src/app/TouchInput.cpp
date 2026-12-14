#include "app/TouchInput.hpp"

#include <QEventPoint>
#include <QPointingDevice>
#include <QTabletEvent>
#include <cmath>

namespace xeldi::ui {

TouchPrefs& TouchPrefs::instance() {
    static TouchPrefs prefs;
    return prefs;
}

void TouchPrefs::setTabletMode(bool on) {
    if (on == tabletMode_) return;
    tabletMode_ = on;
    emit changed();
}

void TouchPrefs::setStylusOnly(bool on) {
    if (on == stylusOnly_) return;
    stylusOnly_ = on;
    emit changed();
}

void TouchPrefs::noteStylusSeen() {
    if (stylusSeen_) return;
    stylusSeen_ = true;
    // Quien usa lapiz casi siempre apoya la mano: activar el rechazo de palma una vez.
    setStylusOnly(true);
}

bool isEraserTip(const QTabletEvent* e) {
    return e->pointerType() == QPointingDevice::PointerType::Eraser;
}

void TouchTracker::reset() {
    count_ = maxFingers_ = 0;
    centroid_ = prevCentroid_ = startCentroid_ = {};
    spread_ = prevSpread_ = startSpread_ = 0;
    moved_ = false;
    clock_.invalidate();
}

int TouchTracker::update(const QList<QEventPoint>& points) {
    QPointF sum;
    int n = 0;
    for (const auto& p : points) {
        if (p.state() == QEventPoint::Released) continue;
        sum += p.position();
        ++n;
    }
    if (n == 0) {
        count_ = 0;
        return 0;
    }
    QPointF c = sum / n;
    double spread = 0;
    for (const auto& p : points) {
        if (p.state() == QEventPoint::Released) continue;
        spread += std::hypot(p.position().x() - c.x(), p.position().y() - c.y());
    }
    spread /= n;

    if (!clock_.isValid()) {
        clock_.start();
        startCentroid_ = c;
        startSpread_ = spread;
    }
    if (n != count_) {
        // Nuevo dedo o dedo levantado: nueva referencia, sin saltos.
        prevCentroid_ = c;
        prevSpread_ = spread;
        if (n > count_) {
            startCentroid_ = c;
            startSpread_ = spread;
        }
    } else {
        prevCentroid_ = centroid_;
        prevSpread_ = spread_;
    }
    centroid_ = c;
    spread_ = spread;
    count_ = n;
    maxFingers_ = std::max(maxFingers_, n);
    QPointF d = c - startCentroid_;
    if (std::hypot(d.x(), d.y()) > kTapMoveTolerance || std::fabs(spread - startSpread_) > kTapMoveTolerance)
        moved_ = true;
    return n;
}

double TouchTracker::deltaScale() const {
    if (prevSpread_ < 8.0 || spread_ < 8.0) return 1.0;  // dedos casi juntos: sin zoom
    return spread_ / prevSpread_;
}

bool TouchTracker::isTap() const { return !moved_ && clock_.isValid() && clock_.elapsed() <= kTapMaxMs; }

}  // namespace xeldi::ui
