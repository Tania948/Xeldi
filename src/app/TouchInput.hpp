#pragma once
// Entrada tactil y de lapiz (tablets): preferencias compartidas y un rastreador
// de dedos para gestos de navegacion. Convierte eventos Qt a algo simple que
// los lienzos traducen a PointerInput / camara.
//
// Gestos (en el lienzo 2D y en el viewport 3D):
//   * lapiz                -> herramienta (con presion; la goma del lapiz borra)
//   * 1 dedo               -> herramienta; con "Solo el lapiz dibuja" -> mover (2D) u orbitar (3D)
//   * 2 dedos              -> pellizcar = zoom, arrastrar = mover
//   * 3 dedos (3D)         -> orbitar
//   * toque con 2 dedos    -> deshacer
//   * toque con 3 dedos    -> rehacer
#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QPointF>

class QEventPoint;
class QTabletEvent;

namespace xeldi::ui {

/// Preferencias de entrada tactil, compartidas por todas las vistas.
class TouchPrefs : public QObject {
    Q_OBJECT
public:
    static TouchPrefs& instance();

    /// Interfaz para tablet (iconos grandes, menu compacto). Siempre activa en Android.
    bool tabletMode() const { return tabletMode_; }
    void setTabletMode(bool on);
    /// Rechazo de palma: los dedos solo navegan y el lapiz dibuja.
    bool stylusOnly() const { return stylusOnly_; }
    void setStylusOnly(bool on);
    /// Llamar cuando llega un evento de lapiz: la primera vez activa "solo el lapiz dibuja".
    void noteStylusSeen();

signals:
    void changed();

private:
    TouchPrefs() = default;
    bool tabletMode_ = false;
    bool stylusOnly_ = false;
    bool stylusSeen_ = false;
};

/// true si el evento de tableta viene de la goma del lapiz (o del boton lateral de borrar).
bool isEraserTip(const QTabletEvent* e);

/// Sigue los dedos presionados y entrega desplazamiento/escala incrementales.
/// Cuando cambia el numero de dedos se reinicia la referencia para que no haya saltos.
class TouchTracker {
public:
    void reset();
    /// Actualiza con los puntos del evento. Devuelve el numero de dedos presionados.
    int update(const QList<QEventPoint>& points);

    int fingers() const { return count_; }
    int maxFingers() const { return maxFingers_; }
    QPointF centroid() const { return centroid_; }
    /// Movimiento del centro desde la actualizacion anterior.
    QPointF deltaCentroid() const { return centroid_ - prevCentroid_; }
    /// Factor de pellizco desde la actualizacion anterior (1 = sin cambio).
    double deltaScale() const;
    /// Toque corto y quieto (para deshacer/rehacer con varios dedos).
    bool isTap() const;
    qint64 elapsedMs() const { return clock_.isValid() ? clock_.elapsed() : 0; }

    static constexpr double kTapMoveTolerance = 18.0;  ///< pixeles logicos
    static constexpr qint64 kTapMaxMs = 320;

private:
    QElapsedTimer clock_;
    int count_ = 0, maxFingers_ = 0;
    QPointF centroid_, prevCentroid_, startCentroid_;
    double spread_ = 0, prevSpread_ = 0, startSpread_ = 0;
    bool moved_ = false;
};

}  // namespace xeldi::ui
