/*
 * Marina Studio — Vector Lineart Studio (Clip Studio Paint-style Vector Layers)
 * Real vector stroke engine with:
 *   - Smooth variable-width vector strokes
 *   - Exact segment-segment Intersection Eraser (deletes overhangs cleanly up to crossings)
 *   - Local Stroke Width Editor (thicken / thin segments)
 *   - 1-click high-res render onto a Marina Studio canvas layer
 */

#ifndef MARINASTUDIO_VECTOR_LINEART_H
#define MARINASTUDIO_VECTOR_LINEART_H

#include <algorithm>
#include <cmath>
#include <vector>

#include <QColor>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QHBoxLayout>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTabletEvent>
#include <QVBoxLayout>
#include <QWidget>

#include "KisDocument.h"
#include "KisMainWindow.h"
#include "KisViewManager.h"
#include "MarinaComicAndLayerPro.h"
#include "canvas/kis_canvas2.h"
#include "kis_coordinates_converter.h"

namespace MarinaVectorLineart
{

struct StrokeNode {
    QPointF pos;
    double width = 3.0;
};

struct VectorStroke {
    std::vector<StrokeNode> pts;
};

enum class ToolMode { Draw, EraseToIntersection, EraseWhole, EraseTouched, Pinch, Connect, Thicken, Thin };

inline double distPointToSegment(const QPointF &p, const QPointF &a, const QPointF &b)
{
    const QPointF ab = b - a;
    const double len2 = ab.x() * ab.x() + ab.y() * ab.y();
    if (len2 < 1e-6) {
        return std::hypot(p.x() - a.x(), p.y() - a.y());
    }
    const double t = std::max(0.0, std::min(1.0, ((p.x() - a.x()) * ab.x() + (p.y() - a.y()) * ab.y()) / len2));
    const QPointF proj = a + ab * t;
    return std::hypot(p.x() - proj.x(), p.y() - proj.y());
}

inline bool segmentIntersect(const QPointF &a1, const QPointF &a2, const QPointF &b1, const QPointF &b2, double &tOut, QPointF &ptOut)
{
    const double dx1 = a2.x() - a1.x(), dy1 = a2.y() - a1.y();
    const double dx2 = b2.x() - b1.x(), dy2 = b2.y() - b1.y();
    const double denom = dx1 * dy2 - dy1 * dx2;
    if (std::abs(denom) < 1e-6) {
        return false;
    }
    const double t = ((b1.x() - a1.x()) * dy2 - (b1.y() - a1.y()) * dx2) / denom;
    const double u = ((b1.x() - a1.x()) * dy1 - (b1.y() - a1.y()) * dx1) / denom;
    if (t >= 0.0 && t <= 1.0 && u >= 0.0 && u <= 1.0) {
        tOut = t;
        ptOut = QPointF(a1.x() + t * dx1, a1.y() + t * dy1);
        return true;
    }
    return false;
}

class VectorLineartCanvas : public QWidget
{
public:
    explicit VectorLineartCanvas(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setMinimumSize(680, 440);
        setMouseTracking(true);
    }

    void setMode(ToolMode m) { m_mode = m; }
    void setBaseWidth(double w) { m_baseWidth = w; }
    void setBackgroundCanvas(const QImage &bg) { m_bgCanvas = bg; update(); }
    void setStabilizer(double s) { m_stabilizer = std::max(0.0, std::min(0.85, s)); }
    void clearAll() { m_strokes.clear(); update(); }
    void undoLast() { if (!m_strokes.empty()) { m_strokes.pop_back(); update(); } }

    QImage renderHighRes(int targetW, int targetH) const
    {
        QImage out(targetW, targetH, QImage::Format_ARGB32);
        out.fill(Qt::transparent);
        QPainter p(&out);
        p.setRenderHint(QPainter::Antialiasing, true);

        const double sx = static_cast<double>(targetW) / std::max(1, width());
        const double sy = static_cast<double>(targetH) / std::max(1, height());
        const double sw = (sx + sy) * 0.5;

        for (const auto &st : m_strokes) {
            for (size_t i = 1; i < st.pts.size(); ++i) {
                const QPointF p0(st.pts[i - 1].pos.x() * sx, st.pts[i - 1].pos.y() * sy);
                const QPointF p1(st.pts[i].pos.x() * sx, st.pts[i].pos.y() * sy);
                const double w = std::max(1.0, ((st.pts[i - 1].width + st.pts[i].width) * 0.5) * sw);
                p.setPen(QPen(Qt::black, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.drawLine(p0, p1);
            }
        }
        p.end();
        return out;
    }

    QString exportToSvg(int targetW, int targetH) const
    {
        const double sx = static_cast<double>(targetW) / std::max(1, width());
        const double sy = static_cast<double>(targetH) / std::max(1, height());
        const double sw = (sx + sy) * 0.5;

        QString svg = QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%1\" height=\"%2\" viewBox=\"0 0 %1 %2\">")
                          .arg(targetW).arg(targetH);
        for (const auto &st : m_strokes) {
            if (st.pts.size() < 2) continue;
            double avgW = 0.0;
            for (const auto &n : st.pts) avgW += n.width;
            avgW = std::max(1.0, (avgW / st.pts.size()) * sw);

            QString d = QStringLiteral("M %1 %2").arg(st.pts[0].pos.x() * sx, 0, 'f', 1).arg(st.pts[0].pos.y() * sy, 0, 'f', 1);
            for (size_t i = 1; i < st.pts.size(); ++i) {
                d += QStringLiteral(" L %1 %2").arg(st.pts[i].pos.x() * sx, 0, 'f', 1).arg(st.pts[i].pos.y() * sy, 0, 'f', 1);
            }
            svg += QStringLiteral("<path d=\"%1\" fill=\"none\" stroke=\"#000000\" stroke-width=\"%2\" stroke-linecap=\"round\" stroke-linejoin=\"round\"/>")
                       .arg(d).arg(avgW, 0, 'f', 2);
        }
        svg += QStringLiteral("</svg>");
        return svg;
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), QColor(246, 246, 248));
        if (!m_bgCanvas.isNull()) {
            p.setOpacity(0.42);
            p.drawImage(rect(), m_bgCanvas);
            p.setOpacity(1.0);
        }
        p.setRenderHint(QPainter::Antialiasing, true);

        auto drawStroke = [&](const VectorStroke &st) {
            for (size_t i = 1; i < st.pts.size(); ++i) {
                const double w = (st.pts[i - 1].width + st.pts[i].width) * 0.5;
                p.setPen(QPen(Qt::black, std::max(1.0, w), Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.drawLine(st.pts[i - 1].pos, st.pts[i].pos);
            }
        };

        for (const auto &st : m_strokes) {
            drawStroke(st);
        }
        if (m_drawing) {
            drawStroke(m_current);
        }
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton) return;
        const QPointF pt = e->localPos();
        m_lastPt = pt;
        if (m_mode == ToolMode::Draw) {
            m_drawing = true;
            m_current.pts.clear();
            m_current.pts.push_back({pt, m_baseWidth * 0.65});
            update();
        } else if (m_mode == ToolMode::EraseToIntersection) {
            eraseSegmentUpToIntersections(pt);
        } else if (m_mode == ToolMode::Pinch) {
            m_pinching = true;
        } else if (m_mode == ToolMode::Connect) {
            connectNearbyEndpoints(pt);
        } else {
            adjustWidthNear(pt, m_mode == ToolMode::Thicken ? +0.8 : -0.8);
        }
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (!(e->buttons() & Qt::LeftButton)) return;
        const QPointF rawPt = e->localPos();
        const QPointF delta = rawPt - m_lastPt;
        m_lastPt = rawPt;

        if (m_mode == ToolMode::Draw && m_drawing) {
            QPointF pt = rawPt;
            if (!m_current.pts.empty() && m_stabilizer > 0.01) {
                const QPointF &prev = m_current.pts.back().pos;
                pt = prev * m_stabilizer + rawPt * (1.0 - m_stabilizer);
            }
            const double dist = m_current.pts.empty() ? 10.0 : std::hypot(pt.x() - m_current.pts.back().pos.x(), pt.y() - m_current.pts.back().pos.y());
            if (dist >= 2.5) {
                // Subtle tapered manga ink feel based on speed
                const double speedFactor = std::max(0.55, std::min(1.15, 1.15 - dist * 0.02));
                m_current.pts.push_back({pt, m_baseWidth * speedFactor});
                update();
            }
        } else if (m_mode == ToolMode::EraseToIntersection) {
            eraseSegmentUpToIntersections(rawPt);
        } else if (m_mode == ToolMode::Pinch && m_pinching) {
            pinchStrokesNear(rawPt, delta);
        } else if (m_mode == ToolMode::Thicken || m_mode == ToolMode::Thin) {
            adjustWidthNear(rawPt, m_mode == ToolMode::Thicken ? +0.6 : -0.6);
        }
    }

    void mouseReleaseEvent(QMouseEvent *) override
    {
        if (m_drawing && m_current.pts.size() >= 2) {
            m_current.pts.back().width *= 0.65; // Clean tapered end
            m_strokes.push_back(m_current);
        }
        m_drawing = false;
        m_pinching = false;
        m_current.pts.clear();
        update();
    }

private:
    void pinchStrokesNear(const QPointF &center, const QPointF &delta)
    {
        const double radius = 52.0;
        bool changed = false;
        for (auto &st : m_strokes) {
            for (auto &node : st.pts) {
                const double d = std::hypot(node.pos.x() - center.x(), node.pos.y() - center.y());
                if (d < radius) {
                    const double t = 1.0 - (d / radius);
                    const double weight = t * t * (3.0 - 2.0 * t); // Smoothstep Gaussian-like falloff
                    node.pos += delta * weight;
                    changed = true;
                }
            }
        }
        if (changed) update();
    }

    void connectNearbyEndpoints(const QPointF &pt)
    {
        // Find two closest stroke endpoints within 36px of click and weld them cleanly
        int s1 = -1, s2 = -1;
        bool end1 = true, end2 = false;
        double best1 = 36.0, best2 = 36.0;
        for (int s = 0; s < static_cast<int>(m_strokes.size()); ++s) {
            if (m_strokes[s].pts.size() < 2) continue;
            const double dStart = std::hypot(m_strokes[s].pts.front().pos.x() - pt.x(), m_strokes[s].pts.front().pos.y() - pt.y());
            const double dEnd   = std::hypot(m_strokes[s].pts.back().pos.x() - pt.x(),  m_strokes[s].pts.back().pos.y() - pt.y());
            if (dStart < best1) { best2 = best1; s2 = s1; end2 = end1; best1 = dStart; s1 = s; end1 = false; }
            else if (dStart < best2 && s != s1) { best2 = dStart; s2 = s; end2 = false; }
            if (dEnd < best1) { best2 = best1; s2 = s1; end2 = end1; best1 = dEnd; s1 = s; end1 = true; }
            else if (dEnd < best2 && s != s1) { best2 = dEnd; s2 = s; end2 = true; }
        }
        if (s1 >= 0 && s2 >= 0 && s1 != s2) {
            VectorStroke a = m_strokes[s1];
            VectorStroke b = m_strokes[s2];
            if (!end1) std::reverse(a.pts.begin(), a.pts.end());
            if (end2)  std::reverse(b.pts.begin(), b.pts.end());
            a.pts.insert(a.pts.end(), b.pts.begin(), b.pts.end());
            m_strokes[s1] = std::move(a);
            m_strokes.erase(m_strokes.begin() + s2);
            update();
        }
    }
    void adjustWidthNear(const QPointF &pt, double delta)
    {
        bool changed = false;
        for (auto &st : m_strokes) {
            for (auto &node : st.pts) {
                if (std::hypot(node.pos.x() - pt.x(), node.pos.y() - pt.y()) < 22.0) {
                    node.width = std::max(0.8, std::min(28.0, node.width + delta));
                    changed = true;
                }
            }
        }
        if (changed) update();
    }

    void eraseSegmentUpToIntersections(const QPointF &clickPt)
    {
        // 1. Find closest stroke and segment index under clickPt
        int hitStroke = -1;
        int hitSeg = -1;
        double bestDist = 12.0;

        for (int s = 0; s < static_cast<int>(m_strokes.size()); ++s) {
            const auto &pts = m_strokes[s].pts;
            for (int i = 0; i + 1 < static_cast<int>(pts.size()); ++i) {
                const double d = distPointToSegment(clickPt, pts[i].pos, pts[i + 1].pos);
                if (d < bestDist) {
                    bestDist = d;
                    hitStroke = s;
                    hitSeg = i;
                }
            }
        }
        if (hitStroke < 0) return;

        // 2. Find all intersection parameters along hitStroke against all OTHER strokes
        const auto &pts = m_strokes[hitStroke].pts;
        struct Crossing { double param; QPointF pt; };
        std::vector<Crossing> crossings;

        for (int i = 0; i + 1 < static_cast<int>(pts.size()); ++i) {
            for (int other = 0; other < static_cast<int>(m_strokes.size()); ++other) {
                if (other == hitStroke) continue;
                const auto &opts = m_strokes[other].pts;
                for (int j = 0; j + 1 < static_cast<int>(opts.size()); ++j) {
                    double t = 0.0;
                    QPointF ipt;
                    if (segmentIntersect(pts[i].pos, pts[i + 1].pos, opts[j].pos, opts[j + 1].pos, t, ipt)) {
                        crossings.push_back({static_cast<double>(i) + t, ipt});
                    }
                }
            }
        }

        // No intersections -> remove entire stroke
        if (crossings.empty()) {
            m_strokes.erase(m_strokes.begin() + hitStroke);
            update();
            return;
        }

        // 3. Find closest crossing before and after hitSeg
        const double hitParam = static_cast<double>(hitSeg) + 0.5;
        double prevParam = -1.0;
        QPointF prevPt;
        double nextParam = 1e9;
        QPointF nextPt;

        for (const auto &c : crossings) {
            if (c.param <= hitParam && c.param > prevParam) {
                prevParam = c.param;
                prevPt = c.pt;
            }
            if (c.param >= hitParam && c.param < nextParam) {
                nextParam = c.param;
                nextPt = c.pt;
            }
        }

        std::vector<VectorStroke> replacements;
        // Keep portion before prevParam
        if (prevParam > 0.0) {
            VectorStroke left;
            const int endIdx = static_cast<int>(std::floor(prevParam));
            for (int i = 0; i <= endIdx && i < static_cast<int>(pts.size()); ++i) {
                left.pts.push_back(pts[i]);
            }
            left.pts.push_back({prevPt, pts[std::min(endIdx, static_cast<int>(pts.size()) - 1)].width});
            if (left.pts.size() >= 2) replacements.push_back(std::move(left));
        }
        // Keep portion after nextParam
        if (nextParam < 1e8) {
            VectorStroke right;
            const int startIdx = static_cast<int>(std::floor(nextParam)) + 1;
            right.pts.push_back({nextPt, pts[std::min(startIdx, static_cast<int>(pts.size()) - 1)].width});
            for (int i = startIdx; i < static_cast<int>(pts.size()); ++i) {
                right.pts.push_back(pts[i]);
            }
            if (right.pts.size() >= 2) replacements.push_back(std::move(right));
        }

        m_strokes.erase(m_strokes.begin() + hitStroke);
        for (auto &rep : replacements) {
            m_strokes.push_back(std::move(rep));
        }
        update();
    }

    std::vector<VectorStroke> m_strokes;
    VectorStroke m_current;
    QImage m_bgCanvas;
    QPointF m_lastPt;
    bool m_drawing = false;
    bool m_pinching = false;
    ToolMode m_mode = ToolMode::Draw;
    double m_baseWidth = 3.5;
    double m_stabilizer = 0.45;
};

inline void openVectorLineartDialog(KisMainWindow *win, KisViewManager *vm)
{
    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Vector Lineart Pro (Intersección + Pellizcar + Conectar) — Marina Studio"));
    dlg.resize(900, 620);

    auto *lay = new QVBoxLayout(&dlg);
    auto *bar = new QHBoxLayout();

    auto *bDraw    = new QPushButton(QStringLiteral("Pluma Vector"), &dlg);
    auto *bErase   = new QPushButton(QStringLiteral("Borrador Intersección"), &dlg);
    auto *bPinch   = new QPushButton(QStringLiteral("Pellizcar (Pinch)"), &dlg);
    auto *bConnect = new QPushButton(QStringLiteral("Conectar"), &dlg);
    auto *bThick   = new QPushButton(QStringLiteral("+ Grosor"), &dlg);
    auto *bThin    = new QPushButton(QStringLiteral("- Grosor"), &dlg);
    for (QPushButton *b : {bDraw, bErase, bPinch, bConnect, bThick, bThin}) {
        b->setCheckable(true);
    }
    bDraw->setChecked(true);

    auto *spinW = new QSpinBox(&dlg);
    spinW->setRange(1, 24);
    spinW->setValue(4);
    spinW->setSuffix(QStringLiteral(" px"));

    auto *bUndo  = new QPushButton(QStringLiteral("Deshacer"), &dlg);
    auto *bClear = new QPushButton(QStringLiteral("Limpiar"), &dlg);
    auto *bBakeVec = new QPushButton(QStringLiteral("Volcar Capa Vector (SVG)"), &dlg);
    auto *bBake    = new QPushButton(QStringLiteral("Volcar Raster"), &dlg);
    bBakeVec->setStyleSheet(QStringLiteral("background-color: #3a608a; color: #fff; font-weight: 600;"));

    bar->addWidget(bDraw);
    bar->addWidget(bErase);
    bar->addWidget(bPinch);
    bar->addWidget(bConnect);
    bar->addWidget(bThick);
    bar->addWidget(bThin);
    bar->addWidget(spinW);
    bar->addStretch(1);
    bar->addWidget(bUndo);
    bar->addWidget(bClear);
    bar->addWidget(bBakeVec);
    bar->addWidget(bBake);
    lay->addLayout(bar);

    auto *canvas = new VectorLineartCanvas(&dlg);
    // Load active canvas projection as semi-transparent tracing background!
    if (vm && vm->image() && vm->image()->projection()) {
        canvas->setBackgroundCanvas(vm->image()->projection()->convertToQImage(nullptr, vm->image()->bounds()));
    }
    lay->addWidget(canvas, 1);

    auto selectMode = [bDraw, bErase, bPinch, bConnect, bThick, bThin, canvas](QPushButton *active, ToolMode m) {
        for (QPushButton *b : {bDraw, bErase, bPinch, bConnect, bThick, bThin}) b->setChecked(b == active);
        canvas->setMode(m);
    };

    QObject::connect(bDraw,    &QPushButton::clicked, &dlg, [&]() { selectMode(bDraw,    ToolMode::Draw); });
    QObject::connect(bErase,   &QPushButton::clicked, &dlg, [&]() { selectMode(bErase,   ToolMode::EraseToIntersection); });
    QObject::connect(bPinch,   &QPushButton::clicked, &dlg, [&]() { selectMode(bPinch,   ToolMode::Pinch); });
    QObject::connect(bConnect, &QPushButton::clicked, &dlg, [&]() { selectMode(bConnect, ToolMode::Connect); });
    QObject::connect(bThick,   &QPushButton::clicked, &dlg, [&]() { selectMode(bThick,   ToolMode::Thicken); });
    QObject::connect(bThin,    &QPushButton::clicked, &dlg, [&]() { selectMode(bThin,    ToolMode::Thin); });
    QObject::connect(spinW, QOverload<int>::of(&QSpinBox::valueChanged), &dlg, [canvas](int v) { canvas->setBaseWidth(v); });
    QObject::connect(bUndo,  &QPushButton::clicked, &dlg, [canvas]() { canvas->undoLast(); });
    QObject::connect(bClear, &QPushButton::clicked, &dlg, [canvas]() { canvas->clearAll(); });
    QObject::connect(bBakeVec, &QPushButton::clicked, &dlg, [&]() {
        if (vm && vm->image()) {
            const QString svg = canvas->exportToSvg(vm->image()->width(), vm->image()->height());
            if (!MarinaComicStudio::addSvgAsVectorLayer(vm, svg, QStringLiteral("Vector Lineart (Editable)"))) {
                QImage res = canvas->renderHighRes(vm->image()->width(), vm->image()->height());
                MarinaComicStudio::addQImageAsNewLayer(vm, res, QStringLiteral("Vector Lineart"));
            }
            dlg.accept();
        }
    });
    QObject::connect(bBake,  &QPushButton::clicked, &dlg, [&]() {
        if (vm && vm->image()) {
            QImage res = canvas->renderHighRes(vm->image()->width(), vm->image()->height());
            MarinaComicStudio::addQImageAsNewLayer(vm, res, QStringLiteral("Vector Lineart"));
            dlg.accept();
        }
    });

    dlg.exec();
}

// ============================================================================
// Direct On-Canvas Transparent Vector Inking Overlay (Real Tablet Pressure +
// Intersection Eraser + Pinch + Connect directly over the main canvas viewport!)
// ============================================================================
class DirectCanvasVectorOverlay : public QWidget
{
public:
    KisViewManager *vm = nullptr;
    std::vector<VectorStroke> strokes;
    VectorStroke current;
    QPointF lastPt;
    bool drawing = false;
    bool pinching = false;
    ToolMode mode = ToolMode::Draw;
    int brushStyle = 0; // 0=G-Pen, 1=Lápiz, 2=Caligráfica, 3=Punteado, 4=Acuarela
    double baseWidth = 4.0;
    double stabilizer = 0.42;

    QString persistencePath() const {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/marina_vectors");
        QDir().mkpath(dir);
        QString key = QStringLiteral("untitled");
        if (vm && vm->document() && !vm->document()->path().isEmpty()) {
            key = QString::fromLatin1(QCryptographicHash::hash(vm->document()->path().toUtf8(), QCryptographicHash::Md5).toHex());
        } else if (vm && vm->image()) {
            key = QStringLiteral("canvas_%1x%2").arg(vm->image()->width()).arg(vm->image()->height());
        }
        return dir + QLatin1Char('/') + key + QStringLiteral(".json");
    }

    void savePersistentStrokes() const {
        const KisCoordinatesConverter *conv = (vm && vm->canvasBase()) ? vm->canvasBase()->coordinatesConverter() : nullptr;
        const double zoom = conv ? std::max(0.1, conv->effectiveZoom()) : 1.0;
        QJsonArray arr;
        for (const auto &st : strokes) {
            QJsonArray ptsArr;
            for (const auto &n : st.pts) {
                const QPointF ip = conv ? conv->widgetToImage(n.pos) : n.pos;
                QJsonObject po;
                po.insert(QStringLiteral("x"), ip.x());
                po.insert(QStringLiteral("y"), ip.y());
                po.insert(QStringLiteral("w"), n.width / zoom);
                ptsArr.append(po);
            }
            arr.append(ptsArr);
        }
        QJsonObject root;
        root.insert(QStringLiteral("style"), brushStyle);
        root.insert(QStringLiteral("strokes"), arr);
        QFile f(persistencePath());
        if (f.open(QIODevice::WriteOnly)) f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    }

    void loadPersistentStrokes() {
        QFile f(persistencePath());
        if (!f.open(QIODevice::ReadOnly)) return;
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        brushStyle = root.value(QStringLiteral("style")).toInt(0);
        const KisCoordinatesConverter *conv = (vm && vm->canvasBase()) ? vm->canvasBase()->coordinatesConverter() : nullptr;
        const double zoom = conv ? std::max(0.1, conv->effectiveZoom()) : 1.0;
        strokes.clear();
        for (const QJsonValue &sv : root.value(QStringLiteral("strokes")).toArray()) {
            VectorStroke st;
            for (const QJsonValue &pv : sv.toArray()) {
                const QJsonObject po = pv.toObject();
                const QPointF ip(po.value(QStringLiteral("x")).toDouble(), po.value(QStringLiteral("y")).toDouble());
                const QPointF wp = conv ? conv->imageToWidget(ip) : ip;
                st.pts.push_back({wp, std::max(0.8, po.value(QStringLiteral("w")).toDouble(3.0) * zoom)});
            }
            if (st.pts.size() >= 2) strokes.push_back(std::move(st));
        }
    }

    void simplifyAllStrokes() {
        // Post-simplification: reduces redundant points while preserving curve accuracy
        for (auto &st : strokes) {
            if (st.pts.size() < 5) continue;
            std::vector<StrokeNode> out;
            out.push_back(st.pts.front());
            for (size_t i = 1; i + 1 < st.pts.size(); ++i) {
                const double d = distPointToSegment(st.pts[i].pos, out.back().pos, st.pts[i + 1].pos);
                if (d > 1.2 || std::hypot(st.pts[i].pos.x() - out.back().pos.x(), st.pts[i].pos.y() - out.back().pos.y()) > 16.0) {
                    out.push_back(st.pts[i]);
                }
            }
            out.push_back(st.pts.back());
            st.pts = std::move(out);
        }
        update();
    }

    void postCorrectStroke(VectorStroke &st) {
        // Chaikin-like post-correction smoothing after pen lift
        if (st.pts.size() < 4) return;
        std::vector<StrokeNode> sm = st.pts;
        for (size_t i = 1; i + 1 < st.pts.size(); ++i) {
            sm[i].pos = st.pts[i - 1].pos * 0.22 + st.pts[i].pos * 0.56 + st.pts[i + 1].pos * 0.22;
            sm[i].width = st.pts[i - 1].width * 0.20 + st.pts[i].width * 0.60 + st.pts[i + 1].width * 0.20;
        }
        st.pts = std::move(sm);
    }

    explicit DirectCanvasVectorOverlay(KisViewManager *viewMgr, QWidget *canvasHost)
        : QWidget(canvasHost), vm(viewMgr) {
        setObjectName(QStringLiteral("MarinaDirectVectorOverlay"));
        setAttribute(Qt::WA_TranslucentBackground, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setMouseTracking(true);
        setCursor(Qt::CrossCursor);
        setGeometry(canvasHost->rect());

        // Floating compact toolbar pinned at top-center of main canvas
        auto *bar = new QWidget(this);
        bar->setStyleSheet(QStringLiteral(
            "QWidget { background: rgba(24,28,36,232); border: 1px solid #3d6aa8; border-radius: 6px; }"
            "QPushButton { background: #2d3340; color: #eef2f8; border: 1px solid #485266; border-radius: 4px; padding: 3px 7px; font-size: 11px; }"
            "QPushButton:checked { background: #3a608a; border-color: #6ea8fe; font-weight: 600; }"));
        auto *hl = new QHBoxLayout(bar);
        hl->setContentsMargins(6, 4, 6, 4);
        hl->setSpacing(3);

        auto *bDraw    = new QPushButton(QStringLiteral("Pluma"), bar);
        auto *bErase   = new QPushButton(QStringLiteral("Intersección"), bar);
        auto *bErWhole = new QPushButton(QStringLiteral("Borra Trazo"), bar);
        auto *bPinch   = new QPushButton(QStringLiteral("Pellizcar"), bar);
        auto *bConn    = new QPushButton(QStringLiteral("Conectar"), bar);
        auto *bThick   = new QPushButton(QStringLiteral("+"), bar);
        auto *bThin    = new QPushButton(QStringLiteral("-"), bar);
        for (QPushButton *b : {bDraw, bErase, bErWhole, bPinch, bConn, bThick, bThin}) b->setCheckable(true);
        bDraw->setChecked(true);

        auto *cbTip = new QComboBox(bar);
        cbTip->addItems({QStringLiteral("G-Pen"), QStringLiteral("Lápiz"), QStringLiteral("Caligraf."), QStringLiteral("Punteado"), QStringLiteral("Acuarela")});
        cbTip->setToolTip(QStringLiteral("Cambiar estilo de pincel de TODOS los trazos vectoriales en vivo"));

        auto *spW = new QSpinBox(bar); spW->setRange(1, 24); spW->setValue(4); spW->setSuffix(QStringLiteral("px"));
        auto *bSimp  = new QPushButton(QStringLiteral("Simplificar"), bar);
        auto *bUndo  = new QPushButton(QStringLiteral("↶"), bar);
        auto *bApply = new QPushButton(QStringLiteral("✓ Guardar SVG"), bar);
        bApply->setStyleSheet(QStringLiteral("background:#2f7d4b; color:#fff; font-weight:600; border:none; padding:3px 9px;"));
        auto *bClose = new QPushButton(QStringLiteral("✕"), bar);

        hl->addWidget(bDraw); hl->addWidget(bErase); hl->addWidget(bErWhole); hl->addWidget(bPinch); hl->addWidget(bConn);
        hl->addWidget(bThick); hl->addWidget(bThin); hl->addWidget(cbTip); hl->addWidget(spW);
        hl->addWidget(bSimp); hl->addWidget(bUndo); hl->addWidget(bApply); hl->addWidget(bClose);
        bar->adjustSize();
        bar->move(std::max(8, (width() - bar->width()) / 2), 10);

        loadPersistentStrokes();
        cbTip->setCurrentIndex(brushStyle);

        auto setM = [this, bDraw, bErase, bErWhole, bPinch, bConn, bThick, bThin](QPushButton *act, ToolMode m) {
            for (QPushButton *b : {bDraw, bErase, bErWhole, bPinch, bConn, bThick, bThin}) b->setChecked(b == act);
            mode = m;
        };
        QObject::connect(bDraw,    &QPushButton::clicked, this, [setM, bDraw]()    { setM(bDraw,    ToolMode::Draw); });
        QObject::connect(bErase,   &QPushButton::clicked, this, [setM, bErase]()   { setM(bErase,   ToolMode::EraseToIntersection); });
        QObject::connect(bErWhole, &QPushButton::clicked, this, [setM, bErWhole]() { setM(bErWhole, ToolMode::EraseWhole); });
        QObject::connect(bPinch,   &QPushButton::clicked, this, [setM, bPinch]()   { setM(bPinch,   ToolMode::Pinch); });
        QObject::connect(bConn,    &QPushButton::clicked, this, [setM, bConn]()    { setM(bConn,    ToolMode::Connect); });
        QObject::connect(bThick,   &QPushButton::clicked, this, [setM, bThick]()   { setM(bThick,   ToolMode::Thicken); });
        QObject::connect(bThin,    &QPushButton::clicked, this, [setM, bThin]()    { setM(bThin,    ToolMode::Thin); });
        QObject::connect(cbTip, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int idx) { brushStyle = idx; update(); });
        QObject::connect(spW, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int v) { baseWidth = v; });
        QObject::connect(bSimp,  &QPushButton::clicked, this, [this]() { simplifyAllStrokes(); });
        QObject::connect(bUndo,  &QPushButton::clicked, this, [this]() { if (!strokes.empty()) { strokes.pop_back(); update(); } });
        QObject::connect(bApply, &QPushButton::clicked, this, [this]() { savePersistentStrokes(); bakeToActiveCanvas(); deleteLater(); });
        QObject::connect(bClose, &QPushButton::clicked, this, [this]() { savePersistentStrokes(); deleteLater(); });
        show();
        raise();
    }

    void bakeToActiveCanvas() {
        if (!vm || !vm->image() || !vm->canvasBase() || strokes.empty()) return;
        const KisCoordinatesConverter *conv = vm->canvasBase()->coordinatesConverter();
        const int iw = vm->image()->width(), ih = vm->image()->height();
        QString svg = QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%1\" height=\"%2\" viewBox=\"0 0 %1 %2\">").arg(iw).arg(ih);
        const double zoom = conv ? std::max(0.1, conv->effectiveZoom()) : 1.0;

        for (const auto &st : strokes) {
            if (st.pts.size() < 2) continue;
            double avgW = 0.0;
            for (const auto &n : st.pts) avgW += n.width;
            avgW = std::max(1.0, (avgW / st.pts.size()) / zoom);

            const QPointF p0 = conv ? conv->widgetToImage(st.pts[0].pos) : st.pts[0].pos;
            QString d = QStringLiteral("M %1 %2").arg(p0.x(), 0, 'f', 1).arg(p0.y(), 0, 'f', 1);
            for (size_t i = 1; i < st.pts.size(); ++i) {
                const QPointF pi = conv ? conv->widgetToImage(st.pts[i].pos) : st.pts[i].pos;
                d += QStringLiteral(" L %1 %2").arg(pi.x(), 0, 'f', 1).arg(pi.y(), 0, 'f', 1);
            }
            svg += QStringLiteral("<path d=\"%1\" fill=\"none\" stroke=\"#000000\" stroke-width=\"%2\" stroke-linecap=\"round\" stroke-linejoin=\"round\"/>")
                       .arg(d).arg(avgW, 0, 'f', 2);
        }
        svg += QStringLiteral("</svg>");
        MarinaComicStudio::addSvgAsVectorLayer(vm, svg, QStringLiteral("Entintado Vectorial (En Vivo)"));
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        // Subtle blue border around canvas to indicate Live Vector Inking mode is active
        p.setPen(QPen(QColor(68, 148, 255, 190), 2));
        p.drawRect(rect().adjusted(1, 1, -2, -2));

        auto drawSt = [&](const VectorStroke &st) {
            for (size_t i = 1; i < st.pts.size(); ++i) {
                const double w = (st.pts[i - 1].width + st.pts[i].width) * 0.5;
                QColor col(12, 16, 28);
                Qt::PenStyle ps = Qt::SolidLine;
                Qt::PenCapStyle cap = Qt::RoundCap;
                if (brushStyle == 1) { col = QColor(42, 46, 56, 200); }
                else if (brushStyle == 2) { cap = Qt::FlatCap; }
                else if (brushStyle == 3) { ps = Qt::DashLine; }
                else if (brushStyle == 4) { col = QColor(28, 42, 68, 165); }
                p.setPen(QPen(col, std::max(1.0, w), ps, cap, Qt::RoundJoin));
                p.drawLine(st.pts[i - 1].pos, st.pts[i].pos);
            }
        };
        for (const auto &st : strokes) drawSt(st);
        if (drawing) drawSt(current);
    }

    void handlePress(const QPointF &pt, double pressure) {
        lastPt = pt;
        if (mode == ToolMode::Draw) {
            drawing = true;
            current.pts.clear();
            current.pts.push_back({pt, std::max(0.8, baseWidth * pressure)});
            update();
        } else if (mode == ToolMode::EraseToIntersection) {
            eraseAt(pt);
        } else if (mode == ToolMode::EraseWhole) {
            eraseWholeAt(pt);
        } else if (mode == ToolMode::Pinch) {
            pinching = true;
        } else if (mode == ToolMode::Connect) {
            connectAt(pt);
        } else {
            adjustWidth(pt, mode == ToolMode::Thicken ? +0.8 : -0.8);
        }
    }

    void handleMove(const QPointF &rawPt, double pressure) {
        const QPointF delta = rawPt - lastPt;
        lastPt = rawPt;
        if (mode == ToolMode::Draw && drawing) {
            QPointF pt = rawPt;
            if (!current.pts.empty() && stabilizer > 0.01) {
                pt = current.pts.back().pos * stabilizer + rawPt * (1.0 - stabilizer);
            }
            if (current.pts.empty() || std::hypot(pt.x() - current.pts.back().pos.x(), pt.y() - current.pts.back().pos.y()) >= 2.2) {
                current.pts.push_back({pt, std::max(0.7, baseWidth * pressure)});
                update();
            }
        } else if (mode == ToolMode::EraseToIntersection) {
            eraseAt(rawPt);
        } else if (mode == ToolMode::EraseWhole) {
            eraseWholeAt(rawPt);
        } else if (mode == ToolMode::Pinch && pinching) {
            for (auto &st : strokes) {
                for (auto &n : st.pts) {
                    const double d = std::hypot(n.pos.x() - rawPt.x(), n.pos.y() - rawPt.y());
                    if (d < 54.0) {
                        const double t = 1.0 - d / 54.0;
                        n.pos += delta * (t * t * (3.0 - 2.0 * t));
                    }
                }
            }
            update();
        } else if (mode == ToolMode::Thicken || mode == ToolMode::Thin) {
            adjustWidth(rawPt, mode == ToolMode::Thicken ? +0.6 : -0.6);
        }
    }

    void handleRelease() {
        if (drawing && current.pts.size() >= 2) {
            postCorrectStroke(current);
            strokes.push_back(current);
        }
        drawing = false; pinching = false; current.pts.clear();
        update();
    }

    void tabletEvent(QTabletEvent *e) override {
        const double pr = std::max(0.15, static_cast<double>(e->pressure()));
        if (e->type() == QEvent::TabletPress) { handlePress(e->posF(), pr); e->accept(); }
        else if (e->type() == QEvent::TabletMove) { handleMove(e->posF(), pr); e->accept(); }
        else if (e->type() == QEvent::TabletRelease) { handleRelease(); e->accept(); }
    }

    void mousePressEvent(QMouseEvent *e) override { if (e->button() == Qt::LeftButton) handlePress(e->localPos(), 0.85); }
    void mouseMoveEvent(QMouseEvent *e) override  { if (e->buttons() & Qt::LeftButton) handleMove(e->localPos(), 0.90); }
    void mouseReleaseEvent(QMouseEvent *) override { handleRelease(); }

private:
    void adjustWidth(const QPointF &pt, double delta) {
        for (auto &st : strokes)
            for (auto &n : st.pts)
                if (std::hypot(n.pos.x() - pt.x(), n.pos.y() - pt.y()) < 22.0)
                    n.width = std::max(0.8, std::min(28.0, n.width + delta));
        update();
    }
    void connectAt(const QPointF &pt) {
        int s1 = -1, s2 = -1; bool e1 = true, e2 = false; double b1 = 38.0, b2 = 38.0;
        for (int s = 0; s < static_cast<int>(strokes.size()); ++s) {
            if (strokes[s].pts.size() < 2) continue;
            const double dS = std::hypot(strokes[s].pts.front().pos.x() - pt.x(), strokes[s].pts.front().pos.y() - pt.y());
            const double dE = std::hypot(strokes[s].pts.back().pos.x() - pt.x(),  strokes[s].pts.back().pos.y() - pt.y());
            if (dS < b1) { b2 = b1; s2 = s1; e2 = e1; b1 = dS; s1 = s; e1 = false; }
            else if (dS < b2 && s != s1) { b2 = dS; s2 = s; e2 = false; }
            if (dE < b1) { b2 = b1; s2 = s1; e2 = e1; b1 = dE; s1 = s; e1 = true; }
            else if (dE < b2 && s != s1) { b2 = dE; s2 = s; e2 = true; }
        }
        if (s1 >= 0 && s2 >= 0 && s1 != s2) {
            VectorStroke a = strokes[s1], b = strokes[s2];
            if (!e1) std::reverse(a.pts.begin(), a.pts.end());
            if (e2)  std::reverse(b.pts.begin(), b.pts.end());
            a.pts.insert(a.pts.end(), b.pts.begin(), b.pts.end());
            strokes[s1] = std::move(a); strokes.erase(strokes.begin() + s2); update();
        }
    }
    void eraseWholeAt(const QPointF &clickPt) {
        for (int s = 0; s < static_cast<int>(strokes.size()); ++s) {
            for (int i = 0; i + 1 < static_cast<int>(strokes[s].pts.size()); ++i) {
                if (distPointToSegment(clickPt, strokes[s].pts[i].pos, strokes[s].pts[i + 1].pos) < 12.0) {
                    strokes.erase(strokes.begin() + s);
                    update();
                    return;
                }
            }
        }
    }
    void eraseAt(const QPointF &clickPt) {
        int hitS = -1, hitSeg = -1; double bestD = 12.0;
        for (int s = 0; s < static_cast<int>(strokes.size()); ++s)
            for (int i = 0; i + 1 < static_cast<int>(strokes[s].pts.size()); ++i) {
                const double d = distPointToSegment(clickPt, strokes[s].pts[i].pos, strokes[s].pts[i + 1].pos);
                if (d < bestD) { bestD = d; hitS = s; hitSeg = i; }
            }
        if (hitS < 0) return;
        const auto &pts = strokes[hitS].pts;
        struct Cr { double param; QPointF pt; };
        std::vector<Cr> crs;
        for (int i = 0; i + 1 < static_cast<int>(pts.size()); ++i)
            for (int o = 0; o < static_cast<int>(strokes.size()); ++o) {
                if (o == hitS) continue;
                const auto &opts = strokes[o].pts;
                for (int j = 0; j + 1 < static_cast<int>(opts.size()); ++j) {
                    double t = 0; QPointF ipt;
                    if (segmentIntersect(pts[i].pos, pts[i + 1].pos, opts[j].pos, opts[j + 1].pos, t, ipt))
                        crs.push_back({static_cast<double>(i) + t, ipt});
                }
            }
        if (crs.empty()) { strokes.erase(strokes.begin() + hitS); update(); return; }
        const double hp = hitSeg + 0.5; double prevP = -1.0, nextP = 1e9; QPointF prevPt, nextPt;
        for (const auto &c : crs) {
            if (c.param <= hp && c.param > prevP) { prevP = c.param; prevPt = c.pt; }
            if (c.param >= hp && c.param < nextP) { nextP = c.param; nextPt = c.pt; }
        }
        std::vector<VectorStroke> reps;
        if (prevP > 0.0) {
            VectorStroke l; int ei = static_cast<int>(std::floor(prevP));
            for (int i = 0; i <= ei && i < static_cast<int>(pts.size()); ++i) l.pts.push_back(pts[i]);
            l.pts.push_back({prevPt, pts[std::min(ei, static_cast<int>(pts.size()) - 1)].width});
            if (l.pts.size() >= 2) reps.push_back(std::move(l));
        }
        if (nextP < 1e8) {
            VectorStroke r; int si = static_cast<int>(std::floor(nextP)) + 1;
            r.pts.push_back({nextPt, pts[std::min(si, static_cast<int>(pts.size()) - 1)].width});
            for (int i = si; i < static_cast<int>(pts.size()); ++i) r.pts.push_back(pts[i]);
            if (r.pts.size() >= 2) reps.push_back(std::move(r));
        }
        strokes.erase(strokes.begin() + hitS);
        for (auto &rep : reps) strokes.push_back(std::move(rep));
        update();
    }
};

inline void toggleDirectCanvasVectorOverlay(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->canvasBase() || !vm->canvasBase()->canvasWidget()) {
        openVectorLineartDialog(win, vm);
        return;
    }
    QWidget *host = vm->canvasBase()->canvasWidget();
    if (auto *existing = host->findChild<DirectCanvasVectorOverlay *>(QStringLiteral("MarinaDirectVectorOverlay"))) {
        existing->bakeToActiveCanvas();
        existing->deleteLater();
        return;
    }
    new DirectCanvasVectorOverlay(vm, host);
}

} // namespace MarinaVectorLineart

#endif // MARINASTUDIO_VECTOR_LINEART_H
