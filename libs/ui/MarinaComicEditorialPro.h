/*
 * Marina Studio — Editorial Comic / Manga Pro Suite (v2.8.0)
 *   1. Interactive Frame Border Knife (Divide Frame Border): Sutherland-Hodgman polygon slicing
 *      with diagonal/straight cuts & exact gutter spacing -> editable SVG vector panel borders
 *   2. Story Script -> Auto-Distributed & Merged Speech Balloons (with Horizontal/Vertical Manga)
 *   3. 3D Book Binding Preview (interactive 3D perspective manga/comic page flipper with spine shadow)
 *   4. Editorial CMYK Gamut-Mapped Print Proofing & PDF Export helper
 */

#ifndef MARINASTUDIO_COMIC_EDITORIAL_PRO_H
#define MARINASTUDIO_COMIC_EDITORIAL_PRO_H

#include <algorithm>
#include <cmath>
#include <vector>

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPlainTextEdit>
#include <QPolygonF>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QWidget>

#include "KisMainWindow.h"
#include "KisViewManager.h"
#include "MarinaComicAndLayerPro.h"
#include "MarinaSmartBalloonsAndCam.h"
#include "kis_image.h"

namespace MarinaComicEditorial
{

// ============================================================================
// 1. Exact Polygon Half-Plane Clipping (Sutherland-Hodgman) for Diagonal Panel Knife
// ============================================================================
inline QPolygonF clipPolygonHalfPlane(const QPolygonF &poly, const QPointF &linePt, const QPointF &normal, double offset)
{
    QPolygonF out;
    const int n = poly.size();
    if (n < 3) return out;

    auto signedDist = [&](const QPointF &p) {
        return (p.x() - linePt.x()) * normal.x() + (p.y() - linePt.y()) * normal.y() - offset;
    };

    for (int i = 0; i < n; ++i) {
        const QPointF a = poly[i];
        const QPointF b = poly[(i + 1) % n];
        const double da = signedDist(a);
        const double db = signedDist(b);
        const bool inA = (da >= 0.0);
        const bool inB = (db >= 0.0);

        if (inA && inB) {
            out << b;
        } else if (inA && !inB) {
            const double t = da / std::max(1e-9, da - db);
            out << (a + (b - a) * t);
        } else if (!inA && inB) {
            const double t = da / std::max(1e-9, da - db);
            out << (a + (b - a) * t) << b;
        }
    }
    return out;
}

inline bool segmentIntersectsPolygon(const QPointF &a, const QPointF &b, const QPolygonF &poly)
{
    if (poly.containsPoint(a, Qt::OddEvenFill) || poly.containsPoint(b, Qt::OddEvenFill)) return true;
    const QLineF cut(a, b);
    const int n = poly.size();
    for (int i = 0; i < n; ++i) {
        const QLineF edge(poly[i], poly[(i + 1) % n]);
        QPointF inter;
        if (cut.intersects(edge, &inter) == QLineF::BoundedIntersection) return true;
    }
    return false;
}

class PanelKnifeWidget : public QWidget
{
public:
    std::vector<QPolygonF> panels;
    QPointF cutA, cutB;
    bool cutting = false;
    double gutterPx = 18.0;
    int borderPx = 4;
    QRectF pageRect;

    explicit PanelKnifeWidget(double aspect = 0.72, QWidget *parent = nullptr) : QWidget(parent) {
        const double safeAsp = std::max(0.35, std::min(2.2, aspect));
        const double h = 440.0;
        const double w = std::min(620.0, std::max(240.0, h * safeAsp));
        pageRect = QRectF(16.0, 16.0, w, h);
        setFixedSize(static_cast<int>(w + 32.0), static_cast<int>(h + 32.0));
        setCursor(Qt::CrossCursor);
        resetPage();
    }

    void resetPage() {
        panels.clear();
        const QRectF r = pageRect.adjusted(18, 18, -18, -18);
        QPolygonF full;
        full << r.topLeft() << r.topRight() << r.bottomRight() << r.bottomLeft();
        panels.push_back(full);
        update();
    }

    void applyKnifeCut(const QPointF &a, const QPointF &b) {
        QPointF dir = b - a;
        const double len = std::hypot(dir.x(), dir.y());
        if (len < 15.0) return;
        dir /= len;
        const QPointF nrm(-dir.y(), dir.x());
        const double halfG = gutterPx * 0.5;

        std::vector<QPolygonF> next;
        for (const QPolygonF &p : panels) {
            // Exact segment-polygon intersection test so only panels actually crossed are divided!
            if (!segmentIntersectsPolygon(a, b, p)) {
                next.push_back(p);
                continue;
            }
            QPolygonF side1 = clipPolygonHalfPlane(p, a, nrm, halfG);
            QPolygonF side2 = clipPolygonHalfPlane(p, a, -nrm, halfG);
            if (side1.size() >= 3 && side2.size() >= 3) {
                next.push_back(side1);
                next.push_back(side2);
            } else {
                next.push_back(p);
            }
        }
        panels = std::move(next);
        update();
    }

    QString exportPanelsToSvg(int targetW, int targetH) const {
        const double sx = static_cast<double>(targetW) / std::max(1.0, pageRect.width());
        const double sy = static_cast<double>(targetH) / std::max(1.0, pageRect.height());
        const double bw = std::max(2.0, borderPx * (sx + sy) * 0.5);
        QString svg = QStringLiteral("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%1\" height=\"%2\" viewBox=\"0 0 %1 %2\">").arg(targetW).arg(targetH);
        for (const QPolygonF &p : panels) {
            QString pts;
            for (const QPointF &v : p) {
                pts += QStringLiteral("%1,%2 ").arg((v.x() - pageRect.left()) * sx, 0, 'f', 1).arg((v.y() - pageRect.top()) * sy, 0, 'f', 1);
            }
            svg += QStringLiteral("<polygon points=\"%1\" fill=\"none\" stroke=\"#000000\" stroke-width=\"%2\" stroke-linejoin=\"miter\"/>").arg(pts.trimmed()).arg(bw, 0, 'f', 1);
        }
        svg += QStringLiteral("</svg>");
        return svg;
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor(36, 40, 48));
        p.fillRect(pageRect, Qt::white);
        p.setRenderHint(QPainter::Antialiasing, true);

        p.setBrush(QColor(246, 249, 255));
        p.setPen(QPen(Qt::black, borderPx));
        for (int i = 0; i < static_cast<int>(panels.size()); ++i) {
            p.drawPolygon(panels[i]);
            p.setPen(QColor(130, 145, 170));
            p.drawText(panels[i].boundingRect(), Qt::AlignCenter, QString::number(i + 1));
            p.setPen(QPen(Qt::black, borderPx));
        }

        if (cutting) {
            p.setPen(QPen(QColor(235, 68, 84), 2.5, Qt::DashLine));
            p.drawLine(cutA, cutB);
        }
    }
    void mousePressEvent(QMouseEvent *e) override { if (e->button() == Qt::LeftButton) { cutting = true; cutA = cutB = e->localPos(); update(); } }
    void mouseMoveEvent(QMouseEvent *e) override  { if (cutting) { cutB = e->localPos(); update(); } }
    void mouseReleaseEvent(QMouseEvent *) override { if (cutting) { cutting = false; applyKnifeCut(cutA, cutB); } }
};

inline void openPanelKnifeDialog(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image()) {
        QMessageBox::information(win, QStringLiteral("Cuchilla de Viñetas — Marina Studio"),
                                 QStringLiteral("Abre o crea primero un documento para crear viñetas SVG."));
        return;
    }
    const double asp = static_cast<double>(vm->image()->width()) / std::max(1, vm->image()->height());
    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Cuchilla Interactiva de Viñetas (Divide Frame Border) — Marina Studio"));
    auto *lay = new QVBoxLayout(&dlg);
    lay->addWidget(new QLabel(QStringLiteral("Arrastra líneas rectas o diagonales para cortar viñetas con medianil exacto:"), &dlg));

    auto *bar = new QHBoxLayout();
    auto *spGut = new QSpinBox(&dlg); spGut->setRange(4, 60); spGut->setValue(18); spGut->setPrefix(QStringLiteral("Medianil: "));
    auto *spBrd = new QSpinBox(&dlg); spBrd->setRange(1, 14); spBrd->setValue(4);  spBrd->setPrefix(QStringLiteral("Borde: "));
    auto *bReset = new QPushButton(QStringLiteral("Reiniciar"), &dlg);
    auto *bApply = new QPushButton(QStringLiteral("✓ Crear Viñetas SVG Editables"), &dlg);
    bApply->setStyleSheet(QStringLiteral("background:#3a608a; color:#fff; font-weight:600; padding:5px 10px;"));
    bar->addWidget(spGut); bar->addWidget(spBrd); bar->addWidget(bReset); bar->addWidget(bApply, 1);
    lay->addLayout(bar);

    auto *kw = new PanelKnifeWidget(asp, &dlg);
    lay->addWidget(kw, 0, Qt::AlignCenter);

    QObject::connect(spGut, QOverload<int>::of(&QSpinBox::valueChanged), &dlg, [kw](int v) { kw->gutterPx = v; });
    QObject::connect(spBrd, QOverload<int>::of(&QSpinBox::valueChanged), &dlg, [kw](int v) { kw->borderPx = v; kw->update(); });
    QObject::connect(bReset, &QPushButton::clicked, &dlg, [kw]() { kw->resetPage(); });
    QObject::connect(bApply, &QPushButton::clicked, &dlg, [&]() {
        const QString svg = kw->exportPanelsToSvg(vm->image()->width(), vm->image()->height());
        MarinaComicStudio::addSvgAsVectorLayer(vm, svg, QStringLiteral("Viñetas Cuchilla (SVG)"));
        dlg.accept();
    });
    dlg.exec();
}

// ============================================================================
// 2. Story Script Importer -> Auto-Distribute Speech Balloons on Page
// ============================================================================
inline void openStoryScriptImporterDialog(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image()) {
        QMessageBox::information(win, QStringLiteral("Guion → Globos — Marina Studio"),
                                 QStringLiteral("Abre o crea primero un documento para distribuir los globos."));
        return;
    }
    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Guion de Página → Globos Automáticos — Marina Studio"));
    dlg.resize(480, 420);
    auto *lay = new QVBoxLayout(&dlg);
    lay->addWidget(new QLabel(QStringLiteral("Escribe cada diálogo en una línea separada (se crearán y distribuirán automáticamente en tu página):"), &dlg));

    auto *ed = new QPlainTextEdit(&dlg);
    ed->setPlainText(QStringLiteral("¡Por fin llegamos!\n¿Estás seguro de entrar aquí?\nNo hay vuelta atrás...\n¡Vamos!"));
    lay->addWidget(ed, 1);

    auto *row = new QHBoxLayout();
    auto *chkVert = new QCheckBox(QStringLiteral("Texto Vertical Manga"), &dlg);
    auto *spFont  = new QSpinBox(&dlg); spFont->setRange(12, 56); spFont->setValue(24); spFont->setPrefix(QStringLiteral("Letra: "));
    row->addWidget(chkVert, 1); row->addWidget(spFont);
    lay->addLayout(row);

    auto *btnGo = new QPushButton(QStringLiteral("✦ Generar Todos los Globos en la Página"), &dlg);
    btnGo->setStyleSheet(QStringLiteral("background:#3a608a; color:#fff; font-weight:600; padding:7px;"));
    lay->addWidget(btnGo);

    QObject::connect(btnGo, &QPushButton::clicked, &dlg, [&]() {
        const QStringList lines = ed->toPlainText().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        if (lines.isEmpty()) return;
        const QSize sz = vm->image()->size();
        QImage out(sz, QImage::Format_ARGB32);
        out.fill(Qt::transparent);
        QPainter p(&out);
        const int n = lines.size();
        for (int i = 0; i < n; ++i) {
            QImage b = MarinaSmartBalloonsCam::renderSmartBalloon(lines[i].trimmed(), 0, chkVert->isChecked(), spFont->value(), (i % 2 == 0) ? 1 : 2, 4);
            // Distribute right-to-left top-to-bottom (classic manga reading flow)
            const int x = (i % 2 == 0) ? std::max(20, sz.width() - b.width() - 60) : 60;
            const int y = std::max(20, (i * (sz.height() - b.height() - 80)) / std::max(1, n - 1) + 40);
            p.drawImage(x, y, b);
        }
        p.end();
        MarinaComicStudio::addQImageAsNewLayer(vm, out, QStringLiteral("Globos de Guion"));
        dlg.accept();
    });
    dlg.exec();
}

// ============================================================================
// 3. 3D Book Binding Preview (Interactive 3D Manga/Comic Book Flipper)
// ============================================================================
inline void show3DBookBindingPreview(QWidget *parent, const QString &title, const QString &folder, const QStringList &pages, bool rtl)
{
    if (pages.isEmpty()) return;
    QDialog dlg(parent);
    dlg.setWindowTitle(QStringLiteral("Vista Previa de Encuadernado 3D — %1").arg(title));
    dlg.resize(820, 560);
    auto *lay = new QVBoxLayout(&dlg);

    auto *view = new QLabel(&dlg);
    view->setAlignment(Qt::AlignCenter);
    view->setStyleSheet(QStringLiteral("background:#1a1d24; border-radius:8px;"));
    lay->addWidget(view, 1);

    auto *nav = new QHBoxLayout();
    auto *bPrev = new QPushButton(QStringLiteral("◀ Pasar Página"), &dlg);
    auto *lbl   = new QLabel(&dlg); lbl->setAlignment(Qt::AlignCenter);
    auto *bNext = new QPushButton(QStringLiteral("Siguiente Página ▶"), &dlg);
    nav->addWidget(bPrev); nav->addWidget(lbl, 1); nav->addWidget(bNext);
    lay->addLayout(nav);

    int spread = 0;
    auto render3DBook = [&]() {
        const int W = 780, H = 480;
        QImage frame(W, H, QImage::Format_RGB32);
        frame.fill(QColor(26, 29, 36));
        QPainter p(&frame);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);

        // Book desk shadow + page stack thickness edges
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(10, 12, 16, 175));
        p.drawRoundedRect(QRect(64, 46, W - 120, H - 64), 8, 8);
        p.setBrush(QColor(218, 214, 206));
        p.drawRect(QRect(56, 36, W - 112, H - 70));

        const int p1 = spread * 2, p2 = p1 + 1;
        QImage im1 = (p1 < pages.size()) ? QImage(folder + QLatin1Char('/') + pages[p1]) : QImage();
        QImage im2 = (p2 < pages.size()) ? QImage(folder + QLatin1Char('/') + pages[p2]) : QImage();
        const QImage &leftImg  = rtl ? im2 : im1;
        const QImage &rightImg = rtl ? im1 : im2;

        const QRect leftRc(66, 28, 324, 412);
        const QRect rightRc(390, 28, 324, 412);

        p.fillRect(leftRc, Qt::white);
        p.fillRect(rightRc, Qt::white);
        auto drawCentered = [&](const QRect &rc, const QImage &im) {
            if (im.isNull()) return;
            QImage sc = im.scaled(rc.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
            p.drawImage(rc.x() + (rc.width() - sc.width()) / 2, rc.y() + (rc.height() - sc.height()) / 2, sc);
        };
        drawCentered(leftRc, leftImg);
        drawCentered(rightRc, rightImg);

        // Realistic 3D curved spine gutter shading in the center
        QLinearGradient gL(leftRc.right() - 42, 0, leftRc.right(), 0);
        gL.setColorAt(0.0, QColor(0, 0, 0, 0));
        gL.setColorAt(0.7, QColor(0, 0, 0, 38));
        gL.setColorAt(1.0, QColor(0, 0, 0, 125));
        p.fillRect(QRect(leftRc.right() - 42, leftRc.top(), 42, leftRc.height()), gL);

        QLinearGradient gR(rightRc.left(), 0, rightRc.left() + 42, 0);
        gR.setColorAt(0.0, QColor(0, 0, 0, 115));
        gR.setColorAt(0.3, QColor(0, 0, 0, 32));
        gR.setColorAt(1.0, QColor(0, 0, 0, 0));
        p.fillRect(QRect(rightRc.left(), rightRc.top(), 42, rightRc.height()), gR);

        p.setPen(QPen(QColor(80, 84, 92), 1.5));
        p.drawLine(390, 28, 390, 440);
        p.end();

        view->setPixmap(QPixmap::fromImage(frame));
        lbl->setText(QStringLiteral("Libro 3D — Págs %1–%2 de %3 (%4)")
                         .arg(p1 + 1).arg(std::min(p2 + 1, pages.size())).arg(pages.size())
                         .arg(rtl ? QStringLiteral("Encuadernado Manga Der→Izq") : QStringLiteral("Cómic Izq→Der")));
    };
    render3DBook();

    QObject::connect(bPrev, &QPushButton::clicked, &dlg, [&]() { if (spread > 0) { --spread; render3DBook(); } });
    QObject::connect(bNext, &QPushButton::clicked, &dlg, [&]() { if ((spread + 1) * 2 < pages.size()) { ++spread; render3DBook(); } });
    dlg.exec();
}

// ============================================================================
// 4. Editorial CMYK Gamut-Mapped Proofing Filter (for Print-Safe Color Proofing)
// ============================================================================
inline QImage convertToCmykPrintProof(const QImage &src)
{
    QImage out = src.convertToFormat(QImage::Format_RGB32);
    for (int y = 0; y < out.height(); ++y) {
        QRgb *row = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            QColor col(row[x]);
            int c, m, yk, k;
            col.getCmyk(&c, &m, &yk, &k);
            // Clamp hyper-saturated neon out-of-gamut inks typical of uncoated/coated manga press (TAC <= 300%)
            const int totalInk = c + m + yk + k;
            if (totalInk > 765) {
                const double s = 765.0 / totalInk;
                c = static_cast<int>(c * s); m = static_cast<int>(m * s);
                yk = static_cast<int>(yk * s); k = static_cast<int>(k * s);
            }
            // Paper dot-gain subtle warm lift in deep blacks
            QColor proof = QColor::fromCmyk(c, m, yk, std::min(242, k)).toRgb();
            row[x] = qRgb(std::max(14, proof.red()), std::max(14, proof.green()), std::max(16, proof.blue()));
        }
    }
    return out;
}

} // namespace MarinaComicEditorial

#endif // MARINASTUDIO_COMIC_EDITORIAL_PRO_H
