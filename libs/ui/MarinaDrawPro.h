/*
 * Marina Studio — Advanced Drawing, Pigment Mixing & Smart Fill Engine (v2.5.0)
 *   1. Physical Kubelka-Munk Perceptual Pigment Mixing (Blue + Yellow = Vibrant Green!)
 *   2. Interactive Ribbon Brush Overlay (continuous chain / lace / zipper / leaves / custom PNG deformed along stroke)
 *   3. Smart Close & Fill Lasso + 1-Click Paint Unfilled Micro-Gaps + Reference-Layer Anti-Overflow Mask
 *   4. Real-Time Watercolor Edge Effect (pigment pooling along paint boundaries)
 */

#ifndef MARINASTUDIO_DRAW_PRO_H
#define MARINASTUDIO_DRAW_PRO_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <queue>
#include <vector>

#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPointF>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QVBoxLayout>
#include <QWidget>

#include <KoCanvasResourceProvider.h>
#include <KoColor.h>
#include <KoColorSpaceRegistry.h>
#include <KoCompositeOpRegistry.h>

#include "KisMainWindow.h"
#include "KisViewManager.h"
#include "MarinaComicAndLayerPro.h"
#include "canvas/kis_canvas2.h"
#include "kis_coordinates_converter.h"
#include "kis_image.h"
#include "kis_paint_device.h"
#include "kis_paint_layer.h"

namespace MarinaDrawPro
{

// ============================================================================
// 1. Physical Kubelka-Munk Subtractive Pigment Color Mixing (Perceptual Mixing)
// ============================================================================
inline float srgbToLinear(float c)
{
    return (c <= 0.04045f) ? (c / 12.92f) : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

inline float linearToSrgb(float c)
{
    c = std::max(0.0f, std::min(1.0f, c));
    return (c <= 0.0031308f) ? (12.92f * c) : (1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f);
}

// Convert linear RGB to 6-band spectral reflectance approximation (R, O, Y, G, C, B)
inline std::array<float, 6> rgbToSpectrum(float r, float g, float b)
{
    // Wide-band smooth spectral basis so Blue (0,0,1) + Yellow (1,1,0) preserves Green energy!
    const float s0 = std::max(0.005f, r);                                   // Red
    const float s1 = std::max(0.005f, 0.72f * r + 0.28f * g);               // Orange
    const float s2 = std::max(0.005f, 0.48f * r + 0.52f * g);               // Yellow
    const float s3 = std::max(0.005f, 0.12f * r + 0.76f * g + 0.12f * b);   // Green
    const float s4 = std::max(0.005f, 0.45f * g + 0.55f * b);               // Cyan
    const float s5 = std::max(0.005f, b);                                   // Blue
    return {s0, s1, s2, s3, s4, s5};
}

inline QColor spectrumToQColor(const std::array<float, 6> &s)
{
    const float r = std::max(0.0f, std::min(1.0f, 0.78f * s[0] + 0.22f * s[1]));
    const float g = std::max(0.0f, std::min(1.0f, 0.18f * s[2] + 0.64f * s[3] + 0.18f * s[4]));
    const float b = std::max(0.0f, std::min(1.0f, 0.22f * s[4] + 0.78f * s[5]));
    return QColor(static_cast<int>(linearToSrgb(r) * 255.0f + 0.5f),
                  static_cast<int>(linearToSrgb(g) * 255.0f + 0.5f),
                  static_cast<int>(linearToSrgb(b) * 255.0f + 0.5f));
}

// True Kubelka-Munk K/S concentration mix of 4 corner pigments (or 2 pigments with weights)
inline QColor mixKubelkaMunk4(const QColor &c00, const QColor &c10, const QColor &c01, const QColor &c11,
                              float u, float v)
{
    const float w[4] = {(1.0f - u) * (1.0f - v), u * (1.0f - v), (1.0f - u) * v, u * v};
    const QColor cols[4] = {c00, c10, c01, c11};
    std::array<float, 6> ksMix = {0, 0, 0, 0, 0, 0};

    for (int i = 0; i < 4; ++i) {
        if (w[i] <= 1e-5f) continue;
        const auto sp = rgbToSpectrum(srgbToLinear(cols[i].redF()),
                                      srgbToLinear(cols[i].greenF()),
                                      srgbToLinear(cols[i].blueF()));
        for (int b = 0; b < 6; ++b) {
            const float R = std::max(0.005f, std::min(0.999f, sp[b]));
            const float ks = ((1.0f - R) * (1.0f - R)) / (2.0f * R);
            ksMix[b] += w[i] * ks;
        }
    }

    std::array<float, 6> outSpec;
    for (int b = 0; b < 6; ++b) {
        const float ks = ksMix[b];
        outSpec[b] = 1.0f + ks - std::sqrt(std::max(0.0f, ks * ks + 2.0f * ks));
    }
    return spectrumToQColor(outSpec);
}

// ============================================================================
// 2. Interactive Ribbon Brush (Continuous Pattern Deformed Along Stroke Curve)
// ============================================================================
inline QImage buildBuiltinRibbonTile(int style, const QColor &fg)
{
    QImage tile(96, 64, QImage::Format_ARGB32);
    tile.fill(Qt::transparent);
    QPainter p(&tile);
    p.setRenderHint(QPainter::Antialiasing, true);

    if (style == 0) {
        // Metal Chain Link
        p.setPen(QPen(fg.darker(140), 5));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(6, 16, 52, 32), 14, 14);
        p.setPen(QPen(fg.lighter(135), 2.5));
        p.drawRoundedRect(QRectF(6, 16, 52, 32), 14, 14);
        p.setPen(QPen(fg.darker(140), 6));
        p.drawLine(QPointF(44, 32), QPointF(92, 32));
        p.setPen(QPen(fg.lighter(150), 2));
        p.drawLine(QPointF(46, 30), QPointF(90, 30));
    } else if (style == 1) {
        // Dress Lace / Frill
        p.setPen(QPen(fg, 2.5));
        p.setBrush(QColor(fg.red(), fg.green(), fg.blue(), 45));
        QPainterPath sc;
        sc.moveTo(0, 14); sc.lineTo(96, 14);
        sc.quadTo(72, 58, 48, 34);
        sc.quadTo(24, 58, 0, 14);
        p.drawPath(sc);
        p.setBrush(Qt::transparent);
        p.drawEllipse(QPointF(24, 32), 7, 7);
        p.drawEllipse(QPointF(72, 32), 7, 7);
    } else if (style == 2) {
        // Zipper Teeth
        p.setPen(QPen(fg, 2));
        p.drawLine(0, 10, 96, 10);
        p.drawLine(0, 54, 96, 54);
        p.setBrush(fg);
        for (int x = 4; x < 92; x += 16) {
            p.drawRoundedRect(QRectF(x, 12, 9, 22), 2, 2);
            p.drawRoundedRect(QRectF(x + 8, 30, 9, 22), 2, 2);
        }
    } else {
        // Manga Vine / Leaves
        p.setPen(QPen(fg.darker(120), 3));
        p.drawLine(0, 32, 96, 32);
        p.setBrush(fg);
        QPainterPath l1; l1.moveTo(24, 32); l1.quadTo(38, 6, 62, 16); l1.quadTo(44, 34, 24, 32);
        QPainterPath l2; l2.moveTo(56, 32); l2.quadTo(70, 58, 92, 46); l2.quadTo(74, 30, 56, 32);
        p.drawPath(l1); p.drawPath(l2);
    }
    p.end();
    return tile;
}

inline void renderRibbonAlongCurve(QImage &canvas, const std::vector<QPointF> &pts, const QImage &tile, double ribbonHalfW)
{
    if (pts.size() < 2 || tile.isNull()) return;
    // Compute arc-length parameterized polyline
    std::vector<double> arc(pts.size(), 0.0);
    for (size_t i = 1; i < pts.size(); ++i) {
        arc[i] = arc[i - 1] + std::hypot(pts[i].x() - pts[i - 1].x(), pts[i].y() - pts[i - 1].y());
    }
    const double totalLen = arc.back();
    if (totalLen < 2.0) return;

    const double tileAspect = static_cast<double>(tile.width()) / std::max(1, tile.height());
    const double tileWorldLen = std::max(4.0, (ribbonHalfW * 2.0) * tileAspect);
    const int steps = std::max(8, static_cast<int>(totalLen * 1.4));

    auto sampleAt = [&](double s, QPointF &pos, QPointF &normal) {
        auto it = std::lower_bound(arc.begin(), arc.end(), s);
        size_t idx = (it == arc.begin()) ? 0 : static_cast<size_t>(std::distance(arc.begin(), it) - 1);
        idx = std::min(idx, pts.size() - 2);
        const double segL = std::max(1e-5, arc[idx + 1] - arc[idx]);
        const double t = std::max(0.0, std::min(1.0, (s - arc[idx]) / segL));
        pos = pts[idx] * (1.0 - t) + pts[idx + 1] * t;
        QPointF tang = pts[idx + 1] - pts[idx];
        const double tl = std::hypot(tang.x(), tang.y());
        if (tl > 1e-5) tang /= tl; else tang = QPointF(1, 0);
        normal = QPointF(-tang.y(), tang.x());
    };

    const int cw = canvas.width(), ch = canvas.height();
    const int tw = tile.width(), th = tile.height();
    const int vSamples = std::max(8, static_cast<int>(ribbonHalfW * 2.4));

    for (int i = 0; i <= steps; ++i) {
        const double s = (static_cast<double>(i) / steps) * totalLen;
        QPointF pos, nrm;
        sampleAt(s, pos, nrm);
        const double uNorm = std::fmod(s / tileWorldLen, 1.0);
        const int tx = std::max(0, std::min(tw - 1, static_cast<int>(uNorm * tw)));

        for (int j = 0; j < vSamples; ++j) {
            const double vNorm = static_cast<double>(j) / std::max(1, vSamples - 1);
            const int ty = std::max(0, std::min(th - 1, static_cast<int>(vNorm * th)));
            const QRgb px = tile.pixel(tx, ty);
            const int a = qAlpha(px);
            if (a < 10) continue;

            const double off = (vNorm - 0.5) * 2.0 * ribbonHalfW;
            const int gx = static_cast<int>(std::round(pos.x() + nrm.x() * off));
            const int gy = static_cast<int>(std::round(pos.y() + nrm.y() * off));
            if (gx >= 0 && gx < cw && gy >= 0 && gy < ch) {
                // Alpha-over blend
                QRgb *dst = reinterpret_cast<QRgb *>(canvas.scanLine(gy)) + gx;
                if (a >= 250 || qAlpha(*dst) == 0) {
                    *dst = px;
                } else {
                    const float fa = a / 255.0f;
                    const int r = static_cast<int>(qRed(px) * fa + qRed(*dst) * (1.0f - fa));
                    const int g = static_cast<int>(qGreen(px) * fa + qGreen(*dst) * (1.0f - fa));
                    const int b = static_cast<int>(qBlue(px) * fa + qBlue(*dst) * (1.0f - fa));
                    *dst = qRgba(r, g, b, std::min(255, qAlpha(*dst) + a));
                }
            }
        }
    }
}

class RibbonCanvasWidget : public QWidget
{
public:
    QImage bg;
    QImage outLayer;
    QImage tile;
    double halfW = 18.0;
    std::vector<QPointF> curPts;
    bool drawing = false;

    explicit RibbonCanvasWidget(const QImage &canvasBg, const QImage &initTile, QWidget *parent = nullptr)
        : QWidget(parent), bg(canvasBg), tile(initTile) {
        outLayer = QImage(bg.size(), QImage::Format_ARGB32);
        outLayer.fill(Qt::transparent);
        setMinimumSize(620, 440);
        setCursor(Qt::CrossCursor);
    }

    QRectF fitRect() const {
        const double sc = std::min(static_cast<double>(width()) / std::max(1, bg.width()),
                                   static_cast<double>(height()) / std::max(1, bg.height()));
        const double dw = bg.width() * sc, dh = bg.height() * sc;
        return QRectF((width() - dw) * 0.5, (height() - dh) * 0.5, dw, dh);
    }

    QPointF toImg(const QPointF &p) const {
        const QRectF r = fitRect();
        return QPointF(((p.x() - r.left()) / std::max(1.0, r.width())) * bg.width(),
                       ((p.y() - r.top()) / std::max(1.0, r.height())) * bg.height());
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor(34, 37, 44));
        const QRectF dst = fitRect();
        p.fillRect(dst, Qt::white);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.setOpacity(0.55); p.drawImage(dst, bg); p.setOpacity(1.0);
        p.drawImage(dst, outLayer);
        if (drawing && curPts.size() >= 2) {
            p.setPen(QPen(QColor(68, 152, 255), 2, Qt::DashLine));
            const double sx = dst.width() / std::max(1, bg.width());
            const double sy = dst.height() / std::max(1, bg.height());
            for (size_t i = 1; i < curPts.size(); ++i) {
                p.drawLine(QPointF(dst.left() + curPts[i - 1].x() * sx, dst.top() + curPts[i - 1].y() * sy),
                           QPointF(dst.left() + curPts[i].x() * sx, dst.top() + curPts[i].y() * sy));
            }
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton) return;
        drawing = true; curPts.clear(); curPts.push_back(toImg(e->localPos())); update();
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (!drawing || !(e->buttons() & Qt::LeftButton)) return;
        const QPointF pt = toImg(e->localPos());
        if (curPts.empty() || std::hypot(pt.x() - curPts.back().x(), pt.y() - curPts.back().y()) >= 4.0) {
            curPts.push_back(pt); update();
        }
    }
    void mouseReleaseEvent(QMouseEvent *) override {
        if (drawing && curPts.size() >= 2) {
            renderRibbonAlongCurve(outLayer, curPts, tile, halfW);
        }
        drawing = false; curPts.clear(); update();
    }
};

inline void openRibbonBrushDialog(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image() || !vm->image()->projection()) return;
    QColor fg(45, 52, 68);
    if (vm->canvasResourceProvider()) fg = vm->canvasResourceProvider()->fgColor().toQColor();

    QImage bg = vm->image()->projection()->convertToQImage(nullptr, vm->image()->bounds());
    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Pincel de Cinta (Ribbon Brush) — Marina Studio"));
    dlg.resize(780, 580);
    auto *lay = new QVBoxLayout(&dlg);

    auto *bar = new QHBoxLayout();
    auto *cbStyle = new QComboBox(&dlg);
    cbStyle->addItems({QStringLiteral("Cadena Metálica"), QStringLiteral("Encaje / Volante"), QStringLiteral("Cremallera"), QStringLiteral("Enredadera / Hojas")});
    auto *spW = new QSpinBox(&dlg); spW->setRange(6, 120); spW->setValue(22); spW->setPrefix(QStringLiteral("Ancho: "));
    auto *bCustom = new QPushButton(QStringLiteral("Cargar PNG..."), &dlg);
    auto *bClear  = new QPushButton(QStringLiteral("Limpiar"), &dlg);
    auto *bApply  = new QPushButton(QStringLiteral("✓ Aplicar al Lienzo"), &dlg);
    bApply->setStyleSheet(QStringLiteral("background:#3a608a; color:#fff; font-weight:600; padding:4px 10px;"));
    bar->addWidget(cbStyle, 1); bar->addWidget(spW); bar->addWidget(bCustom); bar->addWidget(bClear); bar->addWidget(bApply);
    lay->addLayout(bar);

    auto *rc = new RibbonCanvasWidget(bg, buildBuiltinRibbonTile(0, fg), &dlg);
    lay->addWidget(rc, 1);

    QObject::connect(cbStyle, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [rc, fg](int idx) {
        rc->tile = buildBuiltinRibbonTile(idx, fg);
    });
    QObject::connect(spW, QOverload<int>::of(&QSpinBox::valueChanged), &dlg, [rc](int v) { rc->halfW = v; });
    QObject::connect(bCustom, &QPushButton::clicked, &dlg, [&dlg, rc]() {
        const QString p = QFileDialog::getOpenFileName(&dlg, QStringLiteral("Textura de Cinta PNG"), QStandardPaths::writableLocation(QStandardPaths::PicturesLocation), QStringLiteral("PNG (*.png)"));
        if (!p.isEmpty()) { QImage t(p); if (!t.isNull()) rc->tile = t; }
    });
    QObject::connect(bClear, &QPushButton::clicked, &dlg, [rc]() { rc->outLayer.fill(Qt::transparent); rc->update(); });
    QObject::connect(bApply, &QPushButton::clicked, &dlg, [&]() {
        MarinaComicStudio::addQImageAsNewLayer(vm, rc->outLayer, QStringLiteral("Pincel Cinta (Ribbon)"));
        dlg.accept();
    });
    dlg.exec();
}

// ============================================================================
// 3. Smart Close & Fill Lasso + Paint Unfilled Gaps + Watercolor Edge
// ============================================================================
inline void applyPaintUnfilledMicroGaps(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image() || !vm->activeNode() || !vm->activeNode()->paintDevice()) return;
    KisImageSP img = vm->image();
    const QRect rc = img->bounds();
    QImage q = vm->activeNode()->paintDevice()->convertToQImage(nullptr, rc.x(), rc.y(), rc.width(), rc.height());
    const int w = q.width(), h = q.height();
    QImage out = q;
    int filled = 0;

    // Detect small transparent/white micro-gaps surrounded by colored pixels (radius 3) and fill with dominant neighbor
    for (int y = 3; y < h - 3; ++y) {
        for (int x = 3; x < w - 3; ++x) {
            const QRgb px = q.pixel(x, y);
            if (qAlpha(px) > 120 && !(qRed(px) > 245 && qGreen(px) > 245 && qBlue(px) > 245)) continue;
            int rSum = 0, gSum = 0, bSum = 0, cnt = 0;
            for (int dy = -2; dy <= 2; ++dy) {
                for (int dx = -2; dx <= 2; ++dx) {
                    if (dx == 0 && dy == 0) continue;
                    const QRgb np = q.pixel(x + dx, y + dy);
                    if (qAlpha(np) > 180 && qGray(np) > 45 && qGray(np) < 245) {
                        rSum += qRed(np); gSum += qGreen(np); bSum += qBlue(np); ++cnt;
                    }
                }
            }
            if (cnt >= 10) {
                out.setPixel(x, y, qRgba(rSum / cnt, gSum / cnt, bSum / cnt, 255));
                ++filled;
            }
        }
    }
    if (filled > 0) {
        vm->activeNode()->paintDevice()->convertFromQImage(out, nullptr, rc.x(), rc.y());
        vm->activeNode()->setDirty(rc);
        img->refreshGraphAsync();
    }
    QMessageBox::information(win, QStringLiteral("Rellenar Micro-Huecos — Marina Studio"),
                             QStringLiteral("Micro-huecos sin pintar detectados y rellenados: %1 píxeles.").arg(filled));
}

inline void applyWatercolorEdgeEffect(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image() || !vm->activeNode() || !vm->activeNode()->paintDevice()) return;
    KisImageSP img = vm->image();
    const QRect rc = img->bounds();
    QImage src = vm->activeNode()->paintDevice()->convertToQImage(nullptr, rc.x(), rc.y(), rc.width(), rc.height());
    const int w = src.width(), h = src.height();
    QImage edge(w, h, QImage::Format_ARGB32);
    edge.fill(Qt::transparent);

    const int rad = std::max(2, std::min(7, w / 300));
    for (int y = rad; y < h - rad; ++y) {
        QRgb *dRow = reinterpret_cast<QRgb *>(edge.scanLine(y));
        for (int x = rad; x < w - rad; ++x) {
            const QRgb c = src.pixel(x, y);
            const int a = qAlpha(c);
            if (a < 40) continue;
            // Detect inner boundary where pigment pools in real watercolor
            bool nearEdge = (qAlpha(src.pixel(x - rad, y)) < 40 || qAlpha(src.pixel(x + rad, y)) < 40 ||
                             qAlpha(src.pixel(x, y - rad)) < 40 || qAlpha(src.pixel(x, y + rad)) < 40);
            if (nearEdge) {
                dRow[x] = qRgba(static_cast<int>(qRed(c) * 0.62),
                                static_cast<int>(qGreen(c) * 0.60),
                                static_cast<int>(qBlue(c) * 0.68),
                                std::min(220, a));
            }
        }
    }
    MarinaComicStudio::addQImageAsNewLayer(vm, edge, QStringLiteral("Borde Acuarela (En Vivo)"), 195);
    if (KisNodeSP active = vm->activeNode()) active->setCompositeOpId(COMPOSITE_MULT);
    Q_UNUSED(win);
}

inline void openCloseAndFillLassoDialog(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image() || !vm->image()->projection()) return;
    QColor fillCol(85, 162, 238);
    if (vm->canvasResourceProvider()) fillCol = vm->canvasResourceProvider()->fgColor().toQColor();

    KisImageSP img = vm->image();
    const QImage lineRef = img->projection()->convertToQImage(nullptr, img->bounds());
    const double sc = std::min(1.0, 960.0 / std::max(lineRef.width(), lineRef.height()));
    const int sw = std::max(16, static_cast<int>(lineRef.width() * sc));
    const int sh = std::max(16, static_cast<int>(lineRef.height() * sc));
    QImage smallRef = lineRef.scaled(sw, sh, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

    class LassoFillWidget : public QWidget {
    public:
        QImage ref, filled;
        QColor color;
        QPolygonF lasso;
        bool dragging = false;
        LassoFillWidget(const QImage &r, const QColor &c, QWidget *p) : QWidget(p), ref(r), color(c) {
            filled = QImage(r.size(), QImage::Format_ARGB32); filled.fill(Qt::transparent);
            setMinimumSize(580, 440); setCursor(Qt::CrossCursor);
        }
        QRectF fit() const {
            const double s = std::min(static_cast<double>(width()) / ref.width(), static_cast<double>(height()) / ref.height());
            return QRectF((width() - ref.width() * s) * 0.5, (height() - ref.height() * s) * 0.5, ref.width() * s, ref.height() * s);
        }
        QPointF toImg(const QPointF &pt) const {
            const QRectF r = fit();
            return QPointF(((pt.x() - r.left()) / std::max(1.0, r.width())) * ref.width(),
                           ((pt.y() - r.top()) / std::max(1.0, r.height())) * ref.height());
        }
        void executeCloseAndFill() {
            if (lasso.size() < 3) return;
            const int w = ref.width(), h = ref.height();
            QImage mask(w, h, QImage::Format_Grayscale8);
            mask.fill(0);
            QPainter mp(&mask); mp.setBrush(Qt::white); mp.setPen(Qt::NoPen); mp.drawPolygon(lasso); mp.end();

            // Exterior flood from lasso boundary inward -> anything NOT reachable from lasso border without crossing dark ink is enclosed!
            std::vector<uint8_t> isInk(static_cast<size_t>(w) * h, 0);
            std::vector<uint8_t> outside(static_cast<size_t>(w) * h, 0);
            std::queue<int> q;
            for (int y = 0; y < h; ++y) {
                for (int x = 0; x < w; ++x) {
                    const size_t idx = static_cast<size_t>(y) * w + x;
                    const QRgb p = ref.pixel(x, y);
                    isInk[idx] = (qAlpha(p) > 85 && qGray(p) < 150) ? 1 : 0;
                    if (qGray(mask.pixel(x, y)) == 0) {
                        outside[idx] = 1;
                    } else if (x == 0 || y == 0 || x == w - 1 || y == h - 1 ||
                               qGray(mask.pixel(x - 1, y)) == 0 || qGray(mask.pixel(x + 1, y)) == 0 ||
                               qGray(mask.pixel(x, y - 1)) == 0 || qGray(mask.pixel(x, y + 1)) == 0) {
                        if (!isInk[idx]) { outside[idx] = 1; q.push(static_cast<int>(idx)); }
                    }
                }
            }
            const int dx[4] = {1, -1, 0, 0}, dy[4] = {0, 0, 1, -1};
            while (!q.empty()) {
                int c = q.front(); q.pop();
                int cx = c % w, cy = c / w;
                for (int d = 0; d < 4; ++d) {
                    int nx = cx + dx[d], ny = cy + dy[d];
                    if (nx < 0 || nx >= w || ny < 0 || ny >= h) continue;
                    size_t ni = static_cast<size_t>(ny) * w + nx;
                    if (!outside[ni] && !isInk[ni]) { outside[ni] = 1; q.push(static_cast<int>(ni)); }
                }
            }
            const QRgb fc = qRgba(color.red(), color.green(), color.blue(), 255);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    if (!outside[static_cast<size_t>(y) * w + x] && !isInk[static_cast<size_t>(y) * w + x])
                        filled.setPixel(x, y, fc);
            update();
        }
    protected:
        void paintEvent(QPaintEvent *) override {
            QPainter p(this); p.fillRect(rect(), QColor(34, 37, 44));
            const QRectF r = fit(); p.fillRect(r, Qt::white);
            p.drawImage(r, filled); p.drawImage(r, ref);
            if (dragging && lasso.size() >= 2) {
                p.setPen(QPen(QColor(56, 152, 255), 2, Qt::DashLine));
                QPolygonF scr;
                const double sx = r.width() / ref.width(), sy = r.height() / ref.height();
                for (const QPointF &pt : lasso) scr << QPointF(r.left() + pt.x() * sx, r.top() + pt.y() * sy);
                p.drawPolyline(scr);
            }
        }
        void mousePressEvent(QMouseEvent *e) override { if (e->button() == Qt::LeftButton) { dragging = true; lasso.clear(); lasso << toImg(e->localPos()); update(); } }
        void mouseMoveEvent(QMouseEvent *e) override  { if (dragging) { lasso << toImg(e->localPos()); update(); } }
        void mouseReleaseEvent(QMouseEvent *) override { if (dragging) { dragging = false; executeCloseAndFill(); lasso.clear(); update(); } }
    };

    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Close & Fill (Lazo Inteligente Anti-Desbordamiento) — Marina Studio"));
    dlg.resize(680, 560);
    auto *lay = new QVBoxLayout(&dlg);
    lay->addWidget(new QLabel(QStringLiteral("Rodea con el lazo cualquier zona cerrada de tu Lineart para rellenarla sin salirte de las líneas:"), &dlg));
    auto *lw = new LassoFillWidget(smallRef, fillCol, &dlg);
    lay->addWidget(lw, 1);
    auto *btnOk = new QPushButton(QStringLiteral("✓ Aplicar Relleno como Capa"), &dlg);
    btnOk->setStyleSheet(QStringLiteral("background:#3a608a; color:#fff; font-weight:600; padding:6px;"));
    QObject::connect(btnOk, &QPushButton::clicked, &dlg, [&]() {
        QImage hi = lw->filled.scaled(img->width(), img->height(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        MarinaComicStudio::addQImageAsNewLayer(vm, hi, QStringLiteral("Relleno Close & Fill"));
        dlg.accept();
    });
    lay->addWidget(btnOk);
    dlg.exec();
}

} // namespace MarinaDrawPro

#endif // MARINASTUDIO_DRAW_PRO_H
