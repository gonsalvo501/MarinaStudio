/*
 * Marina Studio — Comic / Manga Studio & 1-Click Layer Pro Tools
 * Native C++/Qt dockers for:
 *   - Manga panel borders & automatic multi-panel page grids
 *   - 1-click Screentones (dots 45°, lines, crosshatch, selection-aware)
 *   - Speech bubbles (oval + tail, thought cloud, shout burst, narration box)
 *   - Manga Focus Lines (radial) & Speed Lines (parallel)
 *   - Layer Pro: 1-click Clipping Mask, Border Effect, Blue Sketch Tint
 */

#ifndef MARINASTUDIO_COMIC_AND_LAYER_PRO_H
#define MARINASTUDIO_COMIC_AND_LAYER_PRO_H

#include <cmath>
#include <QAction>
#include <QColor>
#include <QComboBox>
#include <QDockWidget>
#include <QDomDocument>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QWidget>

#include <KoColorSpaceRegistry.h>
#include <KoShape.h>
#include <SvgParser.h>
#include "KisDocument.h"
#include "KisMainWindow.h"
#include "KisViewManager.h"
#include "flake/kis_shape_controller.h"
#include "flake/kis_shape_layer.h"
#include "kis_group_layer.h"
#include "kis_image.h"
#include "kis_node_manager.h"
#include "kis_paint_device.h"
#include "kis_paint_layer.h"
#include "kis_selection.h"
#include "kis_transaction.h"
#include <kactioncollection.h>
#include "MarinaLiveTone.h"

namespace MarinaComicStudio
{

inline KisPaintLayerSP addQImageAsNewLayer(KisViewManager *viewManager, const QImage &qimg, const QString &layerName, quint8 opacity = OPACITY_OPAQUE_U8, const QString &compositeOpId = QString())
{
    if (!viewManager || !viewManager->image()) {
        return KisPaintLayerSP();
    }
    KisImageSP image = viewManager->image();
    QImage argb = qimg.convertToFormat(QImage::Format_ARGB32);

    KisPaintLayerSP layer = new KisPaintLayer(image, layerName, opacity);
    if (!compositeOpId.isEmpty()) {
        layer->setCompositeOpId(compositeOpId);
    }
    layer->paintDevice()->convertFromQImage(argb, nullptr);

    KisNodeSP parent = image->root();
    KisNodeSP above = viewManager->activeNode();
    if (above && above->parent()) {
        parent = above->parent();
    } else {
        above = parent->lastChild();
    }

    image->addNode(layer, parent, above);
    image->refreshGraphAsync();
    return layer;
}

inline bool addSvgAsVectorLayer(KisViewManager *viewManager, const QString &svgXml, const QString &layerName)
{
    if (!viewManager || !viewManager->image() || !viewManager->document()) {
        return false;
    }
    KisImageSP image = viewManager->image();
    KisDocument *kdoc = viewManager->document();
    auto *sc = dynamic_cast<KisShapeController *>(kdoc->shapeController());
    if (!sc) {
        return false;
    }

    QDomDocument xmlDoc;
    if (!xmlDoc.setContent(svgXml)) {
        return false;
    }

    SvgParser parser(sc->resourceManager());
    parser.setResolution(image->bounds(), image->xRes() * 72.0);
    const QList<KoShape *> shapes = parser.parseSvg(xmlDoc.documentElement());
    if (shapes.isEmpty()) {
        return false;
    }

    KisShapeLayerSP shapeLayer = new KisShapeLayer(sc, image, layerName, OPACITY_OPAQUE_U8);
    for (KoShape *s : shapes) {
        shapeLayer->addShape(s);
    }

    KisNodeSP parent = image->root();
    KisNodeSP above = viewManager->activeNode();
    if (above && above->parent()) {
        parent = above->parent();
    } else {
        above = parent->lastChild();
    }

    image->addNode(shapeLayer, parent, above);
    image->refreshGraphAsync();
    return true;
}

inline void generateComicPanels(KisViewManager *vm, int cols, int rows, int borderPx, int gutterPx)
{
    if (!vm || !vm->image()) {
        return;
    }
    KisImageSP img = vm->image();
    const int W = img->width();
    const int H = img->height();
    const int marginX = std::max(30, W / 18);
    const int marginY = std::max(30, H / 18);
    const int usableW = W - 2 * marginX - (cols - 1) * gutterPx;
    const int usableH = H - 2 * marginY - (rows - 1) * gutterPx;
    const int cellW = std::max(20, usableW / std::max(1, cols));
    const int cellH = std::max(20, usableH / std::max(1, rows));

    // Build native node-editable SVG vector panel borders
    QString svg = QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%1\" height=\"%2\" viewBox=\"0 0 %1 %2\">")
                      .arg(W).arg(H);
    const int sw = std::max(2, borderPx);
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            const int x = marginX + c * (cellW + gutterPx);
            const int y = marginY + r * (cellH + gutterPx);
            svg += QStringLiteral("<rect x=\"%1\" y=\"%2\" width=\"%3\" height=\"%4\" fill=\"none\" stroke=\"#000000\" stroke-width=\"%5\"/>")
                       .arg(x).arg(y).arg(cellW).arg(cellH).arg(sw);
        }
    }
    svg += QStringLiteral("</svg>");

    if (addSvgAsVectorLayer(vm, svg, QStringLiteral("Viñetas Vector %1×%2").arg(cols).arg(rows))) {
        return;
    }

    // Fallback to raster if vector controller unavailable
    QImage canvas(W, H, QImage::Format_ARGB32);
    canvas.fill(Qt::transparent);
    QPainter p(&canvas);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(Qt::black, sw, Qt::SolidLine, Qt::SquareCap, Qt::MiterJoin));
    p.setBrush(Qt::NoBrush);
    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            p.drawRect(marginX + c * (cellW + gutterPx), marginY + r * (cellH + gutterPx), cellW, cellH);
        }
    }
    p.end();
    addQImageAsNewLayer(vm, canvas, QStringLiteral("Viñetas %1×%2").arg(cols).arg(rows));
}

inline void generateScreentone(KisViewManager *vm, int mode, int spacingPx, int dotRadiusPx)
{
    if (!vm || !vm->image()) {
        return;
    }
    KisImageSP img = vm->image();
    const int W = img->width();
    const int H = img->height();
    QRect targetRect(0, 0, W, H);
    KisSelectionSP sel = vm->selection();
    if (sel && !sel->selectedRect().isEmpty()) {
        targetRect = sel->selectedRect().intersected(QRect(0, 0, W, H));
    }

    QImage canvas(W, H, QImage::Format_ARGB32);
    canvas.fill(Qt::transparent);

    QPainter p(&canvas);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setClipRect(targetRect);

    const int step = std::max(4, spacingPx);
    if (mode == 0) {
        // Classic 45° Manga Dot Screentone
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(20, 20, 20, 235));
        const double r = std::max(1.0, static_cast<double>(dotRadiusPx));
        int rowIdx = 0;
        for (int y = targetRect.top(); y <= targetRect.bottom(); y += step) {
            const int offset = (rowIdx % 2 == 0) ? 0 : (step / 2);
            for (int x = targetRect.left() - step; x <= targetRect.right() + step; x += step) {
                p.drawEllipse(QPointF(x + offset, y), r, r);
            }
            ++rowIdx;
        }
    } else if (mode == 1) {
        // Horizontal lines
        p.setPen(QPen(QColor(20, 20, 20, 220), std::max(1, dotRadiusPx)));
        for (int y = targetRect.top(); y <= targetRect.bottom(); y += step) {
            p.drawLine(targetRect.left(), y, targetRect.right(), y);
        }
    } else {
        // Diagonal 45° crosshatch
        p.setPen(QPen(QColor(20, 20, 20, 210), std::max(1, dotRadiusPx)));
        const int diag = targetRect.width() + targetRect.height();
        for (int d = -targetRect.height(); d <= diag; d += step) {
            p.drawLine(targetRect.left() + d, targetRect.top(),
                       targetRect.left() + d - targetRect.height(), targetRect.bottom());
            if (mode == 3) {
                p.drawLine(targetRect.left() + d - targetRect.height(), targetRect.top(),
                           targetRect.left() + d, targetRect.bottom());
            }
        }
    }
    p.end();

    // Respect exact lasso/wand selection mask (not just rectangular bounding box)
    if (sel && sel->projection() && !sel->selectedRect().isEmpty()) {
        QImage selMask = sel->projection()->convertToQImage(nullptr, 0, 0, W, H).convertToFormat(QImage::Format_Grayscale8);
        for (int y = targetRect.top(); y <= targetRect.bottom(); ++y) {
            QRgb *dstLine = reinterpret_cast<QRgb *>(canvas.scanLine(y));
            const uchar *mLine = selMask.constScanLine(y);
            for (int x = targetRect.left(); x <= targetRect.right(); ++x) {
                const int ma = mLine[x];
                if (ma == 0) {
                    dstLine[x] = 0;
                } else if (ma < 255 && qAlpha(dstLine[x]) > 0) {
                    dstLine[x] = qRgba(qRed(dstLine[x]), qGreen(dstLine[x]), qBlue(dstLine[x]), (qAlpha(dstLine[x]) * ma) / 255);
                }
            }
        }
    }

    addQImageAsNewLayer(vm, canvas, QStringLiteral("Trama Manga"));
}

inline void generateSpeechBubble(KisViewManager *vm, int bubbleType)
{
    if (!vm || !vm->image()) {
        return;
    }
    KisImageSP img = vm->image();
    const int W = img->width();
    const int H = img->height();
    const int bw = std::max(220, W / 3);
    const int bh = std::max(150, H / 5);
    const int cx = W / 2;
    const int cy = H / 2;
    const int strokeW = std::max(4, std::min(W, H) / 260);

    // Build native node-editable SVG speech bubble (tail & contour editable live with Shape Edit tool!)
    QString svg = QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%1\" height=\"%2\" viewBox=\"0 0 %1 %2\">")
                      .arg(W).arg(H);
    if (bubbleType == 0) {
        // Oval + editable tail path (clean inner white fill masks interior seam cleanly)
        const double rx = bw * 0.5, ry = bh * 0.5;
        svg += QStringLiteral("<path d=\"M %1 %2 Q %3 %4 %5 %6 Q %7 %8 %9 %10 Z\" fill=\"#ffffff\" stroke=\"#000000\" stroke-width=\"%11\" stroke-linejoin=\"round\"/>")
                   .arg(cx - bw * 0.14).arg(cy + bh * 0.34)
                   .arg(cx - bw * 0.22).arg(cy + bh * 0.62)
                   .arg(cx - bw * 0.28).arg(cy + bh * 0.78)
                   .arg(cx - bw * 0.06).arg(cy + bh * 0.58)
                   .arg(cx + bw * 0.06).arg(cy + bh * 0.38)
                   .arg(strokeW);
        svg += QStringLiteral("<ellipse cx=\"%1\" cy=\"%2\" rx=\"%3\" ry=\"%4\" fill=\"#ffffff\" stroke=\"#000000\" stroke-width=\"%5\"/>")
                   .arg(cx).arg(cy).arg(rx).arg(ry).arg(strokeW);
        svg += QStringLiteral("<path d=\"M %1 %2 Q %3 %4 %5 %6 Q %7 %8 %9 %10 Z\" fill=\"#ffffff\" stroke=\"none\"/>")
                   .arg(cx - bw * 0.13).arg(cy + bh * 0.34)
                   .arg(cx - bw * 0.21).arg(cy + bh * 0.60)
                   .arg(cx - bw * 0.26).arg(cy + bh * 0.73)
                   .arg(cx - bw * 0.07).arg(cy + bh * 0.56)
                   .arg(cx + bw * 0.05).arg(cy + bh * 0.38);
    } else if (bubbleType == 1) {
        // Thought cloud (editable circles)
        const int bumps = 12;
        for (int i = 0; i < bumps; ++i) {
            const double ang = (2.0 * M_PI * i) / bumps;
            svg += QStringLiteral("<ellipse cx=\"%1\" cy=\"%2\" rx=\"%3\" ry=\"%4\" fill=\"#ffffff\" stroke=\"#000000\" stroke-width=\"%5\"/>")
                       .arg(cx + std::cos(ang) * bw * 0.36).arg(cy + std::sin(ang) * bh * 0.34)
                       .arg(bw * 0.15).arg(bh * 0.18).arg(strokeW);
        }
        svg += QStringLiteral("<ellipse cx=\"%1\" cy=\"%2\" rx=\"%3\" ry=\"%4\" fill=\"#ffffff\" stroke=\"none\"/>")
                   .arg(cx).arg(cy).arg(bw * 0.38).arg(bh * 0.36);
        svg += QStringLiteral("<circle cx=\"%1\" cy=\"%2\" r=\"%3\" fill=\"#ffffff\" stroke=\"#000000\" stroke-width=\"%4\"/>")
                   .arg(cx - bw * 0.22).arg(cy + bh * 0.62).arg(bw * 0.05).arg(strokeW);
        svg += QStringLiteral("<circle cx=\"%1\" cy=\"%2\" r=\"%3\" fill=\"#ffffff\" stroke=\"#000000\" stroke-width=\"%4\"/>")
                   .arg(cx - bw * 0.30).arg(cy + bh * 0.78).arg(bw * 0.03).arg(strokeW);
    } else if (bubbleType == 2) {
        // Shout / explosion polygon
        QString pts;
        const int spikes = 20;
        for (int i = 0; i < spikes * 2; ++i) {
            const double ang = (M_PI * i) / spikes;
            const double rx = (i % 2 == 0) ? (bw * 0.56) : (bw * 0.38);
            const double ry = (i % 2 == 0) ? (bh * 0.56) : (bh * 0.38);
            pts += QStringLiteral("%1,%2 ").arg(cx + std::cos(ang) * rx).arg(cy + std::sin(ang) * ry);
        }
        svg += QStringLiteral("<polygon points=\"%1\" fill=\"#ffffff\" stroke=\"#000000\" stroke-width=\"%2\"/>")
                   .arg(pts.trimmed()).arg(strokeW);
    } else {
        svg += QStringLiteral("<rect x=\"%1\" y=\"%2\" width=\"%3\" height=\"%4\" fill=\"#ffffff\" stroke=\"#000000\" stroke-width=\"%5\"/>")
                   .arg(cx - bw / 2.0).arg(cy - bh / 2.0).arg(bw).arg(bh).arg(strokeW);
    }
    svg += QStringLiteral("</svg>");

    if (addSvgAsVectorLayer(vm, svg, QStringLiteral("Bocadillo Vector"))) {
        return;
    }

    QImage canvas(W, H, QImage::Format_ARGB32);
    canvas.fill(Qt::transparent);
    QPainter p(&canvas);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(Qt::black, strokeW, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::white);
    p.drawEllipse(QRectF(cx - bw / 2.0, cy - bh / 2.0, bw, bh));
    p.end();
    addQImageAsNewLayer(vm, canvas, QStringLiteral("Bocadillo"));
}

inline void generateActionLines(KisViewManager *vm, bool radialFocus)
{
    if (!vm || !vm->image()) {
        return;
    }
    KisImageSP img = vm->image();
    const int W = img->width();
    const int H = img->height();
    QImage canvas(W, H, QImage::Format_ARGB32);
    canvas.fill(Qt::transparent);

    QPainter p(&canvas);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::black);

    auto *rng = QRandomGenerator::global();
    if (radialFocus) {
        const double cx = W / 2.0;
        const double cy = H / 2.0;
        const double outerR = std::hypot(W, H) * 0.65;
        const double innerBase = std::min(W, H) * 0.24;
        const int count = 130;
        for (int i = 0; i < count; ++i) {
            const double ang = (2.0 * M_PI * i) / count + (rng->generateDouble() - 0.5) * 0.02;
            const double rIn = innerBase * (0.85 + rng->generateDouble() * 0.45);
            const double spread = 0.004 + rng->generateDouble() * 0.012;
            QPolygonF tri;
            tri << QPointF(cx + std::cos(ang) * rIn, cy + std::sin(ang) * rIn)
                << QPointF(cx + std::cos(ang - spread) * outerR, cy + std::sin(ang - spread) * outerR)
                << QPointF(cx + std::cos(ang + spread) * outerR, cy + std::sin(ang + spread) * outerR);
            p.drawPolygon(tri);
        }
    } else {
        // Horizontal manga speed lines
        const int count = 110;
        for (int i = 0; i < count; ++i) {
            const double y = rng->generateDouble() * H;
            const double thickness = 1.5 + rng->generateDouble() * 5.0;
            const double xStart = (rng->generateDouble() < 0.5) ? 0.0 : W * (0.15 + rng->generateDouble() * 0.35);
            const double xEnd = W * (0.55 + rng->generateDouble() * 0.45);
            QPolygonF streak;
            streak << QPointF(xStart, y - thickness * 0.5)
                   << QPointF(xEnd, y)
                   << QPointF(xStart, y + thickness * 0.5);
            p.drawPolygon(streak);
        }
    }
    p.end();

    addQImageAsNewLayer(vm, canvas, radialFocus ? QStringLiteral("Líneas de enfoque") : QStringLiteral("Líneas de velocidad"));
}

inline void applyLayerBorderEffect(KisViewManager *vm, int strokePx, const QColor &borderColor)
{
    if (!vm || !vm->image() || !vm->activeNode() || !vm->activeNode()->paintDevice()) {
        QMessageBox::information(nullptr, QStringLiteral("Efecto de Borde — Marina Studio"),
                                 QStringLiteral("Abre un documento y selecciona una capa de pintura primero."));
        return;
    }
    KisImageSP img = vm->image();
    KisPaintDeviceSP dev = vm->activeNode()->paintDevice();
    QRect bounds = dev->exactBounds().intersected(img->bounds());
    if (bounds.isEmpty()) {
        QMessageBox::information(nullptr, QStringLiteral("Efecto de Borde — Marina Studio"),
                                 QStringLiteral("La capa activa está vacía."));
        return;
    }

    QImage src = dev->convertToQImage(nullptr, 0, 0, img->width(), img->height()).convertToFormat(QImage::Format_ARGB32);
    QImage out(src.size(), QImage::Format_ARGB32);
    out.fill(Qt::transparent);

    const int r = std::max(1, std::min(16, strokePx));
    const int minX = std::max(0, bounds.left() - r);
    const int maxX = std::min(src.width() - 1, bounds.right() + r);
    const int minY = std::max(0, bounds.top() - r);
    const int maxY = std::min(src.height() - 1, bounds.bottom() + r);
    const QRgb borderRgb = borderColor.rgba();
    const int r2 = r * r;

    // Exact 1px-step circular dilation using scanlines (preserves 1px strokes cleanly)
    for (int y = minY; y <= maxY; ++y) {
        const QRgb *curSrc = reinterpret_cast<const QRgb *>(src.constScanLine(y));
        QRgb *dstLine = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = minX; x <= maxX; ++x) {
            if (qAlpha(curSrc[x]) > 20) {
                dstLine[x] = borderRgb;
                continue;
            }
            bool hit = false;
            for (int dy = -r; dy <= r && !hit; ++dy) {
                const int ny = y + dy;
                if (ny < 0 || ny >= src.height()) continue;
                const int maxDx = static_cast<int>(std::sqrt(static_cast<double>(r2 - dy * dy)));
                const QRgb *srcLine = reinterpret_cast<const QRgb *>(src.constScanLine(ny));
                const int xLo = std::max(0, x - maxDx);
                const int xHi = std::min(src.width() - 1, x + maxDx);
                for (int nx = xLo; nx <= xHi; ++nx) {
                    if (qAlpha(srcLine[nx]) > 20) {
                        hit = true;
                        break;
                    }
                }
            }
            if (hit) {
                dstLine[x] = borderRgb;
            }
        }
    }

    // Add outline layer directly below active node
    KisPaintLayerSP borderLayer = new KisPaintLayer(img, QStringLiteral("Efecto de borde"), OPACITY_OPAQUE_U8);
    borderLayer->paintDevice()->convertFromQImage(out, nullptr);
    KisNodeSP active = vm->activeNode();
    KisNodeSP parent = active->parent() ? active->parent() : KisNodeSP(img->root());
    img->addNode(borderLayer, parent, active->prevSibling());
    img->refreshGraphAsync();
}

inline void applyBlueSketchTint(KisViewManager *vm)
{
    if (!vm || !vm->image() || !vm->activeNode() || !vm->activeNode()->paintDevice()) {
        QMessageBox::information(nullptr, QStringLiteral("Boceto Azul — Marina Studio"),
                                 QStringLiteral("Abre un documento y selecciona una capa de pintura primero."));
        return;
    }
    KisImageSP img = vm->image();
    KisPaintDeviceSP dev = vm->activeNode()->paintDevice();
    QRect bounds = dev->exactBounds().intersected(img->bounds());
    if (bounds.isEmpty()) {
        return;
    }

    QImage src = dev->convertToQImage(nullptr, 0, 0, img->width(), img->height()).convertToFormat(QImage::Format_ARGB32);
    for (int y = bounds.top(); y <= bounds.bottom(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(src.scanLine(y));
        for (int x = bounds.left(); x <= bounds.right(); ++x) {
            const int a = qAlpha(line[x]);
            if (a > 0) {
                line[x] = qRgba(59, 142, 234, a);
            }
        }
    }
    KisTransaction txn(kundo2_i18n("Boceto Azul"), dev);
    dev->convertFromQImage(src, nullptr);
    txn.commit(img->undoAdapter());
    vm->activeNode()->setDirty(bounds);
    img->refreshGraphAsync();
}

inline QDockWidget *createComicStudioDocker(KisMainWindow *win, KisViewManager *vm)
{
    if (auto *existing = win->findChild<QDockWidget *>(QStringLiteral("MarinaComicDocker"))) {
        return existing;
    }

    auto *dock = new QDockWidget(QStringLiteral("Cómic"), win);
    dock->setObjectName(QStringLiteral("MarinaComicDocker"));

    auto *scroll = new QScrollArea(dock);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto *root = new QWidget(scroll);
    auto *layout = new QVBoxLayout(root);
    layout->setContentsMargins(5, 5, 5, 5);
    layout->setSpacing(6);

    // 1. Viñetas
    auto *panelBox = new QGroupBox(QStringLiteral("Viñetas automáticas"), root);
    auto *panelV = new QVBoxLayout(panelBox);
    panelV->setContentsMargins(4, 8, 4, 4);
    panelV->setSpacing(4);

    auto *bwRow = new QHBoxLayout();
    bwRow->addWidget(new QLabel(QStringLiteral("Borde px:"), panelBox));
    auto *spinBorder = new QSpinBox(panelBox);
    spinBorder->setRange(2, 30);
    spinBorder->setValue(8);
    bwRow->addWidget(spinBorder);
    panelV->addLayout(bwRow);

    auto *pGrid = new QGridLayout();
    auto *b1x1 = new QPushButton(QStringLiteral("Marco 1×1"), panelBox);
    auto *b2x2 = new QPushButton(QStringLiteral("2×2"), panelBox);
    auto *b3x2 = new QPushButton(QStringLiteral("3×2 Manga"), panelBox);
    auto *b1x3 = new QPushButton(QStringLiteral("1×3 Tira"), panelBox);
    pGrid->addWidget(b1x1, 0, 0); pGrid->addWidget(b2x2, 0, 1);
    pGrid->addWidget(b3x2, 1, 0); pGrid->addWidget(b1x3, 1, 1);
    panelV->addLayout(pGrid);

    QObject::connect(b1x1, &QPushButton::clicked, dock, [vm, spinBorder]() { generateComicPanels(vm, 1, 1, spinBorder->value(), 28); });
    QObject::connect(b2x2, &QPushButton::clicked, dock, [vm, spinBorder]() { generateComicPanels(vm, 2, 2, spinBorder->value(), 28); });
    QObject::connect(b3x2, &QPushButton::clicked, dock, [vm, spinBorder]() { generateComicPanels(vm, 2, 3, spinBorder->value(), 26); });
    QObject::connect(b1x3, &QPushButton::clicked, dock, [vm, spinBorder]() { generateComicPanels(vm, 1, 3, spinBorder->value(), 26); });

    auto *bFolders = new QPushButton(QStringLiteral("Carpetas Enmascaradas (2×2)"), panelBox);
    bFolders->setToolTip(QStringLiteral("Crea 4 carpetas independientes con máscara de recorte por viñeta"));
    QObject::connect(bFolders, &QPushButton::clicked, dock, [vm, spinBorder]() {
        if (!vm || !vm->image()) return;
        KisImageSP img = vm->image();
        const int W = img->width(), H = img->height();
        const int marginX = std::max(30, W / 18), marginY = std::max(30, H / 18), gutter = 28;
        const int cw = std::max(20, (W - 2 * marginX - gutter) / 2);
        const int ch = std::max(20, (H - 2 * marginY - gutter) / 2);
        int idx = 1;
        for (int r = 0; r < 2; ++r) {
            for (int c = 0; c < 2; ++c) {
                const int x = marginX + c * (cw + gutter);
                const int y = marginY + r * (ch + gutter);
                KisGroupLayerSP grp = new KisGroupLayer(img, QStringLiteral("Viñeta %1").arg(idx++), OPACITY_OPAQUE_U8);
                QImage maskImg(W, H, QImage::Format_ARGB32);
                maskImg.fill(Qt::transparent);
                QPainter p(&maskImg);
                p.fillRect(x, y, cw, ch, Qt::white);
                p.end();
                KisPaintLayerSP base = new KisPaintLayer(img, QStringLiteral("Fondo Viñeta"), OPACITY_OPAQUE_U8);
                base->paintDevice()->convertFromQImage(maskImg, nullptr);
                KisPaintLayerSP draw = new KisPaintLayer(img, QStringLiteral("Dibujo (Recortado)"), OPACITY_OPAQUE_U8);
                draw->disableAlphaChannel(true);
                img->addNode(grp, img->root(), img->root()->lastChild());
                img->addNode(base, grp, nullptr);
                img->addNode(draw, grp, base);
            }
        }
        generateComicPanels(vm, 2, 2, spinBorder->value(), gutter);
    });
    panelV->addWidget(bFolders);
    layout->addWidget(panelBox);

    // 2. Tramas (Screentones)
    auto *toneBox = new QGroupBox(QStringLiteral("Tramas (Screentones)"), root);
    auto *toneV = new QVBoxLayout(toneBox);
    toneV->setContentsMargins(4, 8, 4, 4);
    toneV->setSpacing(4);

    auto *cbTone = new QComboBox(toneBox);
    cbTone->addItems({QStringLiteral("Puntos 45° (Manga)"), QStringLiteral("Líneas horizontales"), QStringLiteral("Diagonal 45°"), QStringLiteral("Trama cruzada")});
    toneV->addWidget(cbTone);

    auto *tRow = new QHBoxLayout();
    tRow->addWidget(new QLabel(QStringLiteral("Paso:"), toneBox));
    auto *spinStep = new QSpinBox(toneBox); spinStep->setRange(4, 30); spinStep->setValue(10);
    tRow->addWidget(spinStep);
    tRow->addWidget(new QLabel(QStringLiteral("Grosor:"), toneBox));
    auto *spinDot = new QSpinBox(toneBox); spinDot->setRange(1, 12); spinDot->setValue(3);
    tRow->addWidget(spinDot);
    toneV->addLayout(tRow);

    auto *btnTone = new QPushButton(QStringLiteral("Aplicar Trama en 1 clic"), toneBox);
    QObject::connect(btnTone, &QPushButton::clicked, dock, [vm, cbTone, spinStep, spinDot]() {
        generateScreentone(vm, cbTone->currentIndex(), spinStep->value(), spinDot->value());
    });
    toneV->addWidget(btnTone);

    auto *btnLiveTone = new QPushButton(QStringLiteral("✦ Trama en Vivo (No Destructiva)"), toneBox);
    btnLiveTone->setStyleSheet(QStringLiteral("background:#3a608a; color:#fff; font-weight:600;"));
    btnLiveTone->setToolTip(QStringLiteral("Convierte tu capa gris en trama manga ajustable (LPI/ángulo/forma) manteniendo intacta la capa original"));
    QObject::connect(btnLiveTone, &QPushButton::clicked, dock, [win, vm]() {
        MarinaLiveTone::openLiveToneDialog(win, vm);
    });
    toneV->addWidget(btnLiveTone);
    layout->addWidget(toneBox);

    // 3. Bocadillos y Líneas de acción
    auto *fxBox = new QGroupBox(QStringLiteral("Bocadillos y Acción"), root);
    auto *fxGrid = new QGridLayout(fxBox);
    fxGrid->setContentsMargins(4, 8, 4, 4);
    fxGrid->setSpacing(3);

    auto *bOval  = new QPushButton(QStringLiteral("Globo Óvalo"), fxBox);
    auto *bCloud = new QPushButton(QStringLiteral("Pensamiento"), fxBox);
    auto *bShout = new QPushButton(QStringLiteral("Grito"), fxBox);
    auto *bBox   = new QPushButton(QStringLiteral("Narración"), fxBox);
    auto *bFocus = new QPushButton(QStringLiteral("Líneas Enfoque"), fxBox);
    auto *bSpeed = new QPushButton(QStringLiteral("Líneas Velocidad"), fxBox);

    fxGrid->addWidget(bOval, 0, 0);  fxGrid->addWidget(bCloud, 0, 1);
    fxGrid->addWidget(bShout, 1, 0); fxGrid->addWidget(bBox, 1, 1);
    fxGrid->addWidget(bFocus, 2, 0); fxGrid->addWidget(bSpeed, 2, 1);

    QObject::connect(bOval,  &QPushButton::clicked, dock, [vm]() { generateSpeechBubble(vm, 0); });
    QObject::connect(bCloud, &QPushButton::clicked, dock, [vm]() { generateSpeechBubble(vm, 1); });
    QObject::connect(bShout, &QPushButton::clicked, dock, [vm]() { generateSpeechBubble(vm, 2); });
    QObject::connect(bBox,   &QPushButton::clicked, dock, [vm]() { generateSpeechBubble(vm, 3); });
    QObject::connect(bFocus, &QPushButton::clicked, dock, [vm]() { generateActionLines(vm, true); });
    QObject::connect(bSpeed, &QPushButton::clicked, dock, [vm]() { generateActionLines(vm, false); });
    layout->addWidget(fxBox);

    // 4. Propiedades de Capa Pro (1-Click Clipping, Border Effect, Blue Sketch)
    auto *layerProBox = new QGroupBox(QStringLiteral("Capa Pro (1 clic)"), root);
    auto *lpV = new QVBoxLayout(layerProBox);
    lpV->setContentsMargins(4, 8, 4, 4);
    lpV->setSpacing(4);

    auto *bClip = new QPushButton(QStringLiteral("Recortar a capa inferior (Clipping)"), layerProBox);
    QObject::connect(bClip, &QPushButton::clicked, dock, [vm]() {
        if (vm && vm->actionCollection()) {
            if (QAction *a = vm->actionCollection()->action(QStringLiteral("create_quick_clipping_group"))) {
                a->trigger();
            }
        }
    });
    lpV->addWidget(bClip);

    auto *bBorderRow = new QHBoxLayout();
    auto *spinOutline = new QSpinBox(layerProBox);
    spinOutline->setRange(2, 16);
    spinOutline->setValue(6);
    auto *bBorderW = new QPushButton(QStringLiteral("Borde Blanco"), layerProBox);
    auto *bBorderB = new QPushButton(QStringLiteral("Borde Negro"), layerProBox);
    bBorderRow->addWidget(spinOutline);
    bBorderRow->addWidget(bBorderW);
    bBorderRow->addWidget(bBorderB);
    lpV->addLayout(bBorderRow);

    QObject::connect(bBorderW, &QPushButton::clicked, dock, [vm, spinOutline]() {
        applyLayerBorderEffect(vm, spinOutline->value(), Qt::white);
    });
    QObject::connect(bBorderB, &QPushButton::clicked, dock, [vm, spinOutline]() {
        applyLayerBorderEffect(vm, spinOutline->value(), Qt::black);
    });

    auto *bBlue = new QPushButton(QStringLiteral("Color de Capa: Boceto Azul"), layerProBox);
    QObject::connect(bBlue, &QPushButton::clicked, dock, [vm]() {
        applyBlueSketchTint(vm);
    });
    lpV->addWidget(bBlue);

    layout->addWidget(layerProBox);
    layout->addStretch(1);

    scroll->setWidget(root);
    dock->setWidget(scroll);
    return dock;
}

} // namespace MarinaComicStudio

#endif // MARINASTUDIO_COMIC_AND_LAYER_PRO_H
