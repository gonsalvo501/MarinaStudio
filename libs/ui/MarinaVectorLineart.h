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
#include <QDialog>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QWidget>

#include "KisMainWindow.h"
#include "KisViewManager.h"
#include "MarinaComicAndLayerPro.h"

namespace MarinaVectorLineart
{

struct StrokeNode {
    QPointF pos;
    double width = 3.0;
};

struct VectorStroke {
    std::vector<StrokeNode> pts;
};

enum class ToolMode { Draw, EraseToIntersection, Pinch, Connect, Thicken, Thin };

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

} // namespace MarinaVectorLineart

#endif // MARINASTUDIO_VECTOR_LINEART_H
