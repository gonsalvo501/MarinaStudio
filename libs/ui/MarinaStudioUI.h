/*
 * Marina Studio Native UI Module (Clip Studio Paint Pro/EX Interface)
 * Header-only C++/Qt module integrated into KisMainWindow.
 *
 * Includes:
 *   - CSP Deep-Charcoal Dark & Light themes + instant toggle
 *   - 4-column studio layout + Animation EX bottom mode
 *   - Native C++ Brush Size (5-col), Tool Sliders, Intermediate Color (4-corner),
 *     Quick Access (3 tabs), Selection Launcher (auto-visible on selection),
 *     Canvas Bottom Bar, CSP default shortcuts, and "Migrar desde Clip Studio" wizard.
 */

#ifndef MARINASTUDIO_UI_H
#define MARINASTUDIO_UI_H

#include <cmath>
#include <memory>
#include <QAction>
#include <QApplication>
#include <QColor>
#include <QComboBox>
#include <QCompleter>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPointer>
#include <QPushButton>
#include <QScreen>
#include <QRect>
#include <QScrollArea>
#include <QSet>
#include <QSize>
#include <QSlider>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QWidget>

#include <KoColor.h>
#include <KoColorSpaceRegistry.h>
#include "KisMainWindow.h"
#include "KisViewManager.h"
#include "kis_action_manager.h"
#include "kis_canvas_resource_provider.h"
#include "kis_config.h"
#include "kis_selection.h"
#include <kactioncollection.h>

#include "Marina3DStudio.h"
#include "MarinaSubViewAndActions.h"
#include "MarinaStoryEditor.h"
#include "MarinaAssetsHub.h"
#include "MarinaColorizePro.h"
#include "MarinaSmartBalloonsAndCam.h"
#include "MarinaDrawPro.h"
#include "MarinaRulersPro.h"
#include "MarinaAnimAndProdPro.h"
#include "MarinaComicAndLayerPro.h"
#include "MarinaProTools.h"
#include "MarinaSutImporter.h"
#include "MarinaVectorLineart.h"

namespace MarinaStudioUI
{

inline QString darkStyleSheet()
{
    return QStringLiteral(R"(
/* Marina Studio Deep-Charcoal Clip Studio Paint Theme */
QMainWindow, QWidget {
    background-color: #2b2b2b;
    color: #d4d4d4;
    font-size: 11px;
}
QMainWindow::separator {
    background-color: #161616;
    width: 2px;
    height: 2px;
}
QDockWidget {
    border: 1px solid #1a1a1a;
    color: #cfcfcf;
}
QDockWidget::title {
    background-color: #232323;
    padding: 3px 6px;
    border-bottom: 1px solid #161616;
    font-size: 10px;
    font-weight: 600;
    color: #c2c2c2;
    text-align: left;
}
QTabBar::tab {
    background-color: #222222;
    color: #9e9e9e;
    border: 1px solid #161616;
    border-bottom: none;
    padding: 3px 8px;
    margin-right: 1px;
    font-size: 10px;
}
QTabBar::tab:selected {
    background-color: #323232;
    color: #f0f0f0;
    border-top: 2px solid #4a7eb5;
}
QTabBar::tab:hover:!selected {
    background-color: #2c2c2c;
    color: #dcdcdc;
}
QToolBar {
    background-color: #242424;
    border-bottom: 1px solid #141414;
    spacing: 2px;
    padding: 2px 4px;
}
QToolBar QToolButton {
    background-color: transparent;
    border: 1px solid transparent;
    border-radius: 2px;
    padding: 3px 5px;
    color: #dcdcdc;
}
QToolBar QToolButton:hover {
    background-color: #3a3a3a;
    border-color: #4d4d4d;
}
QToolBar QToolButton:checked, QToolBar QToolButton:pressed {
    background-color: #3a608a;
    border-color: #5b8ec4;
    color: #ffffff;
}
QPushButton {
    background-color: #343434;
    color: #dcdcdc;
    border: 1px solid #1d1d1d;
    border-radius: 2px;
    padding: 3px 6px;
}
QPushButton:hover {
    background-color: #404040;
}
QPushButton:checked, QPushButton:pressed {
    background-color: #3a608a;
    border-color: #5b8ec4;
    color: #ffffff;
}
QSlider::groove:horizontal {
    height: 6px;
    background: #1a1a1a;
    border: 1px solid #121212;
    border-radius: 3px;
}
QSlider::sub-page:horizontal {
    background: #4b7db3;
    border-radius: 3px;
}
QSlider::handle:horizontal {
    background: #dcdcdc;
    border: 1px solid #1a1a1a;
    width: 11px;
    height: 11px;
    margin: -3px 0;
    border-radius: 5px;
}
QScrollBar:vertical {
    background: #1e1e1e;
    width: 8px;
    margin: 0;
}
QScrollBar::handle:vertical {
    background: #4a4a4a;
    min-height: 20px;
    border-radius: 3px;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    height: 0px;
    width: 0px;
}
QScrollBar:horizontal {
    background: #1e1e1e;
    height: 8px;
    margin: 0;
}
QScrollBar::handle:horizontal {
    background: #4a4a4a;
    min-width: 20px;
    border-radius: 3px;
}
QMenuBar {
    background-color: #202020;
    color: #d0d0d0;
    border-bottom: 1px solid #141414;
}
QMenuBar::item:selected, QMenu::item:selected {
    background-color: #3a608a;
    color: #ffffff;
}
QMenu {
    background-color: #272727;
    color: #dedede;
    border: 1px solid #151515;
}
QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox {
    background-color: #1c1c1c;
    color: #e2e2e2;
    border: 1px solid #353535;
    border-radius: 2px;
    padding: 1px 4px;
}
QStatusBar {
    background-color: #222222;
    color: #bdbdbd;
    border-top: 1px solid #151515;
}
)");
}

inline QString lightStyleSheet()
{
    return QStringLiteral(R"(
/* Marina Studio Light Clip Studio Paint Theme (Complete) */
QMainWindow, QWidget {
    background-color: #dcdcdc;
    color: #1e1e1e;
    font-size: 11px;
}
QMainWindow::separator {
    background-color: #b0b0b0;
    width: 2px;
    height: 2px;
}
QDockWidget {
    border: 1px solid #a8a8a8;
    color: #1e1e1e;
}
QDockWidget::title {
    background-color: #c8c8c8;
    padding: 3px 6px;
    border-bottom: 1px solid #a8a8a8;
    font-size: 10px;
    font-weight: 600;
    color: #222222;
}
QTabBar::tab {
    background-color: #c6c6c6;
    color: #333333;
    border: 1px solid #a4a4a4;
    border-bottom: none;
    border-top-left-radius: 3px;
    border-top-right-radius: 3px;
    padding: 3px 7px;
    margin-right: 1px;
    font-size: 10px;
}
QTabBar::tab:selected {
    background-color: #eaeaea;
    color: #000000;
    font-weight: 600;
    border-top: 2px solid #2f78c4;
}
QTabBar::tab:hover:!selected {
    background-color: #d4d4d4;
}
QToolBar {
    background-color: #cfcfcf;
    border-bottom: 1px solid #a6a6a6;
    spacing: 2px;
    padding: 2px 4px;
}
QToolBar QToolButton, QPushButton {
    background-color: #e4e4e4;
    color: #1f1f1f;
    border: 1px solid #a6a6a6;
    border-radius: 2px;
    padding: 3px 6px;
}
QToolBar QToolButton:hover, QPushButton:hover {
    background-color: #f0f0f0;
}
QToolBar QToolButton:checked, QPushButton:checked, QPushButton:pressed {
    background-color: #2f78c4;
    border-color: #215b98;
    color: #ffffff;
}
QMenuBar {
    background-color: #d2d2d2;
    color: #1e1e1e;
    border-bottom: 1px solid #a6a6a6;
}
QMenuBar::item:selected, QMenu::item:selected {
    background-color: #2f78c4;
    color: #ffffff;
}
QMenu {
    background-color: #ececec;
    color: #1e1e1e;
    border: 1px solid #a4a4a4;
}
QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QListWidget, QPlainTextEdit {
    background-color: #f6f6f6;
    color: #1a1a1a;
    border: 1px solid #a4a4a4;
    border-radius: 2px;
    padding: 1px 4px;
}
QSlider::groove:horizontal {
    height: 6px;
    background: #b5b5b5;
    border-radius: 3px;
}
QSlider::sub-page:horizontal {
    background: #2f78c4;
    border-radius: 3px;
}
QSlider::handle:horizontal {
    background: #ffffff;
    border: 1px solid #666666;
    width: 11px;
    height: 11px;
    margin: -3px 0;
    border-radius: 5px;
}
QScrollBar:vertical {
    background: #d0d0d0;
    width: 8px;
}
QScrollBar::handle:vertical {
    background: #9a9a9a;
    min-height: 20px;
    border-radius: 3px;
}
QScrollBar:horizontal {
    background: #d0d0d0;
    height: 8px;
}
QScrollBar::handle:horizontal {
    background: #9a9a9a;
    min-width: 20px;
    border-radius: 3px;
}
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal {
    height: 0px;
    width: 0px;
}
QStatusBar {
    background-color: #c8c8c8;
    color: #222222;
    border-top: 1px solid #a4a4a4;
}
)");
}

// ============================================================================
// 1. Brush Size 5-column circle grid docker
// ============================================================================
class BrushSizeCircleButton : public QPushButton
{
public:
    BrushSizeCircleButton(qreal sizePx, QWidget *parent = nullptr)
        : QPushButton(parent)
        , m_sizePx(sizePx)
    {
        setCheckable(true);
        setFixedSize(28, 34);
        setToolTip(QString::number(sizePx) + QStringLiteral(" px"));
        setStyleSheet(QStringLiteral(
            "QPushButton { background-color: #1e1e1e; border: 1px solid #2a2a2a; padding: 0; }"
            "QPushButton:hover { background-color: #2f2f2f; }"
            "QPushButton:checked { background-color: #3a608a; border-color: #5b8ec4; }"));
    }

    qreal sizePx() const { return m_sizePx; }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        QPushButton::paintEvent(event);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const double norm = std::log(std::max(1.0, static_cast<double>(m_sizePx))) / std::log(1000.0);
        const double diameter = std::max(4.0, std::min(20.0, 2.0 + norm * 18.0));
        const double cx = width() / 2.0;
        const double cy = 11.5;

        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(240, 240, 240));
        painter.drawEllipse(
            static_cast<int>(std::round(cx - diameter / 2.0)),
            static_cast<int>(std::round(cy - diameter / 2.0)),
            static_cast<int>(std::round(diameter)),
            static_cast<int>(std::round(diameter)));

        painter.setPen(QPen(QColor(200, 200, 200)));
        QFont f = painter.font();
        f.setPointSize(6);
        painter.setFont(f);
        painter.drawText(0, 22, width(), 11, Qt::AlignCenter, QString::number(m_sizePx));
    }

private:
    qreal m_sizePx;
};

inline QDockWidget *createBrushSizeDocker(KisMainWindow *win, KisViewManager *viewManager)
{
    if (auto *existing = win->findChild<QDockWidget *>(QStringLiteral("MarinaBrushSizeDocker"))) {
        return existing;
    }

    auto *dock = new QDockWidget(QStringLiteral("Brush Size"), win);
    dock->setObjectName(QStringLiteral("MarinaBrushSizeDocker"));

    auto *root = new QWidget(dock);
    auto *outer = new QVBoxLayout(root);
    outer->setContentsMargins(2, 2, 2, 2);
    outer->setSpacing(0);

    auto *scroll = new QScrollArea(root);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto *gridHost = new QWidget(scroll);
    auto *grid = new QGridLayout(gridHost);
    grid->setContentsMargins(2, 2, 2, 2);
    grid->setSpacing(2);

    const QList<qreal> sizes = {
        8, 10, 12, 15, 17,
        20, 25, 30, 40, 50,
        60, 70, 80, 100, 120,
        150, 170, 200, 250, 300,
        400, 500, 700, 800, 1000
    };

    auto buttons = std::make_shared<QList<BrushSizeCircleButton *>>();
    QPointer<KisViewManager> safeVm(viewManager);
    for (int i = 0; i < sizes.size(); ++i) {
        auto *btn = new BrushSizeCircleButton(sizes[i], gridHost);
        buttons->append(btn);
        grid->addWidget(btn, i / 5, i % 5);
        QObject::connect(btn, &QPushButton::clicked, dock, [btn, buttons, safeVm]() {
            for (BrushSizeCircleButton *other : *buttons) {
                other->setChecked(other == btn);
            }
            if (safeVm && safeVm->canvasResourceProvider()) {
                safeVm->canvasResourceProvider()->setSize(btn->sizePx());
            }
        });
    }
    grid->setRowStretch((sizes.size() / 5) + 1, 1);

    scroll->setWidget(gridHost);
    outer->addWidget(scroll);
    dock->setWidget(root);
    return dock;
}

// ============================================================================
// 2. Compact Tool Sliders docker (Brush Size + Opacity)
// ============================================================================
inline QDockWidget *createToolSlidersDocker(KisMainWindow *win, KisViewManager *viewManager)
{
    if (auto *existing = win->findChild<QDockWidget *>(QStringLiteral("MarinaToolSlidersDocker"))) {
        return existing;
    }

    auto *dock = new QDockWidget(QStringLiteral("Tool Sliders"), win);
    dock->setObjectName(QStringLiteral("MarinaToolSlidersDocker"));

    auto *root = new QWidget(dock);
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(6, 4, 6, 4);
    layout->setSpacing(6);

    auto *rowSize = new QHBoxLayout();
    auto *sizeLbl = new QLabel(QStringLiteral("15\npx"), root);
    sizeLbl->setFixedWidth(34);
    sizeLbl->setAlignment(Qt::AlignCenter);
    sizeLbl->setStyleSheet(QStringLiteral("font-size: 9px;"));
    auto *sizeSlider = new QSlider(Qt::Horizontal, root);
    sizeSlider->setRange(1, 500);
    sizeSlider->setValue(15);
    rowSize->addWidget(sizeLbl);
    rowSize->addWidget(sizeSlider, 1);
    layout->addLayout(rowSize);

    auto *rowOp = new QHBoxLayout();
    auto *opLbl = new QLabel(QStringLiteral("100\n%"), root);
    opLbl->setFixedWidth(34);
    opLbl->setAlignment(Qt::AlignCenter);
    opLbl->setStyleSheet(QStringLiteral(
        "font-size: 9px; color: #1b1b1b; background-color: #d4b038; "
        "border-radius: 10px; padding: 1px;"));
    auto *opSlider = new QSlider(Qt::Horizontal, root);
    opSlider->setRange(1, 100);
    opSlider->setValue(100);
    rowOp->addWidget(opLbl);
    rowOp->addWidget(opSlider, 1);
    layout->addLayout(rowOp);

    auto syncing = std::make_shared<bool>(false);
    QPointer<KisViewManager> safeVm(viewManager);

    QObject::connect(sizeSlider, &QSlider::valueChanged, dock, [sizeLbl, safeVm, syncing](int v) {
        sizeLbl->setText(QString::number(v) + QStringLiteral("\npx"));
        if (!*syncing && safeVm && safeVm->canvasResourceProvider()) {
            safeVm->canvasResourceProvider()->setSize(static_cast<qreal>(v));
        }
    });

    QObject::connect(opSlider, &QSlider::valueChanged, dock, [opLbl, safeVm, syncing](int v) {
        opLbl->setText(QString::number(v) + QStringLiteral("\n%"));
        if (!*syncing && safeVm && safeVm->canvasResourceProvider()) {
            safeVm->canvasResourceProvider()->setOpacity(v / 100.0);
        }
    });

    auto *syncTimer = new QTimer(dock);
    syncTimer->setInterval(350);
    QObject::connect(syncTimer, &QTimer::timeout, dock, [safeVm, sizeSlider, sizeLbl, opSlider, opLbl, syncing]() {
        if (!safeVm || !safeVm->canvasResourceProvider()) {
            return;
        }
        *syncing = true;
        const int sz = std::max(1, std::min(500, static_cast<int>(std::round(safeVm->canvasResourceProvider()->size()))));
        if (sizeSlider->value() != sz) {
            sizeSlider->setValue(sz);
            sizeLbl->setText(QString::number(sz) + QStringLiteral("\npx"));
        }
        const int op = std::max(1, std::min(100, static_cast<int>(std::round(safeVm->canvasResourceProvider()->opacity() * 100.0))));
        if (opSlider->value() != op) {
            opSlider->setValue(op);
            opLbl->setText(QString::number(op) + QStringLiteral("\n%"));
        }
        *syncing = false;
    });
    syncTimer->start();

    dock->setWidget(root);
    return dock;
}

// ============================================================================
// 3. Intermediate Color 4-corner bilinear color grid docker
// ============================================================================
class IntermediateColorWidget : public QWidget
{
public:
    explicit IntermediateColorWidget(KisViewManager *viewManager, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_viewManager(viewManager)
    {
        setMinimumHeight(130);
        setToolTip(QStringLiteral(
            "Clic en la cuadrícula: elegir color intermedio.\n"
            "Clic en cualquiera de las 4 esquinas: guardar tu color activo en esa esquina."));
        m_tl = QColor(140, 120, 235);
        m_tr = QColor(240, 225, 165);
        m_bl = QColor(95, 175, 225);
        m_br = QColor(125, 235, 175);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        const int w = width();
        const int h = height();
        const int pad = 14;
        const int cs = 12;

        m_rTL = QRect(2, 2, cs, cs);
        m_rTR = QRect(w - cs - 2, 2, cs, cs);
        m_rBL = QRect(2, h - cs - 2, cs, cs);
        m_rBR = QRect(w - cs - 2, h - cs - 2, cs, cs);

        const int gw = std::max(10, w - 2 * pad);
        const int gh = std::max(10, h - 2 * pad);
        m_gridRect = QRect(pad, pad, gw, gh);

        const int cols = 9;
        const int rows = 7;
        const double cw = static_cast<double>(gw) / cols;
        const double ch = static_cast<double>(gh) / rows;

        p.setPen(QPen(QColor(24, 24, 24), 1));
        for (int r = 0; r < rows; ++r) {
            const double ty = static_cast<double>(r) / (rows - 1);
            for (int c = 0; c < cols; ++c) {
                const double tx = static_cast<double>(c) / (cols - 1);
                const QColor col = lerpColor(tx, ty);
                const int x0 = static_cast<int>(std::round(pad + c * cw));
                const int y0 = static_cast<int>(std::round(pad + r * ch));
                const int x1 = static_cast<int>(std::round(pad + (c + 1) * cw));
                const int y1 = static_cast<int>(std::round(pad + (r + 1) * ch));
                p.fillRect(x0, y0, x1 - x0, y1 - y0, col);
                p.drawRect(x0, y0, x1 - x0, y1 - y0);
            }
        }

        p.setPen(QPen(QColor(225, 225, 225), 1));
        auto drawCorner = [&](const QRect &rc, const QColor &col) {
            p.fillRect(rc, col);
            p.drawRect(rc);
        };
        drawCorner(m_rTL, m_tl);
        drawCorner(m_rTR, m_tr);
        drawCorner(m_rBL, m_bl);
        drawCorner(m_rBR, m_br);
    }

    void mousePressEvent(QMouseEvent *event) override
    {
        if (!m_viewManager || !m_viewManager->canvasResourceProvider()) {
            return;
        }
        const QPoint pos = event->pos();
        auto captureActive = [&]() -> QColor {
            return m_viewManager->canvasResourceProvider()->fgColor().toQColor();
        };

        if (m_rTL.contains(pos)) { m_tl = captureActive(); update(); return; }
        if (m_rTR.contains(pos)) { m_tr = captureActive(); update(); return; }
        if (m_rBL.contains(pos)) { m_bl = captureActive(); update(); return; }
        if (m_rBR.contains(pos)) { m_br = captureActive(); update(); return; }

        if (m_gridRect.contains(pos)) {
            const int cols = 9;
            const int rows = 7;
            const int c = std::max(0, std::min(cols - 1, static_cast<int>((pos.x() - m_gridRect.x()) / std::max(1.0, m_gridRect.width() / static_cast<double>(cols)))));
            const int r = std::max(0, std::min(rows - 1, static_cast<int>((pos.y() - m_gridRect.y()) / std::max(1.0, m_gridRect.height() / static_cast<double>(rows)))));
            const QColor picked = lerpColor(static_cast<double>(c) / (cols - 1), static_cast<double>(r) / (rows - 1));
            KoColor ko(picked, KoColorSpaceRegistry::instance()->rgb8());
            m_viewManager->canvasResourceProvider()->setFGColor(ko);
        }
    }

private:
    QColor lerpColor(double tx, double ty) const
    {
        // Physical Kubelka-Munk Perceptual Pigment Mixing (Blue + Yellow = Vibrant Green!)
        return MarinaDrawPro::mixKubelkaMunk4(m_tl, m_tr, m_bl, m_br, static_cast<float>(tx), static_cast<float>(ty));
    }

    KisViewManager *m_viewManager;
    QColor m_tl, m_tr, m_bl, m_br;
    QRect m_rTL, m_rTR, m_rBL, m_rBR, m_gridRect;
};

inline QDockWidget *createIntermediateColorDocker(KisMainWindow *win, KisViewManager *viewManager)
{
    if (auto *existing = win->findChild<QDockWidget *>(QStringLiteral("MarinaIntermediateColorDocker"))) {
        return existing;
    }

    auto *dock = new QDockWidget(QStringLiteral("Mezcla"), win);
    dock->setObjectName(QStringLiteral("MarinaIntermediateColorDocker"));

    auto *root = new QWidget(dock);
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(3, 3, 3, 3);
    layout->addWidget(new IntermediateColorWidget(viewManager, root));
    dock->setWidget(root);
    return dock;
}

// ============================================================================
// 4. Compact Quick Access docker (3 tabs: Dibujo, Lienzo, Capas)
// ============================================================================
inline QDockWidget *createQuickAccessDocker(KisMainWindow *win, KisViewManager *viewManager)
{
    if (auto *existing = win->findChild<QDockWidget *>(QStringLiteral("MarinaQuickAccessDocker"))) {
        return existing;
    }

    auto *dock = new QDockWidget(QStringLiteral("Accesos"), win);
    dock->setObjectName(QStringLiteral("MarinaQuickAccessDocker"));

    auto *root = new QWidget(dock);
    auto *outer = new QVBoxLayout(root);
    outer->setContentsMargins(3, 3, 3, 3);
    outer->setSpacing(3);

    auto *tabs = new QTabWidget(root);
    KisKActionCollection *ac = viewManager ? viewManager->actionCollection() : nullptr;

    struct QAItem { const char *label; const char *actionId; };
    const QList<QPair<QString, QList<QAItem>>> sets = {
        {QStringLiteral("Dibujo"), {
            {"Deshacer", "edit_undo"}, {"Rehacer", "edit_redo"},
            {"Limpiar", "clear"}, {"Transparente", "erase_action"},
            {"Rellenar", "KritaFill/KisToolFill"}, {"Cuentagotas", "KritaSelected/KisToolColorSampler"},
            {"Transformar", "KisToolTransform"}, {"Mover", "KritaTransform/KisToolMove"},
        }},
        {QStringLiteral("Lienzo"), {
            {"Espejo H", "mirror_canvas"}, {"Rotar 0°", "reset_canvas_rotation"},
            {"Rotar Izq", "rotate_canvas_left"}, {"Rotar Der", "rotate_canvas_right"},
            {"Zoom 100%", "zoom_to_100pct"}, {"Solo lienzo", "view_show_canvas_only"},
        }},
        {QStringLiteral("Capas"), {
            {"Nueva Capa", "add_new_paint_layer"}, {"Capa Vector", "add_new_shape_layer"},
            {"Carpeta", "add_new_group_layer"}, {"Combinar ↓", "merge_layer"},
            {"Duplicar", "duplicatelayer"}, {"Borrar", "remove_layer"},
            {"Deselecc.", "deselect"}, {"Invertir Sel.", "invert_selection"},
        }},
    };

    for (const auto &set : sets) {
        auto *page = new QWidget(tabs);
        auto *vbox = new QVBoxLayout(page);
        vbox->setContentsMargins(4, 4, 4, 4);
        vbox->setSpacing(3);
        auto *grid = new QGridLayout();
        grid->setSpacing(3);

        for (int i = 0; i < set.second.size(); ++i) {
            const QString aid = QString::fromUtf8(set.second[i].actionId);
            auto *btn = new QPushButton(QString::fromUtf8(set.second[i].label), page);
            QObject::connect(btn, &QPushButton::clicked, dock, [ac, aid]() {
                if (ac) {
                    if (QAction *a = ac->action(aid)) {
                        a->trigger();
                    }
                }
            });
            grid->addWidget(btn, i / 2, i % 2);
        }
        vbox->addLayout(grid);
        vbox->addStretch(1);
        tabs->addTab(page, set.first);
    }

    outer->addWidget(tabs);
    dock->setWidget(root);
    return dock;
}

// ============================================================================
// 5. Selection Launcher (auto-visible bottom-center floating bar on selection)
// ============================================================================
inline void installSelectionLauncher(KisMainWindow *win, KisViewManager *viewManager)
{
    if (!win || !viewManager || win->findChild<QWidget *>(QStringLiteral("MarinaSelectionLauncher"))) {
        return;
    }

    auto *bar = new QFrame(win);
    bar->setObjectName(QStringLiteral("MarinaSelectionLauncher"));
    bar->setStyleSheet(QStringLiteral(
        "QFrame#MarinaSelectionLauncher { background-color: rgba(32, 32, 36, 235); "
        "border: 1px solid #4a7eb5; border-radius: 6px; }"
        "QFrame#MarinaSelectionLauncher QPushButton { background-color: #34343a; color: #ececec; "
        "border: 1px solid #484850; border-radius: 3px; padding: 4px 8px; font-size: 10px; }"
        "QFrame#MarinaSelectionLauncher QPushButton:hover { background-color: #4a7eb5; color: #ffffff; }"));

    auto *hbox = new QHBoxLayout(bar);
    hbox->setContentsMargins(6, 4, 6, 4);
    hbox->setSpacing(4);

    KisKActionCollection *ac = viewManager->actionCollection();
    const QList<QPair<QString, QString>> items = {
        {QStringLiteral("Deselecc."), QStringLiteral("deselect")},
        {QStringLiteral("Invertir"), QStringLiteral("invert_selection")},
        {QStringLiteral("Rellenar"), QStringLiteral("fill_selection_foreground_color")},
        {QStringLiteral("Borrar"), QStringLiteral("clear")},
        {QStringLiteral("Transformar"), QStringLiteral("KisToolTransform")},
        {QStringLiteral("Recortar"), QStringLiteral("resizeimagetoselection")},
    };

    for (const auto &it : items) {
        auto *btn = new QPushButton(it.first, bar);
        const QString aid = it.second;
        QObject::connect(btn, &QPushButton::clicked, bar, [ac, aid]() {
            if (ac) {
                if (QAction *a = ac->action(aid)) {
                    a->trigger();
                }
            }
        });
        hbox->addWidget(btn);
    }

    bar->adjustSize();
    bar->hide();

    auto *selTimer = new QTimer(win);
    selTimer->setInterval(250);
    QPointer<KisMainWindow> safeWin(win);
    QPointer<KisViewManager> safeVm(viewManager);
    QObject::connect(selTimer, &QTimer::timeout, win, [safeWin, safeVm, bar]() {
        if (!safeWin || !safeVm) return;
        KisSelectionSP sel = safeVm->selection();
        const bool hasSelection = sel && !sel->selectedRect().isEmpty();
        if (hasSelection) {
            bar->adjustSize();
            const int x = (safeWin->width() - bar->width()) / 2;
            const int y = safeWin->height() - bar->height() - 42;
            bar->move(std::max(10, x), std::max(60, y));
            if (!bar->isVisible()) {
                bar->show();
                bar->raise();
            }
        } else if (bar->isVisible()) {
            bar->hide();
        }
    });
    selTimer->start();
}

// ============================================================================
// 6. Canvas Bottom Bar (CSP-style quick canvas controls in statusBar)
// ============================================================================
inline void installCanvasBottomBar(KisMainWindow *win, KisViewManager *viewManager)
{
    if (!win || !viewManager || !win->statusBar()) {
        return;
    }
    if (win->statusBar()->findChild<QWidget *>(QStringLiteral("MarinaCanvasBottomBar"))) {
        return;
    }

    auto *container = new QWidget(win->statusBar());
    container->setObjectName(QStringLiteral("MarinaCanvasBottomBar"));
    auto *hbox = new QHBoxLayout(container);
    hbox->setContentsMargins(4, 0, 4, 0);
    hbox->setSpacing(3);

    KisKActionCollection *ac = viewManager->actionCollection();
    const QList<QPair<QString, QString>> btns = {
        {QStringLiteral("⟲"), QStringLiteral("rotate_canvas_left")},
        {QStringLiteral("0°"), QStringLiteral("reset_canvas_rotation")},
        {QStringLiteral("⟳"), QStringLiteral("rotate_canvas_right")},
        {QStringLiteral("⇄ Espejo"), QStringLiteral("mirror_canvas")},
        {QStringLiteral("100%"), QStringLiteral("zoom_to_100pct")},
        {QStringLiteral("Tab"), QStringLiteral("view_show_canvas_only")},
    };

    for (const auto &b : btns) {
        auto *btn = new QPushButton(b.first, container);
        btn->setFixedHeight(20);
        const QString aid = b.second;
        QObject::connect(btn, &QPushButton::clicked, container, [ac, aid]() {
            if (ac) {
                if (QAction *a = ac->action(aid)) {
                    a->trigger();
                }
            }
        });
        hbox->addWidget(btn);
    }

    win->statusBar()->addPermanentWidget(container);
}

// ============================================================================
// 7. CSP Default Shortcuts
// ============================================================================
inline void applyCspDefaultShortcuts(KisViewManager *viewManager)
{
    if (!viewManager || !viewManager->actionCollection()) {
        return;
    }
    KisKActionCollection *ac = viewManager->actionCollection();
    const QList<QPair<QString, QString>> shortcuts = {
        {QStringLiteral("KritaShape/KisToolBrush"),          QStringLiteral("B")},
        {QStringLiteral("erase_action"),                     QStringLiteral("C")},
        {QStringLiteral("KritaFill/KisToolFill"),            QStringLiteral("G")},
        {QStringLiteral("KritaSelected/KisToolColorSampler"),QStringLiteral("I")},
        {QStringLiteral("KritaTransform/KisToolMove"),       QStringLiteral("K")},
        {QStringLiteral("KisToolSelectRectangular"),         QStringLiteral("M")},
        {QStringLiteral("KisToolSelectOutline"),             QStringLiteral("L")},
        {QStringLiteral("KisToolTransform"),                 QStringLiteral("Ctrl+T")},
        {QStringLiteral("deselect"),                         QStringLiteral("Ctrl+D")},
        {QStringLiteral("mirror_canvas"),                    QStringLiteral("H")},
    };

    for (const auto &s : shortcuts) {
        if (QAction *act = ac->action(s.first)) {
            act->setShortcut(QKeySequence(s.second));
        }
    }
}

// ============================================================================
// 8. Layout Engine (4-column CSP Pro + Animation EX + Custom Migrate placements)
// ============================================================================
inline QDockWidget *findDocker(KisMainWindow *win, const QStringList &objectNames)
{
    const auto docks = win->findChildren<QDockWidget *>();
    for (const QString &name : objectNames) {
        for (QDockWidget *d : docks) {
            if (d->objectName() == name) {
                return d;
            }
        }
    }
    return nullptr;
}

inline void applyCspLayout(KisMainWindow *win, KisViewManager *viewManager, bool showAnimation = false)
{
    if (!win) {
        return;
    }

    for (QToolBar *tb : win->findChildren<QToolBar *>()) {
        if (tb->objectName() != QStringLiteral("MarinaCommandBar")) {
            tb->setVisible(false);
        } else {
            tb->setVisible(true);
        }
    }

    QDockWidget *dToolSliders  = createToolSlidersDocker(win, viewManager);
    QDockWidget *dBrushSize    = createBrushSizeDocker(win, viewManager);
    QDockWidget *dIntermediate = createIntermediateColorDocker(win, viewManager);
    QDockWidget *dQuickAccess  = createQuickAccessDocker(win, viewManager);
    QDockWidget *dComicStudio  = MarinaComicStudio::createComicStudioDocker(win, viewManager);
    QDockWidget *d3DStudio     = Marina3DStudio::create3DStudioDocker(win, viewManager);
    QDockWidget *dSubView      = MarinaSubViewActions::createSubViewDocker(win, viewManager);
    QDockWidget *dAutoActions  = MarinaSubViewActions::createAutoActionsDocker(win, viewManager);
    QDockWidget *dStoryEditor  = MarinaStoryEditor::createStoryEditorDocker(win, viewManager);
    QDockWidget *dAssetsHub    = MarinaAssetsHub::createAssetsHubDocker(win, viewManager);

    QDockWidget *dPalette    = findDocker(win, {QStringLiteral("PaletteDocker")});
    QDockWidget *dToolOpts   = findDocker(win, {QStringLiteral("sharedtooldocker")});
    QDockWidget *dToolBox    = findDocker(win, {QStringLiteral("ToolBox")});
    QDockWidget *dPresets    = findDocker(win, {QStringLiteral("PresetDocker")});
    QDockWidget *dColorWheel = findDocker(win, {QStringLiteral("ColorSelectorNg")});
    QDockWidget *dOverview   = findDocker(win, {QStringLiteral("OverviewDocker")});
    QDockWidget *dLayers     = findDocker(win, {QStringLiteral("KisLayerBox")});

    QDockWidget *dTimeline   = findDocker(win, {QStringLiteral("TimelineDocker")});
    QDockWidget *dOnion      = findDocker(win, {QStringLiteral("OnionSkinsDocker")});
    QDockWidget *dCurves     = findDocker(win, {QStringLiteral("AnimationCurvesDocker")});

    QSet<QDockWidget *> keep = {
        dPalette, dToolSliders, dBrushSize,
        dToolOpts, dQuickAccess, dComicStudio, d3DStudio, dAutoActions, dStoryEditor,
        dToolBox, dPresets,
        dColorWheel, dIntermediate, dOverview, dSubView, dAssetsHub, dLayers
    };
    if (showAnimation) {
        keep.insert(dTimeline);
        keep.insert(dOnion);
        keep.insert(dCurves);
    }

    for (QDockWidget *dock : win->findChildren<QDockWidget *>()) {
        if (!keep.contains(dock)) {
            dock->setVisible(false);
        }
    }

    auto place = [win](QDockWidget *dock, Qt::DockWidgetArea area) -> QDockWidget * {
        if (dock) {
            dock->setFloating(false);
            dock->setVisible(true);
            win->addDockWidget(area, dock);
        }
        return dock;
    };

    // Left outer column: Color Set -> Tool Sliders -> Brush Size
    QDockWidget *l1Top = place(dPalette, Qt::LeftDockWidgetArea);
    QDockWidget *l1Mid = place(dToolSliders, Qt::LeftDockWidgetArea);
    QDockWidget *l1Bot = place(dBrushSize, Qt::LeftDockWidgetArea);

    // Left inner column: Tool Options -> Quick Access / Cómic / Estudio 3D / Align tabs
    QDockWidget *l2Top = place(dToolOpts, Qt::LeftDockWidgetArea);
    QDockWidget *l2Bot = place(dQuickAccess, Qt::LeftDockWidgetArea);
    if (dComicStudio) { place(dComicStudio, Qt::LeftDockWidgetArea); }
    if (d3DStudio)    { place(d3DStudio, Qt::LeftDockWidgetArea); }
    if (dAutoActions) { place(dAutoActions, Qt::LeftDockWidgetArea); }
    if (dStoryEditor) { place(dStoryEditor, Qt::LeftDockWidgetArea); }

    QDockWidget *l1Anchor = l1Top ? l1Top : (l1Mid ? l1Mid : l1Bot);
    QDockWidget *l2Anchor = l2Top ? l2Top : l2Bot;
    if (l1Anchor && l2Anchor) {
        win->splitDockWidget(l1Anchor, l2Anchor, Qt::Horizontal);
    }
    if (l1Top && l1Mid) {
        win->splitDockWidget(l1Top, l1Mid, Qt::Vertical);
    }
    if ((l1Mid || l1Top) && l1Bot) {
        win->splitDockWidget(l1Mid ? l1Mid : l1Top, l1Bot, Qt::Vertical);
    }
    if (l2Top && l2Bot) {
        win->splitDockWidget(l2Top, l2Bot, Qt::Vertical);
    }
    if (l2Bot && dComicStudio) {
        win->tabifyDockWidget(l2Bot, dComicStudio);
    }
    if (l2Bot && d3DStudio) {
        win->tabifyDockWidget(l2Bot, d3DStudio);
    }
    if (l2Bot && dAutoActions) {
        win->tabifyDockWidget(l2Bot, dAutoActions);
    }
    if (l2Bot && dStoryEditor) {
        win->tabifyDockWidget(l2Bot, dStoryEditor);
    }
    if (d3DStudio) {
        d3DStudio->raise(); // Show 3D Sculpted Mannequin Studio immediately visible on open!
    } else if (l2Bot) {
        l2Bot->raise();
    }

    // Right inner column: Tool -> Sub Tool (Brush Presets)
    QDockWidget *r1Top = place(dToolBox, Qt::RightDockWidgetArea);
    QDockWidget *r1Bot = place(dPresets, Qt::RightDockWidgetArea);

    // Right outer column: Color Wheel -> Intermediate Color (+ Overview tab) -> Layer
    QDockWidget *r2Top = place(dColorWheel, Qt::RightDockWidgetArea);
    QDockWidget *r2Mid = place(dIntermediate, Qt::RightDockWidgetArea);
    if (dOverview) {
        place(dOverview, Qt::RightDockWidgetArea);
    }
    if (dSubView) {
        place(dSubView, Qt::RightDockWidgetArea);
    }
    if (dAssetsHub) {
        place(dAssetsHub, Qt::RightDockWidgetArea);
    }
    QDockWidget *r2Bot = place(dLayers, Qt::RightDockWidgetArea);

    QDockWidget *r1Anchor = r1Top ? r1Top : r1Bot;
    QDockWidget *r2Anchor = r2Top ? r2Top : (r2Mid ? r2Mid : r2Bot);
    if (r1Anchor && r2Anchor) {
        win->splitDockWidget(r1Anchor, r2Anchor, Qt::Horizontal);
    }
    if (r1Top && r1Bot) {
        win->splitDockWidget(r1Top, r1Bot, Qt::Vertical);
    }
    if (r2Top && r2Mid) {
        win->splitDockWidget(r2Top, r2Mid, Qt::Vertical);
    }
    if ((r2Mid || r2Top) && r2Bot) {
        win->splitDockWidget(r2Mid ? r2Mid : r2Top, r2Bot, Qt::Vertical);
    }
    // Tabify right-middle panels AFTER splitting Layers below, so Layers always stays visible at bottom-right
    if (dIntermediate && dOverview) {
        win->tabifyDockWidget(dIntermediate, dOverview);
    }
    if (dIntermediate && dSubView) {
        win->tabifyDockWidget(dIntermediate, dSubView);
    }
    if (dIntermediate && dAssetsHub) {
        win->tabifyDockWidget(dIntermediate, dAssetsHub);
    }
    if (dIntermediate) {
        dIntermediate->raise();
    }

    // Bottom Animation dock (Clip Studio Paint EX mode) — tabify Onion/Curves with Timeline
    // so horizontal & vertical minimum size never overflows the screen
    QDockWidget *bMain = nullptr;
    if (showAnimation) {
        bMain = place(dTimeline, Qt::BottomDockWidgetArea);
        if (bMain && dCurves) {
            place(dCurves, Qt::BottomDockWidgetArea);
            win->tabifyDockWidget(bMain, dCurves);
        }
        if (bMain && dOnion) {
            place(dOnion, Qt::BottomDockWidgetArea);
            win->tabifyDockWidget(bMain, dOnion);
        }
        if (bMain) {
            bMain->setMinimumHeight(110);
            bMain->raise();
        }
    }

    // Ensure central widget (e.g. Welcome page) never forces QMainWindow wider than screen
    if (QWidget *cw = win->centralWidget()) {
        cw->setMinimumSize(180, 180);
        for (QWidget *ch : cw->findChildren<QWidget *>()) {
            if (ch->minimumWidth() > 220) ch->setMinimumWidth(120);
            if (ch->minimumHeight() > 220) ch->setMinimumHeight(120);
        }
    }
    win->setMinimumSize(640, 480);

    // Compute responsive dock proportions from available screen geometry so the window
    // NEVER overflows off-screen (especially when Animation timeline is active).
    const QRect avail = win->screen() ? win->screen()->availableGeometry() : QRect(0, 0, 1536, 912);
    const int availW = std::max(1024, avail.width());
    const int availH = std::max(640, avail.height());
    const int animH  = showAnimation ? std::min(185, static_cast<int>(availH * 0.22)) : 0;
    const int workH  = std::max(360, availH - animH - 110);

    // Balanced 4-column widths: readable tabs, full unclipped 3D mannequin & 2-col brush presets
    const int l1W = showAnimation ? std::min(144, availW / 10) : std::min(152, availW / 10);
    const int l2W = showAnimation ? std::min(212, availW / 7)  : std::min(232, availW / 6);
    const int r1W = showAnimation ? std::min(176, availW / 9)  : std::min(198, availW / 8);
    const int r2W = showAnimation ? std::min(205, availW / 7)  : std::min(225, availW / 7);

    for (QDockWidget *d : keep) {
        if (d) {
            d->setMinimumSize(70, 50);
        }
    }

    if (l1Anchor && l2Anchor) {
        win->resizeDocks({l1Anchor, l2Anchor}, {l1W, l2W}, Qt::Horizontal);
    }
    if (r1Anchor && r2Anchor) {
        win->resizeDocks({r1Anchor, r2Anchor}, {r1W, r2W}, Qt::Horizontal);
    }
    if (l1Top && l1Mid && l1Bot) {
        const int palH = std::min(165, static_cast<int>(workH * 0.25));
        const int sldH = std::min(88,  static_cast<int>(workH * 0.13));
        const int brH  = std::max(120, workH - palH - sldH);
        win->resizeDocks({l1Top, l1Mid, l1Bot}, {palH, sldH, brH}, Qt::Vertical);
    }
    if (l2Top && l2Bot) {
        win->resizeDocks({l2Top, l2Bot}, {static_cast<int>(workH * 0.40), static_cast<int>(workH * 0.60)}, Qt::Vertical);
    }
    if (r1Top && r1Bot) {
        win->resizeDocks({r1Top, r1Bot}, {static_cast<int>(workH * 0.25), static_cast<int>(workH * 0.75)}, Qt::Vertical);
    }
    if (r2Top && r2Mid && r2Bot) {
        const int wheelH = std::max(210, std::min(r2W + 24, static_cast<int>(workH * 0.34)));
        const int midH   = static_cast<int>((workH - wheelH) * 0.36);
        const int layH   = std::max(140, workH - wheelH - midH);
        win->resizeDocks({r2Top, r2Mid, r2Bot}, {wheelH, midH, layH}, Qt::Vertical);
    }
    if (showAnimation && bMain) {
        win->resizeDocks({bMain}, {animH}, Qt::Vertical);
    }

    // Force window cleanly inside available screen bounds (never cut off on any edge)
    win->setGeometry(avail);
    win->showMaximized();
    QPointer<KisMainWindow> safeWinLayout(win);
    QTimer::singleShot(60, win, [safeWinLayout, avail]() {
        if (!safeWinLayout) return;
        if (safeWinLayout->width() > avail.width() || safeWinLayout->height() > avail.height() ||
            safeWinLayout->x() < avail.x() || safeWinLayout->y() < avail.y()) {
            safeWinLayout->showNormal();
            safeWinLayout->setGeometry(avail);
            safeWinLayout->showMaximized();
        }
    });
}

// ============================================================================
// 9. "Migrar desde Clip Studio" visual layout wizard dialog
// ============================================================================
inline void openMigrateDialog(KisMainWindow *win, KisViewManager *viewManager)
{
    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Migrar desde Clip Studio — Marina Studio"));
    dlg.setMinimumWidth(420);

    auto *mainLayout = new QVBoxLayout(&dlg);
    mainLayout->setSpacing(10);

    // Check if local CELSYSUserData folder exists
    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString celsysPath = QDir(appData).absoluteFilePath(QStringLiteral("../CELSYSUserData"));
    const bool hasCelsys = QDir(celsysPath).exists();

    auto *detectLbl = new QLabel(
        hasCelsys
            ? QStringLiteral("Carpeta CELSYSUserData detectada en este PC.")
            : QStringLiteral("No se detectó Clip Studio instalado en este PC. Configura tu distribución exacta abajo:"),
        &dlg);
    detectLbl->setWordWrap(true);
    detectLbl->setStyleSheet(QStringLiteral("color: #9ec5ef; font-weight: 600;"));
    mainLayout->addWidget(detectLbl);

    auto *presetRow = new QHBoxLayout();
    auto *presetLbl = new QLabel(QStringLiteral("Espacio base:"), &dlg);
    auto *presetCombo = new QComboBox(&dlg);
    presetCombo->addItems({
        QStringLiteral("4 Columnas Pro (recomendado)"),
        QStringLiteral("Ilustración Clásica (Herramientas Izq / Capas Der)"),
        QStringLiteral("Animación 2D EX (Línea de tiempo abajo)")
    });
    presetRow->addWidget(presetLbl);
    presetRow->addWidget(presetCombo, 1);
    mainLayout->addLayout(presetRow);

    auto *form = new QFormLayout();
    auto makePosCombo = [&dlg](int defaultIdx) {
        auto *cb = new QComboBox(&dlg);
        cb->addItems({QStringLiteral("Izquierda"), QStringLiteral("Derecha"), QStringLiteral("Oculto")});
        cb->setCurrentIndex(defaultIdx);
        return cb;
    };

    auto *cbTools   = makePosCombo(1); // Derecha por defecto en 4-col
    auto *cbPresets = makePosCombo(1);
    auto *cbColor   = makePosCombo(1);
    auto *cbLayers  = makePosCombo(1);
    auto *cbPalette = makePosCombo(0);
    auto *cbBrushSz = makePosCombo(0);
    auto *cbQuick   = makePosCombo(0);

    form->addRow(QStringLiteral("Herramientas (Tool):"), cbTools);
    form->addRow(QStringLiteral("Subherramientas (Pinceles):"), cbPresets);
    form->addRow(QStringLiteral("Rueda de color:"), cbColor);
    form->addRow(QStringLiteral("Capas (Layers):"), cbLayers);
    form->addRow(QStringLiteral("Paleta (Color Set):"), cbPalette);
    form->addRow(QStringLiteral("Tamaño de pincel:"), cbBrushSz);
    form->addRow(QStringLiteral("Quick Access:"), cbQuick);
    mainLayout->addLayout(form);

    QObject::connect(presetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int idx) {
        if (idx == 0) { // 4 Columnas Pro
            cbTools->setCurrentIndex(1); cbPresets->setCurrentIndex(1);
            cbColor->setCurrentIndex(1); cbLayers->setCurrentIndex(1);
            cbPalette->setCurrentIndex(0); cbBrushSz->setCurrentIndex(0); cbQuick->setCurrentIndex(0);
        } else if (idx == 1) { // Ilustración Clásica CSP
            cbTools->setCurrentIndex(0); cbPresets->setCurrentIndex(0);
            cbBrushSz->setCurrentIndex(0); cbColor->setCurrentIndex(0);
            cbPalette->setCurrentIndex(2); cbQuick->setCurrentIndex(1); cbLayers->setCurrentIndex(1);
        } else { // Animación EX
            cbTools->setCurrentIndex(0); cbPresets->setCurrentIndex(0);
            cbBrushSz->setCurrentIndex(0); cbColor->setCurrentIndex(1);
            cbPalette->setCurrentIndex(2); cbQuick->setCurrentIndex(1); cbLayers->setCurrentIndex(1);
        }
    });

    auto *btns = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Close, &dlg);
    mainLayout->addWidget(btns);

    QObject::connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(btns->button(QDialogButtonBox::Apply), &QPushButton::clicked, &dlg, [&]() {
        const bool animMode = (presetCombo->currentIndex() == 2);
        applyCspLayout(win, viewManager, animMode);

        auto applySide = [&](const QStringList &names, int idx) {
            QDockWidget *d = findDocker(win, names);
            if (!d) return;
            if (idx == 2) {
                d->setVisible(false);
            } else {
                d->setFloating(false);
                d->setVisible(true);
                win->addDockWidget(idx == 0 ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea, d);
            }
        };

        applySide({QStringLiteral("ToolBox")}, cbTools->currentIndex());
        applySide({QStringLiteral("PresetDocker")}, cbPresets->currentIndex());
        applySide({QStringLiteral("ColorSelectorNg")}, cbColor->currentIndex());
        applySide({QStringLiteral("KisLayerBox")}, cbLayers->currentIndex());
        applySide({QStringLiteral("PaletteDocker")}, cbPalette->currentIndex());
        applySide({QStringLiteral("MarinaBrushSizeDocker")}, cbBrushSz->currentIndex());
        applySide({QStringLiteral("MarinaQuickAccessDocker")}, cbQuick->currentIndex());
    });

    dlg.exec();
}

// ============================================================================
// 10. Top Command Bar (Icon-only + Animación + Tema Oscuro/Claro + Migrar CSP)
// ============================================================================
inline void installCommandBar(KisMainWindow *win, KisViewManager *viewManager)
{
    if (win->findChild<QToolBar *>(QStringLiteral("MarinaCommandBar"))) {
        return;
    }

    auto *bar = new QToolBar(QStringLiteral("Marina Studio Command Bar"), win);
    bar->setObjectName(QStringLiteral("MarinaCommandBar"));
    bar->setMovable(false);
    bar->setIconSize(QSize(18, 18));
    bar->setToolButtonStyle(Qt::ToolButtonIconOnly);

    // Compact Command Bar (rotation/mirror live in bottom canvas bar so top bar NEVER overflows at 1366-1536px!)
    KisKActionCollection *ac = viewManager ? viewManager->actionCollection() : nullptr;
    const QStringList actionIds = {
        QStringLiteral("file_new"),
        QStringLiteral("file_open"),
        QStringLiteral("file_save"),
        QString(),
        QStringLiteral("edit_undo"),
        QStringLiteral("edit_redo"),
        QStringLiteral("clear"),
        QString(),
        QStringLiteral("KritaShape/KisToolBrush"),
        QStringLiteral("erase_action"),
        QStringLiteral("KritaFill/KisToolFill"),
        QStringLiteral("KritaSelected/KisToolColorSampler"),
        QStringLiteral("KisToolTransform"),
        QStringLiteral("deselect")
    };

    if (ac) {
        for (const QString &id : actionIds) {
            if (id.isEmpty()) {
                bar->addSeparator();
                continue;
            }
            if (QAction *act = ac->action(id)) {
                bar->addAction(act);
            }
        }
    }

    bar->addSeparator();

    // Animation mode toggle (Clip Studio Paint EX style)
    auto *animBtn = new QAction(QStringLiteral("Animación"), win);
    animBtn->setObjectName(QStringLiteral("MarinaAnimToggleAction"));
    animBtn->setCheckable(true);
    animBtn->setToolTip(QStringLiteral("Mostrar/ocultar espacio de Animación 2D (Línea de tiempo + Piel de cebolla)"));
    QObject::connect(animBtn, &QAction::toggled, win, [win, viewManager](bool checked) {
        applyCspLayout(win, viewManager, checked);
    });
    bar->addAction(animBtn);

    // Dark / Light CSP theme toggle
    auto *themeBtn = new QAction(QStringLiteral("Claro"), bar);
    themeBtn->setCheckable(true);
    themeBtn->setToolTip(QStringLiteral("Alternar entre tema CSP Oscuro y CSP Claro"));
    QObject::connect(themeBtn, &QAction::toggled, win, [themeBtn](bool lightMode) {
        if (qApp) {
            qApp->setStyleSheet(lightMode ? lightStyleSheet() : darkStyleSheet());
        }
        themeBtn->setText(lightMode ? QStringLiteral("Oscuro") : QStringLiteral("Claro"));
    });
    bar->addAction(themeBtn);

    // Import .sut Clip Studio brush button
    auto *sutBtn = new QAction(QStringLiteral("Importar .sut"), bar);
    sutBtn->setToolTip(QStringLiteral("Importar pinceles .sut de Clip Studio Paint"));
    QObject::connect(sutBtn, &QAction::triggered, win, [win, viewManager]() {
        MarinaSutImporter::importSutDialog(win, viewManager);
    });
    bar->addAction(sutBtn);

    // Organized Marina Pro EX dropdown with 5 clean submenus (never overflows screen vertically!)
    auto *proMenu = new QMenu(QStringLiteral("Pro EX"), win);

    auto *mDraw = proMenu->addMenu(QStringLiteral("Dibujo, Color y Deformación"));
    QObject::connect(mDraw->addAction(QStringLiteral("Pincel de Cinta (Cadena / Encaje / Cremallera / PNG)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaDrawPro::openRibbonBrushDialog(win, viewManager);
    });
    QObject::connect(mDraw->addAction(QStringLiteral("Close & Fill (Lazo Inteligente + Cierre de Huecos)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaDrawPro::openCloseAndFillLassoDialog(win, viewManager);
    });
    QObject::connect(mDraw->addAction(QStringLiteral("Rellenar Micro-Huecos sin Pintar (1 Clic)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaDrawPro::applyPaintUnfilledMicroGaps(win, viewManager);
    });
    QObject::connect(mDraw->addAction(QStringLiteral("Efecto Borde de Acuarela (Capa Multiplicar)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaDrawPro::applyWatercolorEdgeEffect(win, viewManager);
    });
    mDraw->addSeparator();
    QObject::connect(mDraw->addAction(QStringLiteral("Coloreado Automático Pro (Trazos Guía + Volumen)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaColorizePro::openHintColorizeDialog(win, viewManager);
    });
    QObject::connect(mDraw->addAction(QStringLiteral("Sombreado Automático (Shading Assist)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaProTools::openShadingAssistDialog(win, viewManager);
    });
    QObject::connect(mDraw->addAction(QStringLiteral("Color Match CIE L*a*b* (Copiar Paleta / Atmósfera)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaAnimProdPro::openColorMatchDialog(win, viewManager);
    });
    mDraw->addSeparator();
    QObject::connect(mDraw->addAction(QStringLiteral("Licuar 4 Modos / Malla Configurable (3×3 a 10×10)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaAnimProdPro::openLiquifyAndMeshProDialog(win, viewManager);
    });
    QObject::connect(mDraw->addAction(QStringLiteral("Deformación de Marioneta (Puppet Warp Multicapa)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaProTools::openPuppetWarpDialog(win, viewManager);
    });

    auto *mVec = proMenu->addMenu(QStringLiteral("Entintado Vectorial y Reglas"));
    QObject::connect(mVec->addAction(QStringLiteral("✦ Entintado Vectorial Directo en Lienzo (Presión + Intersección)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaVectorLineart::toggleDirectCanvasVectorOverlay(win, viewManager);
    });
    QObject::connect(mVec->addAction(QStringLiteral("Vector Lineart (Ventana Completa)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaVectorLineart::openVectorLineartDialog(win, viewManager);
    });
    mVec->addSeparator();
    QObject::connect(mVec->addAction(QStringLiteral("Reglas Avanzadas (1/2/3 Puntos, Ojo de Pez, Paralelas, Spline)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaRulersPro::openRulersProDialog(win, viewManager);
    });

    auto *mComic = proMenu->addMenu(QStringLiteral("Cómic / Manga Editorial EX"));
    QObject::connect(mComic->addAction(QStringLiteral("Cuchilla de Viñetas Diagonal (Divide Frame Border)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaComicEditorial::openPanelKnifeDialog(win, viewManager);
    });
    QObject::connect(mComic->addAction(QStringLiteral("Globo Inteligente (Texto + Manga Vertical)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaSmartBalloonsCam::openSmartBalloonDialog(win, viewManager);
    });
    QObject::connect(mComic->addAction(QStringLiteral("Guion de Página → Globos Automáticos")), &QAction::triggered, win, [win, viewManager]() {
        MarinaComicEditorial::openStoryScriptImporterDialog(win, viewManager);
    });
    QObject::connect(mComic->addAction(QStringLiteral("Trama Manga No Destructiva (Live Tone)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaLiveTone::openLiveToneDialog(win, viewManager);
    });
    QObject::connect(mComic->addAction(QStringLiteral("Gestor Rápido de Archivos .kra (Tomo)")), &QAction::triggered, win, [win]() {
        MarinaProTools::openMultipageManagerDialog(win);
    });

    auto *mAnim = proMenu->addMenu(QStringLiteral("Animación 2D EX"));
    QObject::connect(mAnim->addAction(QStringLiteral("Cámara 2D Animada en Vivo (Curvas Bézier + MP4)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaSmartBalloonsCam::openLive2DCameraDialog(win, viewManager);
    });
    QObject::connect(mAnim->addAction(QStringLiteral("Hoja de Exposición (Xsheet) y Exportar MP4/GIF")), &QAction::triggered, win, [win, viewManager]() {
        MarinaProTools::openAnimationProDialog(win, viewManager);
    });
    QObject::connect(mAnim->addAction(QStringLiteral("Mesa de Luz de Animación (Light Table)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaAnimProdPro::openLightTableDialog(win, viewManager);
    });

    auto *mProd = proMenu->addMenu(QStringLiteral("Productividad y Estudio"));
    QObject::connect(mProd->addAction(QStringLiteral("Grabación Timelapse Automática (MP4 15s/30s/60s)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaAnimProdPro::openTimelapseDialog(win, viewManager);
    });
    QObject::connect(mProd->addAction(QStringLiteral("Buscador y Filtro de Capas (Search Layer)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaAnimProdPro::openSearchLayerDialog(win, viewManager);
    });
    QObject::connect(mProd->addAction(QStringLiteral("Alternar Modo Simple (Interfaz Minimalista)")), &QAction::triggered, win, [win, viewManager, animBtn]() {
        MarinaAnimProdPro::toggleSimpleMinimalistMode(win, [win, viewManager, animBtn]() {
            applyCspLayout(win, viewManager, animBtn && animBtn->isChecked());
        });
    });
    QObject::connect(mProd->addAction(QStringLiteral("Modo Compañero Móvil Wi-Fi (Control Táctil + PIN)")), &QAction::triggered, win, [win, viewManager]() {
        MarinaAnimProdPro::openMobileCompanionServerDialog(win, viewManager);
    });

    auto *proBtn = new QToolButton(bar);
    proBtn->setText(QStringLiteral("Pro EX"));
    proBtn->setMenu(proMenu);
    proBtn->setPopupMode(QToolButton::InstantPopup);
    proBtn->setToolTip(QStringLiteral("Suite Marina Studio Pro EX organizada por categorías"));
    bar->addWidget(proBtn);

    // Direct 1-click Mannequin 3D Studio button on top bar (shows/raises 3D mannequin immediately!)
    auto *mannequinBtn = new QAction(QStringLiteral("Maniquí 3D"), bar);
    mannequinBtn->setToolTip(QStringLiteral("Mostrar y enfocar el Estudio 3D (Maniquí articulado + Primitivas + LT)"));
    QObject::connect(mannequinBtn, &QAction::triggered, win, [win, viewManager]() {
        QDockWidget *d3d = Marina3DStudio::create3DStudioDocker(win, viewManager);
        if (d3d) {
            d3d->setVisible(true);
            d3d->raise();
        }
    });
    bar->addAction(mannequinBtn);

    // Migrate from Clip Studio wizard
    auto *migrateBtn = new QAction(QStringLiteral("Migrar CSP"), bar);
    migrateBtn->setToolTip(QStringLiteral("Asistente para copiar tu distribución de Clip Studio Paint"));
    QObject::connect(migrateBtn, &QAction::triggered, win, [win, viewManager]() {
        openMigrateDialog(win, viewManager);
    });
    bar->addAction(migrateBtn);

    // Official Marina Studio Web Guide button (opens public GitHub Pages guide)
    auto *guideBtn = new QAction(QStringLiteral("Guía"), bar);
    guideBtn->setToolTip(QStringLiteral("Abrir la Guía Oficial Completa de Marina Studio"));
    QObject::connect(guideBtn, &QAction::triggered, win, []() {
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://gonsalvo501.github.io/MarinaStudio/")));
    });
    bar->addAction(guideBtn);

    // In-app search bar for Marina Studio Guide & features
    auto *searchEdit = new QLineEdit(bar);
    searchEdit->setObjectName(QStringLiteral("MarinaGuideSearchBox"));
    searchEdit->setPlaceholderText(QStringLiteral("Buscar en Guía..."));
    searchEdit->setFixedWidth(155);
    searchEdit->setClearButtonEnabled(true);
    const QStringList suggestions = {
        QStringLiteral("Atajos"), QStringLiteral("Tableta"), QStringLiteral("Importar .sut"),
        QStringLiteral("Estudio 3D"), QStringLiteral("Lineart LT"), QStringLiteral("Vector Lineart"),
        QStringLiteral("Borrador por Intersecciones"), QStringLiteral("Viñetas"), QStringLiteral("Tramas"),
        QStringLiteral("Bocadillos"), QStringLiteral("Líneas de enfoque"), QStringLiteral("Multipágina"),
        QStringLiteral("Clipping Mask"), QStringLiteral("Efecto de Borde"), QStringLiteral("Boceto Azul"),
        QStringLiteral("Sombreado Automático"), QStringLiteral("Puppet Warp"), QStringLiteral("Animación 2D"),
        QStringLiteral("Xsheet"), QStringLiteral("FFmpeg MP4 GIF"), QStringLiteral("Intermediate Color"),
        QStringLiteral("Selection Launcher"), QStringLiteral("Migrar CSP"), QStringLiteral("Modos de fusión"),
        QStringLiteral("Timelapse MP4"), QStringLiteral("Color Match"), QStringLiteral("Search Layer"),
        QStringLiteral("Mesa de Luz"), QStringLiteral("Malla Configurable"), QStringLiteral("Modo Compañero Wi-Fi"),
        QStringLiteral("Pincel de Cinta"), QStringLiteral("Close & Fill"), QStringLiteral("Kubelka-Munk"),
        QStringLiteral("Libro 3D"), QStringLiteral("CMYK Imprenta"), QStringLiteral("Cuchilla Viñetas")
    };
    auto *completer = new QCompleter(suggestions, searchEdit);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    completer->setFilterMode(Qt::MatchContains);
    searchEdit->setCompleter(completer);

    auto openGuideQuery = [searchEdit]() {
        const QString q = searchEdit->text().trimmed();
        QUrl url(QStringLiteral("https://gonsalvo501.github.io/MarinaStudio/"));
        if (!q.isEmpty()) {
            QUrlQuery query;
            query.addQueryItem(QStringLiteral("q"), q);
            url.setQuery(query);
        }
        QDesktopServices::openUrl(url);
    };
    QObject::connect(searchEdit, &QLineEdit::returnPressed, win, openGuideQuery);
    QObject::connect(completer, QOverload<const QString &>::of(&QCompleter::activated), win, [searchEdit, openGuideQuery](const QString &text) {
        searchEdit->setText(text);
        openGuideQuery();
    });
    bar->addWidget(searchEdit);

    // Re-apply CSP layout
    auto *layoutBtn = new QAction(QStringLiteral("Layout CSP"), bar);
    layoutBtn->setToolTip(QStringLiteral("Restaurar distribución base de Marina Studio"));
    QObject::connect(layoutBtn, &QAction::triggered, win, [win, viewManager, animBtn]() {
        applyCspLayout(win, viewManager, animBtn->isChecked());
    });
    bar->addAction(layoutBtn);

    win->addToolBar(Qt::TopToolBarArea, bar);
}

// ============================================================================
// 11. Complete Visible UI Rebranding ("Krita" -> "Marina Studio")
// ============================================================================
inline QString scrubKritaText(QString text)
{
    if (text.contains(QStringLiteral("Krita"), Qt::CaseInsensitive)) {
        text.replace(QStringLiteral("krita.org"), QStringLiteral("Marina Studio"), Qt::CaseInsensitive);
        text.replace(QStringLiteral("Krita"), QStringLiteral("Marina Studio"));
        text.replace(QStringLiteral("KRITA"), QStringLiteral("MARINA STUDIO"));
    }
    return text;
}

inline void rebrandMenuRecursive(QMenu *menu)
{
    if (!menu) {
        return;
    }
    menu->setTitle(scrubKritaText(menu->title()));
    for (QAction *act : menu->actions()) {
        if (!act) {
            continue;
        }
        act->setText(scrubKritaText(act->text()));
        act->setToolTip(scrubKritaText(act->toolTip()));
        act->setStatusTip(scrubKritaText(act->statusTip()));
        if (QMenu *sub = act->menu()) {
            rebrandMenuRecursive(sub);
        }
    }
}

inline void rebrandAllVisibleUi(KisMainWindow *win)
{
    if (!win) {
        return;
    }
    if (QMenuBar *mb = win->menuBar()) {
        for (QAction *act : mb->actions()) {
            if (!act) {
                continue;
            }
            act->setText(scrubKritaText(act->text()));
            if (QMenu *m = act->menu()) {
                rebrandMenuRecursive(m);
            }
        }
    }
    for (QDockWidget *dock : win->findChildren<QDockWidget *>()) {
        dock->setWindowTitle(scrubKritaText(dock->windowTitle()));
    }
    for (QLabel *lbl : win->findChildren<QLabel *>()) {
        const QString t = lbl->text();
        if (t.contains(QStringLiteral("Krita"), Qt::CaseInsensitive)) {
            lbl->setText(scrubKritaText(t));
        }
    }
}

inline void install(KisMainWindow *win, KisViewManager *viewManager)
{
    if (!win) {
        return;
    }

    win->setWindowTitle(QStringLiteral("Marina Studio"));
    const QString icoPath = QCoreApplication::applicationDirPath() + QStringLiteral("/marinastudio.ico");
    if (QFile::exists(icoPath)) {
        const QIcon appIcon(icoPath);
        if (qApp) {
            qApp->setWindowIcon(appIcon);
        }
        win->setWindowIcon(appIcon);
    }

    // Auto-configure bundled FFmpeg for 1-click MP4/GIF animation export
    const QString bundledFfmpeg = QCoreApplication::applicationDirPath() + QStringLiteral("/ffmpeg.exe");
    if (QFile::exists(bundledFfmpeg)) {
        KisConfig cfg(false);
        cfg.setFFMpegLocation(bundledFfmpeg);
    }

    // Redirect Help -> Manual directly to Marina Studio's public Web Guide
    if (viewManager && viewManager->actionCollection()) {
        if (QAction *helpAct = viewManager->actionCollection()->action(QStringLiteral("help_contents"))) {
            helpAct->disconnect();
            QObject::connect(helpAct, &QAction::triggered, win, []() {
                QDesktopServices::openUrl(QUrl(QStringLiteral("https://gonsalvo501.github.io/MarinaStudio/")));
            });
        }
    }

    QPointer<KisMainWindow> safeWinInit(win);
    QPointer<KisViewManager> safeVmInit(viewManager);
    QTimer::singleShot(350, win, [safeWinInit, safeVmInit]() {
        if (!safeWinInit) return;
        if (qApp) {
            qApp->setStyleSheet(darkStyleSheet());
        }
        installCommandBar(safeWinInit, safeVmInit);
        installCanvasBottomBar(safeWinInit, safeVmInit);
        installSelectionLauncher(safeWinInit, safeVmInit);
        applyCspDefaultShortcuts(safeVmInit);
        applyCspLayout(safeWinInit, safeVmInit, false);
        rebrandAllVisibleUi(safeWinInit);
        safeWinInit->setWindowTitle(QStringLiteral("Marina Studio"));
        const QString delayedIco = QCoreApplication::applicationDirPath() + QStringLiteral("/marinastudio.ico");
        if (QFile::exists(delayedIco)) {
            const QIcon appIcon(delayedIco);
            if (qApp) {
                qApp->setWindowIcon(appIcon);
            }
            safeWinInit->setWindowIcon(appIcon);
        }
    });
}

} // namespace MarinaStudioUI

#endif // MARINASTUDIO_UI_H
