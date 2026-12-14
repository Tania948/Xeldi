#pragma once
#include <QElapsedTimer>
#include <QMainWindow>
#include <QMap>
#include <QTimer>

#include "editor/Editor.hpp"

class QAction;
class QLabel;
class QSpinBox;
class QCheckBox;

namespace xeldi::ui {

class CanvasView2D;
class Viewport3D;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    /// En modo tablet (Android o --tablet) la interfaz usa iconos grandes, un menu
    /// compacto ☰ en lugar de la barra de menus y paneles agrupados en pestanas.
    explicit MainWindow(QWidget* parent = nullptr);
    bool isTabletLayout() const { return tablet_; }
    ~MainWindow() override;
    bool openFile(const QString& path);
    void loadExample();
    /// Carga la copia de recuperacion si existe; si no, el ejemplo.
    void loadStartupDocument();
    Editor& editor() { return ed_; }

protected:
    void closeEvent(QCloseEvent*) override;

private:
    void buildActions();
    void buildMenus();
    void buildToolBars();
    void buildDocks();
    void buildTabletBar();
    void refreshActions();
    void updateTitle();
    QAction* act(const std::string& id);
    void registerUiAction(const std::string& id, const QString& label, const QString& shortcut,
                          std::function<void()> fn, const QString& icon = {});

    bool maybeSave();
    void newDocument();
    void openDialog();
    bool save();
    bool saveAs();
    void importPng();
    void exportFramePng();
    void exportSpritesheet();
    void exportObj();
    void about();
    void showStatus(const QString& text);
    /// Android: guarda una copia de recuperacion cuando la app pasa a segundo plano.
    void saveRecovery();
    bool restoreRecovery();

    Editor ed_;
    bool tablet_ = false;
    class QMenu* mainMenu_ = nullptr;  ///< menu compacto (modo tablet)
    int sub_ = 0;
    CanvasView2D* canvas_ = nullptr;
    Viewport3D* viewport_ = nullptr;
    QMap<QString, QAction*> actions_;
    QLabel* statusPos_ = nullptr;
    QLabel* statusInfo_ = nullptr;
    QLabel* statusBunny_ = nullptr;
    QSpinBox* brush_ = nullptr;
    QCheckBox* pixelPerfect_ = nullptr;
    QTimer playTimer_;
    QElapsedTimer playClock_;
    QTimer bunnyTimer_;
    int bunnyFrame_ = 0;
};

}  // namespace xeldi::ui
