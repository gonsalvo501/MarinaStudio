/*
 * Marina Studio — Vector Lineart Studio (Clip Studio Paint-style Vector Layers, v3.0)
 * Real vector stroke engine with:
 *   - Smooth variable-width pressure-sensitive vector strokes stored in exact Image Coordinates
 *   - Exact segment-segment Intersection Eraser (projects click onto exact segment parameter t)
 *   - True Variable-Width SVG Outline Export (preserves pressure taper & brush styles in SVG)
 *   - Pinch, Distinct-Stroke Endpoint Connect, Local Stroke Width Editor & Chaikin Post-Correction
 *   - Direct On-Canvas Transparent Overlay following Resize + pass-through Zoom/Pan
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
#include <QEvent>
#include <QFile>
#include <QHBoxLayout>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QPushButton>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTabletEvent>
#include <QVBoxLayout>
#include <QWheelEvent>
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

enum class ToolMode { Draw, EraseToIntersection, EraseWhole, Pinch, Connect, Thicken, Thin };

inline double distPointToSegmentParam(const QPointF &p, const QPointF &a, const QPointF &b, double &tOut)
{
    const QPointF ab = b - a;
    const double len2 = ab.x() * ab.x() + ab.y() * ab.y();
    if (len2 < 1e-6) {
        tOut = 0.0;
        return std::hypot(p.x() - a.x(), p.y() - a.y());
    }
    tOut = std::max(0.0, std::min(1.0, ((p.x() - a.x()) * ab.x() + (p.y() - a.y()) * ab.y()) / len2));
    const QPointF proj = a + ab * tOut;
    return std::hypot(p.x() - proj.x(), p.y() - proj.y());
}

inline double distPointToSegment(const QPointF &p, const QPointF &a, const QPointF &b)
{
    double t = 0.0;
    return distPointToSegmentParam(p, a, b, t);
}

inline bool segmentIntersect(const QPointF &a1, const QPointF &a2, const QPointF &b1, const QPointF &b2, double &tOut, QPointF &ptOut)
{
    const double dx1 = a2.x() - a1.x(), dy1 = a2.y() - a1.y();
    const double dx2 = b2.x() - b1.x(), dy2 = b2.y() - b1.y();
    const double denom = dx1 * dy2 - dy1 * dx2;
    if (std::abs(denom) < 1e-6) return false;
    const double t = ((b1.x() - a1.x()) * dy2 - (b1.y() - a1.y()) * dx2) / denom;
    const double u = ((b1.x() - a1.x()) * dy1 - (b1.y() - a1.y()) * dx1) / denom;
    if (t >= 0.0 && t <= 1.0 && u >= 0.0 && u <= 1.0) {
        tOut = t;
        ptOut = QPointF(a1.x() + t * dx1, a1.y() + t * dy1);
        return true;
    }
    return false;
}

// Build true variable-width filled outline SVG path (preserves pressure taper & brush style in SVG!)
inline QString strokeToSvgElement(const VectorStroke &st, int brushStyle)
{
    if (st.pts.size() < 2) return QString();
    QString hexCol = QStringLiteral("#0c101c");
    double opacity = 1.0;
    if (brushStyle == 1)      { hexCol = QStringLiteral("#2a2e38"); opacity = 0.80; }
    else if (brushStyle == 4) { hexCol = QStringLiteral("#1c2a44"); opacity = 0.65; }

    // Dashed brush exports cleanly as dashed stroke path
    if (brushStyle == 3) {
        double avgW = 0.0;
        for (const auto &n : st.pts) avgW += n.width;
        avgW = std::max(1.0, avgW / st.pts.size());
        QString d = QStringLiteral("M %1 %2").arg(st.pts[0].pos.x(), 0, 'f', 1).arg(st.pts[0].pos.y(), 0, 'f', 1);
        for (size_t i = 1; i < st.pts.size(); ++i) {
            d += QStringLiteral(" L %1 %2").arg(st.pts[i].pos.x(), 0, 'f', 1).arg(st.pts[i].pos.y(), 0, 'f', 1);
        }
        return QStringLiteral("<path d=\"%1\" fill=\"none\" stroke=\"%2\" stroke-opacity=\"%3\" stroke-width=\"%4\" stroke-dasharray=\"%5,%6\" stroke-linecap=\"round\" stroke-linejoin=\"round\"/>")
            .arg(d, hexCol).arg(opacity, 0, 'f', 2).arg(avgW, 0, 'f', 2).arg(avgW * 2.5, 0, 'f', 1).arg(avgW * 2.0, 0, 'f', 1);
    }

    // Variable-width ribbon contour polygon preserving exact per-node tablet pressure & width edits!
    const size_t n = st.pts.size();
    std::vector<QPointF> leftPts, rightPts;
    leftPts.reserve(n);
    rightPts.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        QPointF tang;
        if (i == 0)          tang = st.pts[1].pos - st.pts[0].pos;
        else if (i == n - 1) tang = st.pts[n - 1].pos - st.pts[n - 2].pos;
        else                 tang = st.pts[i + 1].pos - st.pts[i - 1].pos;
        const double l = std::hypot(tang.x(), tang.y());
        QPointF nrm = (l > 1e-5) ? QPointF(-tang.y() / l, tang.x() / l) : QPointF(0.0, 1.0);
        const double hw = std::max(0.4, st.pts[i].width * 0.5);
        leftPts.push_back(st.pts[i].pos + nrm * hw);
        rightPts.push_back(st.pts[i].pos - nrm * hw);
    }

    QString d = QStringLiteral("M %1 %2").arg(leftPts[0].x(), 0, 'f', 1).arg(leftPts[0].y(), 0, 'f', 1);
    for (size_t i = 1; i < n; ++i) {
        d += QStringLiteral(" L %1 %2").arg(leftPts[i].x(), 0, 'f', 1).arg(leftPts[i].y(), 0, 'f', 1);
    }
    for (size_t i = n; i-- > 0;) {
        d += QStringLiteral(" L %1 %2").arg(rightPts[i].x(), 0, 'f', 1).arg(rightPts[i].y(), 0, 'f', 1);
    }
    d += QStringLiteral(" Z");
    return QStringLiteral("<path d=\"%1\" fill=\"%2\" fill-opacity=\"%3\" stroke=\"none\"/>")
        .arg(d, hexCol).arg(opacity, 0, 'f', 2);
}

// Shared distinct-stroke endpoint welding (guarantees s1 != s2!)
inline bool connectDistinctEndpoints(std::vector<VectorStroke> &strokes, const QPointF &pt, double maxRadius)
{
    int s1 = -1, s2 = -1;
    bool e1 = true, e2 = false;
    double b1 = maxRadius, b2 = maxRadius;

    for (int s = 0; s < static_cast<int>(strokes.size()); ++s) {
        if (strokes[s].pts.size() < 2) continue;
        const double dS = std::hypot(strokes[s].pts.front().pos.x() - pt.x(), strokes[s].pts.front().pos.y() - pt.y());
        const double dE = std::hypot(strokes[s].pts.back().pos.x() - pt.x(),  strokes[s].pts.back().pos.y() - pt.y());
        const bool bestIsEnd = (dE < dS);
        const double dBest = bestIsEnd ? dE : dS;
        if (dBest < b1) {
            b2 = b1; s2 = s1; e2 = e1;
            b1 = dBest; s1 = s; e1 = bestIsEnd;
        } else if (dBest < b2) {
            b2 = dBest; s2 = s; e2 = bestIsEnd;
        }
    }
    if (s1 >= 0 && s2 >= 0 && s1 != s2) {
        VectorStroke a = strokes[s1];
        VectorStroke b = strokes[s2];
        if (!e1) std::reverse(a.pts.begin(), a.pts.end());
        if (e2)  std::reverse(b.pts.begin(), b.pts.end());
        a.pts.insert(a.pts.end(), b.pts.begin(), b.pts.end());
        strokes[s1] = std::move(a);
        strokes.erase(strokes.begin() + s2);
        return true;
    }
    return false;
}

// Shared exact-parameter Intersection Eraser (projects click onto exact t in [0,1])
inline bool eraseSegmentAtIntersection(std::vector<VectorStroke> &strokes, const QPointF &clickPt, double hitRadius)
{
    int hitS = -1, hitSeg = -1;
    double hitT = 0.5;
    double bestD = hitRadius;

    for (int s = 0; s < static_cast<int>(strokes.size()); ++s) {
        const auto &pts = strokes[s].pts;
        for (int i = 0; i + 1 < static_cast<int>(pts.size()); ++i) {
            double t = 0.0;
            const double d = distPointToSegmentParam(clickPt, pts[i].pos, pts[i + 1].pos, t);
            if (d < bestD) { bestD = d; hitS = s; hitSeg = i; hitT = t; }
        }
    }
    if (hitS < 0) return false;

    const auto &pts = strokes[hitS].pts;
    struct Cr { double param; QPointF pt; };
    std::vector<Cr> crs;

    for (int i = 0; i + 1 < static_cast<int>(pts.size()); ++i) {
        for (int o = 0; o < static_cast<int>(strokes.size()); ++o) {
            if (o == hitS) continue;
            const auto &opts = strokes[o].pts;
            for (int j = 0; j + 1 < static_cast<int>(opts.size()); ++j) {
                double t = 0.0; QPointF ipt;
                if (segmentIntersect(pts[i].pos, pts[i + 1].pos, opts[j].pos, opts[j + 1].pos, t, ipt)) {
                    crs.push_back({static_cast<double>(i) + t, ipt});
                }
            }
        }
    }

    if (crs.empty()) {
        strokes.erase(strokes.begin() + hitS);
        return true;
    }

    const double hp = static_cast<double>(hitSeg) + hitT;
    double prevP = -1.0, nextP = 1e9;
    QPointF prevPt, nextPt;
    for (const auto &c : crs) {
        if (c.param <= hp && c.param > prevP) { prevP = c.param; prevPt = c.pt; }
        if (c.param >= hp && c.param < nextP) { nextP = c.param; nextPt = c.pt; }
    }

    std::vector<VectorStroke> reps;
    if (prevP > 0.0) {
        VectorStroke l;
        const int ei = static_cast<int>(std::floor(prevP));
        for (int i = 0; i <= ei && i < static_cast<int>(pts.size()); ++i) l.pts.push_back(pts[i]);
        l.pts.push_back({prevPt, pts[std::min(ei, static_cast<int>(pts.size()) - 1)].width});
        if (l.pts.size() >= 2) reps.push_back(std::move(l));
    }
    if (nextP < 1e8) {
        VectorStroke r;
        const int si = static_cast<int>(std::floor(nextP)) + 1;
        r.pts.push_back({nextPt, pts[std::min(si, static_cast<int>(pts.size()) - 1)].width});
        for (int i = si; i < static_cast<int>(pts.size()); ++i) r.pts.push_back(pts[i]);
        if (r.pts.size() >= 2) reps.push_back(std::move(r));
    }

    strokes.erase(strokes.begin() + hitS);
    for (auto &rep : reps) strokes.push_back(std::move(rep));
    return true;
}

// ============================================================================
// Full-Window Vector Lineart Canvas (stores strokes in exact Image Coordinates)
// ============================================================================
class VectorLineartCanvas : public QWidget
{
public:
    explicit VectorLineartCanvas(const QSize &docSize, QWidget *parent = nullptr)
        : QWidget(parent), m_docSize(docSize.isEmpty() ? QSize(1200, 1200) : docSize)
    {
        setMinimumSize(600, 400);
        setMouseTracking(true);
    }

    void setMode(ToolMode m) { m_mode = m; }
    void setBaseWidth(double w) { m_baseWidth = w; }
    void setBackgroundCanvas(const QImage &bg) { m_bgCanvas = bg; update(); }
    void setStabilizer(double s) { m_stabilizer = std::max(0.0, std::min(0.85, s)); }
    void clearAll() { m_strokes.clear(); update(); }
    void undoLast() { if (!m_strokes.empty()) { m_strokes.pop_back(); update(); } }

    QRectF fitRect() const {
        const double sc = std::min(static_cast<double>(width() - 16) / std::max(1, m_docSize.width()),
                                   static_cast<double>(height() - 16) / std::max(1, m_docSize.height()));
        const double dw = m_docSize.width() * sc, dh = m_docSize.height() * sc;
        return QRectF((width() - dw) * 0.5, (height() - dh) * 0.5, dw, dh);
    }

    QPointF widgetToImg(const QPointF &wp) const {
        const QRectF r = fitRect();
        return QPointF(((wp.x() - r.left()) / std::max(1.0, r.width())) * m_docSize.width(),
                       ((wp.y() - r.top())  / std::max(1.0, r.height())) * m_docSize.height());
    }

    QPointF imgToWidget(const QPointF &ip) const {
        const QRectF r = fitRect();
        return QPointF(r.left() + (ip.x() / std::max(1, m_docSize.width())) * r.width(),
                       r.top()  + (ip.y() / std::max(1, m_docSize.height())) * r.height());
    }

    double imgPerWidget() const {
        const QRectF r = fitRect();
        return static_cast<double>(m_docSize.width()) / std::max(1.0, r.width());
    }

    QImage renderHighRes() const {
        QImage out(m_docSize, QImage::Format_ARGB32);
        out.fill(Qt::transparent);
        QPainter p(&out);
        p.setRenderHint(QPainter::Antialiasing, true);
        for (const auto &st : m_strokes) {
            for (size_t i = 1; i < st.pts.size(); ++i) {
                const double w = std::max(1.0, (st.pts[i - 1].width + st.pts[i].width) * 0.5);
                p.setPen(QPen(Qt::black, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.drawLine(st.pts[i - 1].pos, st.pts[i].pos);
            }
        }
        p.end();
        return out;
    }

    QString exportToSvg() const {
        QString svg = QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%1\" height=\"%2\" viewBox=\"0 0 %1 %2\">")
                          .arg(m_docSize.width()).arg(m_docSize.height());
        for (const auto &st : m_strokes) svg += strokeToSvgElement(st, 0);
        svg += QStringLiteral("</svg>");
        return svg;
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor(34, 37, 44));
        const QRectF dst = fitRect();
        p.fillRect(dst, QColor(246, 246, 248));
        if (!m_bgCanvas.isNull()) {
            p.setOpacity(0.45);
            p.drawImage(dst, m_bgCanvas);
            p.setOpacity(1.0);
        }
        p.setRenderHint(QPainter::Antialiasing, true);
        const double sc = dst.width() / std::max(1, m_docSize.width());

        auto drawStroke = [&](const VectorStroke &st) {
            for (size_t i = 1; i < st.pts.size(); ++i) {
                const double w = std::max(1.0, ((st.pts[i - 1].width + st.pts[i].width) * 0.5) * sc);
                p.setPen(QPen(Qt::black, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
                p.drawLine(imgToWidget(st.pts[i - 1].pos), imgToWidget(st.pts[i].pos));
            }
        };
        for (const auto &st : m_strokes) drawStroke(st);
        if (m_drawing) drawStroke(m_current);
    }

    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton) return;
        const QPointF pt = widgetToImg(e->localPos());
        const double ipw = imgPerWidget();
        m_lastPt = pt;
        if (m_mode == ToolMode::Draw) {
            m_drawing = true;
            m_current.pts.clear();
            m_current.pts.push_back({pt, m_baseWidth * ipw * 0.65});
            update();
        } else if (m_mode == ToolMode::EraseToIntersection) {
            if (eraseSegmentAtIntersection(m_strokes, pt, 12.0 * ipw)) update();
        } else if (m_mode == ToolMode::Pinch) {
            m_pinching = true;
        } else if (m_mode == ToolMode::Connect) {
            if (connectDistinctEndpoints(m_strokes, pt, 36.0 * ipw)) update();
        } else {
            adjustWidthNear(pt, (m_mode == ToolMode::Thicken ? +0.8 : -0.8) * ipw, 22.0 * ipw);
        }
    }

    void mouseMoveEvent(QMouseEvent *e) override {
        if (!(e->buttons() & Qt::LeftButton)) return;
        const QPointF rawPt = widgetToImg(e->localPos());
        const QPointF delta = rawPt - m_lastPt;
        const double ipw = imgPerWidget();
        m_lastPt = rawPt;

        if (m_mode == ToolMode::Draw && m_drawing) {
            QPointF pt = rawPt;
            if (!m_current.pts.empty() && m_stabilizer > 0.01) {
                pt = m_current.pts.back().pos * m_stabilizer + rawPt * (1.0 - m_stabilizer);
            }
            const double dist = m_current.pts.empty() ? 10.0 : std::hypot(pt.x() - m_current.pts.back().pos.x(), pt.y() - m_current.pts.back().pos.y());
            if (dist >= 2.5 * ipw) {
                const double speedFactor = std::max(0.55, std::min(1.15, 1.15 - (dist / std::max(1.0, ipw)) * 0.02));
                m_current.pts.push_back({pt, m_baseWidth * ipw * speedFactor});
                update();
            }
        } else if (m_mode == ToolMode::EraseToIntersection) {
            if (eraseSegmentAtIntersection(m_strokes, rawPt, 12.0 * ipw)) update();
        } else if (m_mode == ToolMode::Pinch && m_pinching) {
            const double radius = 52.0 * ipw;
            for (auto &st : m_strokes) {
                for (auto &node : st.pts) {
                    const double d = std::hypot(node.pos.x() - rawPt.x(), node.pos.y() - rawPt.y());
                    if (d < radius) {
                        const double t = 1.0 - (d / radius);
                        node.pos += delta * (t * t * (3.0 - 2.0 * t));
                    }
                }
            }
            update();
        } else if (m_mode == ToolMode::Thicken || m_mode == ToolMode::Thin) {
            adjustWidthNear(rawPt, (m_mode == ToolMode::Thicken ? +0.6 : -0.6) * ipw, 22.0 * ipw);
        }
    }

    void mouseReleaseEvent(QMouseEvent *) override {
        if (m_drawing && m_current.pts.size() >= 2) {
            m_current.pts.back().width *= 0.65;
            m_strokes.push_back(m_current);
        }
        m_drawing = false; m_pinching = false; m_current.pts.clear();
        update();
    }

private:
    void adjustWidthNear(const QPointF &pt, double delta, double rad) {
        bool changed = false;
        for (auto &st : m_strokes)
            for (auto &node : st.pts)
                if (std::hypot(node.pos.x() - pt.x(), node.pos.y() - pt.y()) < rad) {
                    node.width = std::max(0.8, std::min(120.0, node.width + delta));
                    changed = true;
                }
        if (changed) update();
    }

    QSize m_docSize;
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
    if (!vm || !vm->image()) {
        QMessageBox::information(win, QStringLiteral("Vector Lineart — Marina Studio"),
                                 QStringLiteral("Abre o crea primero un documento para entintar en vector."));
        return;
    }
    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Vector Lineart Pro (Intersección + Pellizcar + Conectar) — Marina Studio"));
    dlg.resize(840, 560);

    auto *lay = new QVBoxLayout(&dlg);
    auto *bar = new QHBoxLayout();

    auto *bDraw    = new QPushButton(QStringLiteral("Pluma Vector"), &dlg);
    auto *bErase   = new QPushButton(QStringLiteral("Borrador Intersección"), &dlg);
    auto *bPinch   = new QPushButton(QStringLiteral("Pellizcar (Pinch)"), &dlg);
    auto *bConnect = new QPushButton(QStringLiteral("Conectar"), &dlg);
    auto *bThick   = new QPushButton(QStringLiteral("+ Grosor"), &dlg);
    auto *bThin    = new QPushButton(QStringLiteral("- Grosor"), &dlg);
    for (QPushButton *b : {bDraw, bErase, bPinch, bConnect, bThick, bThin}) b->setCheckable(true);
    bDraw->setChecked(true);

    auto *spinW = new QSpinBox(&dlg); spinW->setRange(1, 24); spinW->setValue(4); spinW->setSuffix(QStringLiteral(" px"));
    auto *bUndo  = new QPushButton(QStringLiteral("Deshacer"), &dlg);
    auto *bClear = new QPushButton(QStringLiteral("Limpiar"), &dlg);
    auto *bBakeVec = new QPushButton(QStringLiteral("Volcar Capa Vector (SVG)"), &dlg);
    auto *bBake    = new QPushButton(QStringLiteral("Volcar Raster"), &dlg);
    bBakeVec->setStyleSheet(QStringLiteral("background-color: #3a608a; color: #fff; font-weight: 600;"));

    bar->addWidget(bDraw); bar->addWidget(bErase); bar->addWidget(bPinch); bar->addWidget(bConnect);
    bar->addWidget(bThick); bar->addWidget(bThin); bar->addWidget(spinW); bar->addStretch(1);
    bar->addWidget(bUndo); bar->addWidget(bClear); bar->addWidget(bBakeVec); bar->addWidget(bBake);
    lay->addLayout(bar);

    auto *canvas = new VectorLineartCanvas(vm->image()->size(), &dlg);
    if (vm->image()->projection()) {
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
        const QString svg = canvas->exportToSvg();
        if (!MarinaComicStudio::addSvgAsVectorLayer(vm, svg, QStringLiteral("Vector Lineart (Editable)"))) {
            MarinaComicStudio::addQImageAsNewLayer(vm, canvas->renderHighRes(), QStringLiteral("Vector Lineart"));
        }
        dlg.accept();
    });
    QObject::connect(bBake, &QPushButton::clicked, &dlg, [&]() {
        MarinaComicStudio::addQImageAsNewLayer(vm, canvas->renderHighRes(), QStringLiteral("Vector Lineart"));
        dlg.accept();
    });
    dlg.exec();
}

// ============================================================================
// Direct On-Canvas Transparent Vector Overlay (Image-Space Strokes + Resize/Zoom Sync)
// ============================================================================
class DirectCanvasVectorOverlay : public QWidget
{
public:
    KisViewManager *vm = nullptr;
    QWidget *hostWidget = nullptr;
    QWidget *toolBar = nullptr;
    std::vector<VectorStroke> strokes; // Stored natively in IMAGE PIXEL coordinates!
    VectorStroke current;
    QPointF lastImgPt;
    bool drawing = false;
    bool pinching = false;
    ToolMode mode = ToolMode::Draw;
    int brushStyle = 0; // 0=G-Pen, 1=Lápiz, 2=Caligráfica, 3=Punteado, 4=Acuarela
    double baseWidth = 4.0;
    double stabilizer = 0.42;

    const KisCoordinatesConverter *conv() const {
        return (vm && vm->canvasBase()) ? vm->canvasBase()->coordinatesConverter() : nullptr;
    }
    double zoom() const { const auto *c = conv(); return c ? std::max(0.05, c->effectiveZoom()) : 1.0; }
    QPointF toImg(const QPointF &wp) const { const auto *c = conv(); return c ? c->widgetToImage(wp) : wp; }
    QPointF toWdg(const QPointF &ip) const { const auto *c = conv(); return c ? c->imageToWidget(ip) : ip; }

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
        QJsonArray arr;
        for (const auto &st : strokes) {
            QJsonArray ptsArr;
            for (const auto &n : st.pts) {
                QJsonObject po;
                po.insert(QStringLiteral("x"), n.pos.x());
                po.insert(QStringLiteral("y"), n.pos.y());
                po.insert(QStringLiteral("w"), n.width);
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
        strokes.clear();
        for (const QJsonValue &sv : root.value(QStringLiteral("strokes")).toArray()) {
            VectorStroke st;
            for (const QJsonValue &pv : sv.toArray()) {
                const QJsonObject po = pv.toObject();
                st.pts.push_back({QPointF(po.value(QStringLiteral("x")).toDouble(), po.value(QStringLiteral("y")).toDouble()),
                                  std::max(0.8, po.value(QStringLiteral("w")).toDouble(3.0))});
            }
            if (st.pts.size() >= 2) strokes.push_back(std::move(st));
        }
    }

    void simplifyAllStrokes() {
        const double tol = 1.2 / zoom();
        const double maxSpan = 16.0 / zoom();
        for (auto &st : strokes) {
            if (st.pts.size() < 5) continue;
            std::vector<StrokeNode> out;
            out.push_back(st.pts.front());
            for (size_t i = 1; i + 1 < st.pts.size(); ++i) {
                const double d = distPointToSegment(st.pts[i].pos, out.back().pos, st.pts[i + 1].pos);
                if (d > tol || std::hypot(st.pts[i].pos.x() - out.back().pos.x(), st.pts[i].pos.y() - out.back().pos.y()) > maxSpan) {
                    out.push_back(st.pts[i]);
                }
            }
            out.push_back(st.pts.back());
            st.pts = std::move(out);
        }
        update();
    }

    void postCorrectStroke(VectorStroke &st) {
        if (st.pts.size() < 4) return;
        std::vector<StrokeNode> sm = st.pts;
        for (size_t i = 1; i + 1 < st.pts.size(); ++i) {
            sm[i].pos = st.pts[i - 1].pos * 0.22 + st.pts[i].pos * 0.56 + st.pts[i + 1].pos * 0.22;
            sm[i].width = st.pts[i - 1].width * 0.20 + st.pts[i].width * 0.60 + st.pts[i + 1].width * 0.20;
        }
        st.pts = std::move(sm);
    }

    explicit DirectCanvasVectorOverlay(KisViewManager *viewMgr, QWidget *canvasHost)
        : QWidget(canvasHost), vm(viewMgr), hostWidget(canvasHost) {
        setObjectName(QStringLiteral("MarinaDirectVectorOverlay"));
        setAttribute(Qt::WA_TranslucentBackground, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        setMouseTracking(true);
        setCursor(Qt::CrossCursor);
        setGeometry(canvasHost->rect());
        canvasHost->installEventFilter(this);

        toolBar = new QWidget(this);
        toolBar->setStyleSheet(QStringLiteral(
            "QWidget { background: rgba(24,28,36,232); border: 1px solid #3d6aa8; border-radius: 6px; }"
            "QPushButton { background: #2d3340; color: #eef2f8; border: 1px solid #485266; border-radius: 4px; padding: 3px 7px; font-size: 11px; }"
            "QPushButton:checked { background: #3a608a; border-color: #6ea8fe; font-weight: 600; }"));
        auto *hl = new QHBoxLayout(toolBar);
        hl->setContentsMargins(6, 4, 6, 4);
        hl->setSpacing(3);

        auto *bDraw    = new QPushButton(QStringLiteral("Pluma"), toolBar);
        auto *bErase   = new QPushButton(QStringLiteral("Intersección"), toolBar);
        auto *bErWhole = new QPushButton(QStringLiteral("Borra Trazo"), toolBar);
        auto *bPinch   = new QPushButton(QStringLiteral("Pellizcar"), toolBar);
        auto *bConn    = new QPushButton(QStringLiteral("Conectar"), toolBar);
        auto *bThick   = new QPushButton(QStringLiteral("+"), toolBar);
        auto *bThin    = new QPushButton(QStringLiteral("-"), toolBar);
        for (QPushButton *b : {bDraw, bErase, bErWhole, bPinch, bConn, bThick, bThin}) b->setCheckable(true);
        bDraw->setChecked(true);

        auto *cbTip = new QComboBox(toolBar);
        cbTip->addItems({QStringLiteral("G-Pen"), QStringLiteral("Lápiz"), QStringLiteral("Caligraf."), QStringLiteral("Punteado"), QStringLiteral("Acuarela")});
        auto *spW = new QSpinBox(toolBar); spW->setRange(1, 24); spW->setValue(4); spW->setSuffix(QStringLiteral("px"));
        auto *bSimp  = new QPushButton(QStringLiteral("Simplificar"), toolBar);
        auto *bUndo  = new QPushButton(QStringLiteral("↶"), toolBar);
        auto *bApply = new QPushButton(QStringLiteral("✓ Guardar SVG"), toolBar);
        bApply->setStyleSheet(QStringLiteral("background:#2f7d4b; color:#fff; font-weight:600; border:none; padding:3px 9px;"));
        auto *bClose = new QPushButton(QStringLiteral("✕"), toolBar);

        hl->addWidget(bDraw); hl->addWidget(bErase); hl->addWidget(bErWhole); hl->addWidget(bPinch); hl->addWidget(bConn);
        hl->addWidget(bThick); hl->addWidget(bThin); hl->addWidget(cbTip); hl->addWidget(spW);
        hl->addWidget(bSimp); hl->addWidget(bUndo); hl->addWidget(bApply); hl->addWidget(bClose);
        toolBar->adjustSize();
        toolBar->move(std::max(8, (width() - toolBar->width()) / 2), 10);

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

    ~DirectCanvasVectorOverlay() override {
        if (hostWidget) hostWidget->removeEventFilter(this);
    }

    bool eventFilter(QObject *obj, QEvent *ev) override {
        if (obj == hostWidget && ev->type() == QEvent::Resize) {
            setGeometry(hostWidget->rect());
            if (toolBar) toolBar->move(std::max(8, (width() - toolBar->width()) / 2), 10);
            update();
        }
        return QWidget::eventFilter(obj, ev);
    }

    void bakeToActiveCanvas() {
        if (!vm || !vm->image() || strokes.empty()) return;
        const int iw = vm->image()->width(), ih = vm->image()->height();
        QString svg = QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%1\" height=\"%2\" viewBox=\"0 0 %1 %2\">").arg(iw).arg(ih);
        for (const auto &st : strokes) svg += strokeToSvgElement(st, brushStyle);
        svg += QStringLiteral("</svg>");
        MarinaComicStudio::addSvgAsVectorLayer(vm, svg, QStringLiteral("Entintado Vectorial (En Vivo)"));
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setPen(QPen(QColor(68, 148, 255, 190), 2));
        p.drawRect(rect().adjusted(1, 1, -2, -2));

        const double z = zoom();
        auto drawSt = [&](const VectorStroke &st) {
            for (size_t i = 1; i < st.pts.size(); ++i) {
                const double w = std::max(1.0, ((st.pts[i - 1].width + st.pts[i].width) * 0.5) * z);
                QColor col(12, 16, 28);
                Qt::PenStyle ps = Qt::SolidLine;
                Qt::PenCapStyle cap = Qt::RoundCap;
                if (brushStyle == 1)      { col = QColor(42, 46, 56, 200); }
                else if (brushStyle == 2) { cap = Qt::FlatCap; }
                else if (brushStyle == 3) { ps = Qt::DashLine; }
                else if (brushStyle == 4) { col = QColor(28, 42, 68, 165); }
                p.setPen(QPen(col, w, ps, cap, Qt::RoundJoin));
                p.drawLine(toWdg(st.pts[i - 1].pos), toWdg(st.pts[i].pos));
            }
        };
        for (const auto &st : strokes) drawSt(st);
        if (drawing) drawSt(current);
    }

    void handlePress(const QPointF &wpt, double pressure) {
        const QPointF ip = toImg(wpt);
        const double invZ = 1.0 / zoom();
        lastImgPt = ip;
        if (mode == ToolMode::Draw) {
            drawing = true;
            current.pts.clear();
            current.pts.push_back({ip, std::max(0.8, baseWidth * pressure * invZ)});
            update();
        } else if (mode == ToolMode::EraseToIntersection) {
            if (eraseSegmentAtIntersection(strokes, ip, 12.0 * invZ)) update();
        } else if (mode == ToolMode::EraseWhole) {
            eraseWholeAt(ip, 12.0 * invZ);
        } else if (mode == ToolMode::Pinch) {
            pinching = true;
        } else if (mode == ToolMode::Connect) {
            if (connectDistinctEndpoints(strokes, ip, 38.0 * invZ)) update();
        } else {
            adjustWidth(ip, (mode == ToolMode::Thicken ? +0.8 : -0.8) * invZ, 22.0 * invZ);
        }
    }

    void handleMove(const QPointF &wpt, double pressure) {
        const QPointF rawIp = toImg(wpt);
        const QPointF delta = rawIp - lastImgPt;
        const double invZ = 1.0 / zoom();
        lastImgPt = rawIp;
        if (mode == ToolMode::Draw && drawing) {
            QPointF pt = rawIp;
            if (!current.pts.empty() && stabilizer > 0.01) {
                pt = current.pts.back().pos * stabilizer + rawIp * (1.0 - stabilizer);
            }
            if (current.pts.empty() || std::hypot(pt.x() - current.pts.back().pos.x(), pt.y() - current.pts.back().pos.y()) >= 2.2 * invZ) {
                current.pts.push_back({pt, std::max(0.7, baseWidth * pressure * invZ)});
                update();
            }
        } else if (mode == ToolMode::EraseToIntersection) {
            if (eraseSegmentAtIntersection(strokes, rawIp, 12.0 * invZ)) update();
        } else if (mode == ToolMode::EraseWhole) {
            eraseWholeAt(rawIp, 12.0 * invZ);
        } else if (mode == ToolMode::Pinch && pinching) {
            const double rad = 54.0 * invZ;
            for (auto &st : strokes) {
                for (auto &n : st.pts) {
                    const double d = std::hypot(n.pos.x() - rawIp.x(), n.pos.y() - rawIp.y());
                    if (d < rad) {
                        const double t = 1.0 - d / rad;
                        n.pos += delta * (t * t * (3.0 - 2.0 * t));
                    }
                }
            }
            update();
        } else if (mode == ToolMode::Thicken || mode == ToolMode::Thin) {
            adjustWidth(rawIp, (mode == ToolMode::Thicken ? +0.6 : -0.6) * invZ, 22.0 * invZ);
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

    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton) { handlePress(e->localPos(), 0.85); e->accept(); }
        else { e->ignore(); } // Allow middle-button pan / right-click popup on underlying canvas!
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (e->buttons() & Qt::LeftButton) { handleMove(e->localPos(), 0.90); e->accept(); }
        else { e->ignore(); }
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton) { handleRelease(); e->accept(); }
        else { e->ignore(); }
    }
    void wheelEvent(QWheelEvent *e) override {
        e->ignore(); // Pass zoom wheel directly through to canvas and repaint re-projected strokes!
        QTimer::singleShot(16, this, [this]() { update(); });
    }

private:
    void adjustWidth(const QPointF &pt, double delta, double rad) {
        for (auto &st : strokes)
            for (auto &n : st.pts)
                if (std::hypot(n.pos.x() - pt.x(), n.pos.y() - pt.y()) < rad)
                    n.width = std::max(0.8, std::min(120.0, n.width + delta));
        update();
    }
    void eraseWholeAt(const QPointF &clickPt, double rad) {
        for (int s = 0; s < static_cast<int>(strokes.size()); ++s) {
            for (int i = 0; i + 1 < static_cast<int>(strokes[s].pts.size()); ++i) {
                if (distPointToSegment(clickPt, strokes[s].pts[i].pos, strokes[s].pts[i + 1].pos) < rad) {
                    strokes.erase(strokes.begin() + s);
                    update();
                    return;
                }
            }
        }
    }
};

inline void toggleDirectCanvasVectorOverlay(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image()) {
        QMessageBox::information(win, QStringLiteral("Entintado Vectorial Directo — Marina Studio"),
                                 QStringLiteral("Abre o crea primero un lienzo para usar el Entintado Vectorial Directo."));
        return;
    }
    if (!vm->canvasBase() || !vm->canvasBase()->canvasWidget()) {
        openVectorLineartDialog(win, vm);
        return;
    }
    QWidget *host = vm->canvasBase()->canvasWidget();
    if (auto *existing = host->findChild<DirectCanvasVectorOverlay *>(QStringLiteral("MarinaDirectVectorOverlay"))) {
        existing->savePersistentStrokes();
        existing->bakeToActiveCanvas();
        existing->deleteLater();
        return;
    }
    new DirectCanvasVectorOverlay(vm, host);
}

} // namespace MarinaVectorLineart

#endif // MARINASTUDIO_VECTOR_LINEART_H
