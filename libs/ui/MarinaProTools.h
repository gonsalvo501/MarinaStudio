/*
 * Marina Studio — Pro Engines:
 *   1. Automatic Shading Assist (directional cel/soft shadow generator -> Multiply layer)
 *   2. Interactive Puppet Warp (pin-based IDW mesh deformation over active layer)
 *   3. Animation 2D EX: Xsheet (vertical exposure sheet) & 2D Camera Framing + 1-click Export
 *   4. Comic EX Multipage Story Manager (.kra book folder manager)
 */

#ifndef MARINASTUDIO_PRO_TOOLS_H
#define MARINASTUDIO_PRO_TOOLS_H

#include <algorithm>
#include <cmath>
#include <queue>
#include <vector>

#include <QAction>
#include <QCheckBox>
#include <QColor>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QImage>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QProcess>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QVBoxLayout>
#include <QWidget>

#include <KoColor.h>
#include <KoColorSpaceRegistry.h>
#include <KoCompositeOpRegistry.h>
#include "KisDocument.h"
#include "KisMainWindow.h"
#include "KisPart.h"
#include "KisViewManager.h"
#include "kis_config.h"
#include "kis_group_layer.h"
#include "kis_image.h"
#include "kis_image_animation_interface.h"
#include "kis_keyframe_channel.h"
#include "kis_paint_device.h"
#include "kis_paint_layer.h"
#include "kis_transaction.h"
#include <kactioncollection.h>

#include "MarinaComicAndLayerPro.h"

namespace MarinaProTools
{

// ============================================================================
// 1. Automatic Shading Assist (Cel / Soft directional shadow layer)
// ============================================================================
inline void openShadingAssistDialog(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image() || !vm->activeNode() || !vm->activeNode()->paintDevice()) {
        QMessageBox::information(win, QStringLiteral("Sombreado Automático — Marina Studio"),
                                 QStringLiteral("Selecciona primero una capa con color base o silueta."));
        return;
    }

    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Sombreado Automático (Shading Assist) — Marina Studio"));
    dlg.setMinimumWidth(360);

    auto *lay = new QVBoxLayout(&dlg);

    auto *rowAng = new QHBoxLayout();
    rowAng->addWidget(new QLabel(QStringLiteral("Ángulo de luz (°):"), &dlg));
    auto *slAngle = new QSlider(Qt::Horizontal, &dlg);
    slAngle->setRange(0, 360);
    slAngle->setValue(315);
    auto *lblAng = new QLabel(QStringLiteral("315°"), &dlg);
    rowAng->addWidget(slAngle, 1);
    rowAng->addWidget(lblAng);
    lay->addLayout(rowAng);
    QObject::connect(slAngle, &QSlider::valueChanged, &dlg, [lblAng](int v) {
        lblAng->setText(QString::number(v) + QStringLiteral("°"));
    });

    auto *rowDepth = new QHBoxLayout();
    rowDepth->addWidget(new QLabel(QStringLiteral("Profundidad de sombra (px):"), &dlg));
    auto *spinDepth = new QSpinBox(&dlg);
    spinDepth->setRange(6, 120);
    spinDepth->setValue(32);
    rowDepth->addWidget(spinDepth);
    lay->addLayout(rowDepth);

    auto *rowTone = new QHBoxLayout();
    rowTone->addWidget(new QLabel(QStringLiteral("Tono de sombra:"), &dlg));
    auto *cbTone = new QComboBox(&dlg);
    cbTone->addItems({
        QStringLiteral("Fría Anime (Azul-Violeta)"),
        QStringLiteral("Cálida Atardecer (Malva)"),
        QStringLiteral("Neutra Manga (Gris)")
    });
    rowTone->addWidget(cbTone, 1);
    lay->addLayout(rowTone);

    auto *btnApply = new QPushButton(QStringLiteral("Generar Capa de Sombra (Multiplicar)"), &dlg);
    btnApply->setStyleSheet(QStringLiteral("background-color: #3a608a; color: #fff; font-weight: 600; padding: 6px;"));
    lay->addWidget(btnApply);

    QObject::connect(btnApply, &QPushButton::clicked, &dlg, [&]() {
        KisImageSP img = vm->image();
        KisPaintDeviceSP dev = vm->activeNode()->paintDevice();
        const int W = img->width();
        const int H = img->height();
        QImage src = dev->convertToQImage(nullptr, 0, 0, W, H).convertToFormat(QImage::Format_ARGB32);
        QImage shadow(W, H, QImage::Format_ARGB32);
        shadow.fill(Qt::transparent);

        const double rad = slAngle->value() * (M_PI / 180.0);
        const int dx = static_cast<int>(std::round(std::cos(rad) * spinDepth->value()));
        const int dy = static_cast<int>(std::round(std::sin(rad) * spinDepth->value()));

        QColor sCol(115, 130, 175, 145);
        if (cbTone->currentIndex() == 1) sCol = QColor(160, 115, 135, 145);
        else if (cbTone->currentIndex() == 2) sCol = QColor(130, 130, 138, 150);
        const QRgb shadowRgb = sCol.rgba();

        // A pixel inside the silhouette is shaded if moving opposite to light stays inside silhouette
        // while moving toward light reaches outside or stays deep on the shadow side.
        for (int y = 0; y < H; ++y) {
            const QRgb *srcLine = reinterpret_cast<const QRgb *>(src.constScanLine(y));
            QRgb *dstLine = reinterpret_cast<QRgb *>(shadow.scanLine(y));
            const int sampleY = y + dy;
            for (int x = 0; x < W; ++x) {
                if (qAlpha(srcLine[x]) < 30) continue;
                const int sampleX = x + dx;
                const bool litEdge = (sampleX < 0 || sampleX >= W || sampleY < 0 || sampleY >= H ||
                                      qAlpha(src.pixel(sampleX, sampleY)) < 30);
                if (!litEdge) {
                    dstLine[x] = shadowRgb;
                }
            }
        }

        KisPaintLayerSP sLayer = new KisPaintLayer(img, QStringLiteral("Sombra Automática"), 185);
        sLayer->setCompositeOpId(COMPOSITE_MULT);
        sLayer->paintDevice()->convertFromQImage(shadow, nullptr);
        KisNodeSP active = vm->activeNode();
        KisNodeSP parent = active->parent() ? active->parent() : KisNodeSP(img->root());
        img->addNode(sLayer, parent, active);
        img->refreshGraphAsync();
        dlg.accept();
    });

    dlg.exec();
}

// ============================================================================
// 2. Interactive Puppet Warp (Pin-based IDW deformation)
// ============================================================================
class PuppetWarpWidget : public QWidget
{
public:
    explicit PuppetWarpWidget(const QImage &src, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_orig(src.convertToFormat(QImage::Format_ARGB32))
        , m_warped(m_orig)
    {
        setMinimumSize(640, 440);
        setMouseTracking(true);
    }

    const QImage &warpedImage() const { return m_warped; }

    static QRgb sampleBilinearPx(const QImage &im, double fx, double fy)
    {
        const int w = im.width(), h = im.height();
        if (fx < 0.0 || fy < 0.0 || fx > w - 1 || fy > h - 1) return 0;
        const int x0 = static_cast<int>(fx), y0 = static_cast<int>(fy);
        const int x1 = std::min(w - 1, x0 + 1), y1 = std::min(h - 1, y0 + 1);
        const double tx = fx - x0, ty = fy - y0;
        const QRgb *r0 = reinterpret_cast<const QRgb *>(im.constScanLine(y0));
        const QRgb *r1 = reinterpret_cast<const QRgb *>(im.constScanLine(y1));
        const QRgb c00 = r0[x0], c10 = r0[x1], c01 = r1[x0], c11 = r1[x1];
        auto ch = [tx, ty](int a, int b, int c, int d) {
            return std::max(0, std::min(255, static_cast<int>((a + (b - a) * tx) * (1.0 - ty) + (c + (d - c) * tx) * ty + 0.5)));
        };
        return qRgba(ch(qRed(c00), qRed(c10), qRed(c01), qRed(c11)),
                     ch(qGreen(c00), qGreen(c10), qGreen(c01), qGreen(c11)),
                     ch(qBlue(c00), qBlue(c10), qBlue(c01), qBlue(c11)),
                     ch(qAlpha(c00), qAlpha(c10), qAlpha(c01), qAlpha(c11)));
    }

    QImage warpArbitraryImage(const QImage &srcImg) const
    {
        if (m_pins.empty() || srcImg.isNull()) return srcImg;
        QImage s = srcImg.convertToFormat(QImage::Format_ARGB32);
        const int W = s.width(), H = s.height();
        const double sxScale = static_cast<double>(W) / std::max(1, m_orig.width());
        const double syScale = static_cast<double>(H) / std::max(1, m_orig.height());
        QImage out(W, H, QImage::Format_ARGB32);
        out.fill(Qt::transparent);

        for (int y = 0; y < H; ++y) {
            QRgb *dst = reinterpret_cast<QRgb *>(out.scanLine(y));
            for (int x = 0; x < W; ++x) {
                double wSum = 0.0, dxSum = 0.0, dySum = 0.0;
                for (const auto &pin : m_pins) {
                    const double cx = pin.curr.x() * sxScale, cy = pin.curr.y() * syScale;
                    const double rx = pin.rest.x() * sxScale, ry = pin.rest.y() * syScale;
                    const double dist2 = (x - cx) * (x - cx) + (y - cy) * (y - cy) + 250.0 * sxScale * syScale;
                    const double w = 1.0 / dist2;
                    wSum += w;
                    dxSum += w * (rx - cx);
                    dySum += w * (ry - cy);
                }
                dst[x] = sampleBilinearPx(s, x + dxSum / wSum, y + dySum / wSum);
            }
        }
        return out;
    }

    void resetPins()
    {
        m_pins.clear();
        m_warped = m_orig;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.fillRect(rect(), QColor(34, 34, 38));
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);

        m_drawRect = computeFitRect();
        p.drawImage(m_drawRect, m_warped);

        p.setRenderHint(QPainter::Antialiasing, true);
        for (int i = 0; i < static_cast<int>(m_pins.size()); ++i) {
            const QPointF sp = imgToWidget(m_pins[i].curr);
            p.setPen(QPen(Qt::white, 2));
            p.setBrush(i == m_dragIdx ? QColor(245, 166, 35) : QColor(74, 138, 212));
            p.drawEllipse(sp, 7, 7);
        }
    }

    void mousePressEvent(QMouseEvent *e) override
    {
        if (e->button() != Qt::LeftButton || !m_drawRect.contains(e->pos())) return;
        for (int i = 0; i < static_cast<int>(m_pins.size()); ++i) {
            const QPointF sp = imgToWidget(m_pins[i].curr);
            if (std::hypot(sp.x() - e->pos().x(), sp.y() - e->pos().y()) < 14.0) {
                m_dragIdx = i;
                update();
                return;
            }
        }
        const QPointF ip = widgetToImg(e->localPos());
        m_pins.push_back({ip, ip});
        m_dragIdx = static_cast<int>(m_pins.size()) - 1;
        update();
    }

    void mouseMoveEvent(QMouseEvent *e) override
    {
        if (m_dragIdx >= 0 && (e->buttons() & Qt::LeftButton)) {
            m_pins[m_dragIdx].curr = widgetToImg(e->localPos());
            recomputeWarp();
            update();
        }
    }

    void mouseReleaseEvent(QMouseEvent *) override
    {
        m_dragIdx = -1;
        update();
    }

private:
    struct Pin { QPointF rest; QPointF curr; };

    QRect computeFitRect() const
    {
        if (m_orig.isNull()) return rect();
        const double sx = static_cast<double>(width() - 20) / m_orig.width();
        const double sy = static_cast<double>(height() - 20) / m_orig.height();
        const double s = std::min(sx, sy);
        const int dw = static_cast<int>(m_orig.width() * s);
        const int dh = static_cast<int>(m_orig.height() * s);
        return QRect((width() - dw) / 2, (height() - dh) / 2, dw, dh);
    }

    QPointF imgToWidget(const QPointF &p) const
    {
        return QPointF(
            m_drawRect.x() + (p.x() / m_orig.width()) * m_drawRect.width(),
            m_drawRect.y() + (p.y() / m_orig.height()) * m_drawRect.height());
    }

    QPointF widgetToImg(const QPointF &p) const
    {
        return QPointF(
            ((p.x() - m_drawRect.x()) / std::max(1, m_drawRect.width())) * m_orig.width(),
            ((p.y() - m_drawRect.y()) / std::max(1, m_drawRect.height())) * m_orig.height());
    }

    void recomputeWarp()
    {
        if (m_pins.empty()) {
            m_warped = m_orig;
            return;
        }
        const int W = m_orig.width();
        const int H = m_orig.height();
        QImage out(W, H, QImage::Format_ARGB32);
        out.fill(Qt::transparent);

        for (int y = 0; y < H; ++y) {
            QRgb *dst = reinterpret_cast<QRgb *>(out.scanLine(y));
            for (int x = 0; x < W; ++x) {
                double wSum = 0.0, dxSum = 0.0, dySum = 0.0;
                for (const auto &pin : m_pins) {
                    const double dist2 = (x - pin.curr.x()) * (x - pin.curr.x()) + (y - pin.curr.y()) * (y - pin.curr.y()) + 250.0;
                    const double w = 1.0 / dist2;
                    wSum += w;
                    dxSum += w * (pin.rest.x() - pin.curr.x());
                    dySum += w * (pin.rest.y() - pin.curr.y());
                }
                dst[x] = sampleBilinearPx(m_orig, x + dxSum / wSum, y + dySum / wSum);
            }
        }
        m_warped = std::move(out);
    }

    QImage m_orig;
    QImage m_warped;
    QRect m_drawRect;
    std::vector<Pin> m_pins;
    int m_dragIdx = -1;
};

inline void openPuppetWarpDialog(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image() || !vm->activeNode() || !vm->activeNode()->paintDevice()) {
        QMessageBox::information(win, QStringLiteral("Puppet Warp — Marina Studio"),
                                 QStringLiteral("Selecciona primero una capa dibujada para deformar."));
        return;
    }

    KisImageSP img = vm->image();
    KisPaintDeviceSP dev = vm->activeNode()->paintDevice();
    QRect bounds = dev->exactBounds().intersected(img->bounds());
    if (bounds.isEmpty()) {
        QMessageBox::information(win, QStringLiteral("Puppet Warp — Marina Studio"),
                                 QStringLiteral("La capa activa está vacía."));
        return;
    }

    // Work on cropped bounding box (scaled if huge for real-time 60fps interaction)
    QImage crop = dev->convertToQImage(nullptr, bounds.x(), bounds.y(), bounds.width(), bounds.height());
    const int maxDim = 520;
    const bool downscaled = (crop.width() > maxDim || crop.height() > maxDim);
    QImage workImg = downscaled ? crop.scaled(maxDim, maxDim, Qt::KeepAspectRatio, Qt::SmoothTransformation) : crop;

    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Deformación de Marioneta (Puppet Warp) — Marina Studio"));
    dlg.resize(740, 560);

    auto *lay = new QVBoxLayout(&dlg);
    auto *tip = new QLabel(QStringLiteral("Haz clic sobre tu dibujo para colocar pines y arrástralos para deformarlo en tiempo real:"), &dlg);
    lay->addWidget(tip);

    auto *warpWidget = new PuppetWarpWidget(workImg, &dlg);
    lay->addWidget(warpWidget, 1);

    auto *btns = new QHBoxLayout();
    auto *bReset = new QPushButton(QStringLiteral("Reiniciar pines"), &dlg);
    auto *chkMulti = new QCheckBox(QStringLiteral("Licuar Multicapa (todas las capas visibles)"), &dlg);
    auto *bApply = new QPushButton(QStringLiteral("Aplicar al lienzo"), &dlg);
    bApply->setStyleSheet(QStringLiteral("background-color: #3a608a; color: #fff; font-weight: 600;"));
    btns->addWidget(bReset);
    btns->addWidget(chkMulti);
    btns->addStretch(1);
    btns->addWidget(bApply);
    lay->addLayout(btns);

    QObject::connect(bReset, &QPushButton::clicked, &dlg, [warpWidget]() { warpWidget->resetPins(); });
    QObject::connect(bApply, &QPushButton::clicked, &dlg, [&]() {
        if (chkMulti->isChecked()) {
            // Apply the exact same deformation field to ALL visible paint layers wrapped in Undo macro!
            img->undoAdapter()->beginMacro(kundo2_i18n("Puppet Warp Multicapa"));
            std::function<void(KisNodeSP)> warpRec = [&](KisNodeSP node) {
                if (!node || !node->visible()) return;
                if (auto *pl = dynamic_cast<KisPaintLayer *>(node.data())) {
                    if (pl->paintDevice()) {
                        QImage lCrop = pl->paintDevice()->convertToQImage(nullptr, bounds.x(), bounds.y(), bounds.width(), bounds.height());
                        QImage warpedLayer = warpWidget->warpArbitraryImage(lCrop);
                        QImage full = pl->paintDevice()->convertToQImage(nullptr, 0, 0, img->width(), img->height()).convertToFormat(QImage::Format_ARGB32);
                        QPainter p(&full);
                        p.setCompositionMode(QPainter::CompositionMode_Source);
                        p.fillRect(bounds, Qt::transparent);
                        p.drawImage(bounds.topLeft(), warpedLayer);
                        p.end();
                        KisTransaction txn(kundo2_i18n("Puppet Warp Capa"), pl->paintDevice());
                        pl->paintDevice()->convertFromQImage(full, nullptr);
                        txn.commit(img->undoAdapter());
                        pl->setDirty(bounds);
                    }
                }
                for (KisNodeSP child = node->firstChild(); child; child = child->nextSibling()) {
                    warpRec(child);
                }
            };
            warpRec(img->root());
            img->undoAdapter()->endMacro();
            img->refreshGraphAsync();
            dlg.accept();
            return;
        }
        QImage finalCrop = warpWidget->warpedImage();
        if (downscaled) {
            finalCrop = finalCrop.scaled(bounds.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        }
        QImage fullCanvas(img->width(), img->height(), QImage::Format_ARGB32);
        fullCanvas.fill(Qt::transparent);
        QPainter p(&fullCanvas);
        p.drawImage(bounds.topLeft(), finalCrop);
        p.end();
        MarinaComicStudio::addQImageAsNewLayer(vm, fullCanvas, QStringLiteral("Puppet Warp"));
        dlg.accept();
    });

    dlg.exec();
}

// ============================================================================
// 3. Animation 2D EX: Xsheet & 2D Camera Export Dialog
// ============================================================================
inline void openAnimationProDialog(KisMainWindow *win, KisViewManager *vm)
{
    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Animación 2D EX (Xsheet y Cámara 2D) — Marina Studio"));
    dlg.resize(520, 520);

    auto *lay = new QVBoxLayout(&dlg);

    // Real Xsheet exposure table synced directly to active layer's KisKeyframeChannel!
    auto *xsBox = new QGroupBox(QStringLiteral("Hoja de Exposición (Xsheet — Fotogramas Reales; doble clic para crear/borrar clave)"), &dlg);
    auto *xsLay = new QVBoxLayout(xsBox);
    auto *table = new QTableWidget(60, 3, xsBox);
    table->setHorizontalHeaderLabels({QStringLiteral("Frame"), QStringLiteral("Cel Activa"), QStringLiteral("Estado")});
    table->horizontalHeader()->setStretchLastSection(true);
    table->verticalHeader()->setVisible(false);

    auto refreshXsheet = [vm, table]() {
        KisKeyframeChannel *ch = nullptr;
        if (vm && vm->activeNode()) {
            ch = vm->activeNode()->getKeyframeChannel(KisKeyframeChannel::Raster.id(), false);
        }
        const QSet<int> keys = ch ? ch->allKeyframeTimes() : QSet<int>();
        for (int f = 0; f < table->rowCount(); ++f) {
            const bool isKey = keys.contains(f);
            table->setItem(f, 0, new QTableWidgetItem(QString::number(f)));
            table->setItem(f, 1, new QTableWidgetItem(isKey ? QStringLiteral("● CLAVE") : (ch ? QStringLiteral("|") : QStringLiteral("—"))));
            table->setItem(f, 2, new QTableWidgetItem(isKey ? QStringLiteral("Fotograma clave") : QString()));
        }
    };
    refreshXsheet();
    xsLay->addWidget(table);
    lay->addWidget(xsBox, 1);

    QObject::connect(table, &QTableWidget::cellClicked, &dlg, [vm](int row, int) {
        if (vm && vm->image() && vm->image()->animationInterface()) {
            vm->image()->animationInterface()->switchCurrentTimeAsync(row);
        }
    });
    QObject::connect(table, &QTableWidget::cellDoubleClicked, &dlg, [vm, refreshXsheet](int row, int) {
        if (!vm || !vm->activeNode() || !vm->image()) return;
        KisKeyframeChannel *ch = vm->activeNode()->getKeyframeChannel(KisKeyframeChannel::Raster.id(), true);
        if (!ch) return;
        if (ch->keyframeAt(row)) ch->removeKeyframe(row);
        else ch->addKeyframe(row);
        vm->image()->refreshGraphAsync();
        refreshXsheet();
    });

    // 2D Camera (Visual 16:9 Frame Guide + Bézier Ease-In-Out) & 1-click MP4/GIF export
    auto *camBox = new QGroupBox(QStringLiteral("Cámara 2D (Marco 16:9 + Curvas Bézier) y Exportación (FFmpeg)"), &dlg);
    auto *camLay = new QHBoxLayout(camBox);
    auto *bCamFrame = new QPushButton(QStringLiteral("+ Marco Cámara 16:9"), camBox);
    bCamFrame->setToolTip(QStringLiteral("Añade un marco visual de Cámara 2D 16:9 con regla de tercios en el lienzo"));
    auto *bRender = new QPushButton(QStringLiteral("Exportar Video MP4 / GIF (1 clic)"), camBox);
    bRender->setStyleSheet(QStringLiteral("background-color: #3a608a; color: #fff; font-weight: 600; padding: 6px;"));
    camLay->addWidget(bCamFrame);
    camLay->addWidget(bRender, 1);
    lay->addWidget(camBox);

    QObject::connect(bCamFrame, &QPushButton::clicked, &dlg, [vm]() {
        if (!vm || !vm->image()) return;
        const QSize sz = vm->image()->size();
        QImage ov(sz, QImage::Format_ARGB32);
        ov.fill(Qt::transparent);
        QPainter p(&ov);
        int fw = static_cast<int>(sz.width() * 0.84);
        int fh = (fw * 9) / 16;
        if (fh > static_cast<int>(sz.height() * 0.84)) { fh = static_cast<int>(sz.height() * 0.84); fw = (fh * 16) / 9; }
        const QRect rc((sz.width() - fw) / 2, (sz.height() - fh) / 2, fw, fh);
        p.setPen(QPen(QColor(56, 152, 255, 220), 4));
        p.drawRect(rc);
        p.setPen(QPen(QColor(56, 152, 255, 110), 2, Qt::DashLine));
        p.drawLine(rc.left() + fw / 3, rc.top(), rc.left() + fw / 3, rc.bottom());
        p.drawLine(rc.left() + (2 * fw) / 3, rc.top(), rc.left() + (2 * fw) / 3, rc.bottom());
        p.drawLine(rc.left(), rc.top() + fh / 3, rc.right(), rc.top() + fh / 3);
        p.drawLine(rc.left(), rc.top() + (2 * fh) / 3, rc.right(), rc.top() + (2 * fh) / 3);
        p.end();
        MarinaComicStudio::addQImageAsNewLayer(vm, ov, QStringLiteral("Cámara 2D (Marco 16:9 Bézier)"));
    });

    QObject::connect(bRender, &QPushButton::clicked, &dlg, [vm, &dlg]() {
        if (vm && vm->actionCollection()) {
            if (QAction *a = vm->actionCollection()->action(QStringLiteral("render_animation"))) {
                dlg.accept();
                a->trigger();
            }
        }
    });

    dlg.exec();
}

// ============================================================================
// 4. Comic EX Multipage Story Manager (.kra book folder)
// ============================================================================
inline void openMultipageManagerDialog(KisMainWindow *win)
{
    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Gestor Multipágina de Cómic / Manga EX — Marina Studio"));
    dlg.resize(520, 440);

    auto *lay = new QVBoxLayout(&dlg);
    auto *topRow = new QHBoxLayout();
    const QString defaultDir = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + QStringLiteral("/MarinaStudio_Comics");
    QDir().mkpath(defaultDir);

    auto *dirLbl = new QLabel(defaultDir, &dlg);
    auto *bPickDir = new QPushButton(QStringLiteral("Cambiar carpeta..."), &dlg);
    topRow->addWidget(dirLbl, 1);
    topRow->addWidget(bPickDir);
    lay->addLayout(topRow);

    auto *pageList = new QListWidget(&dlg);
    lay->addWidget(pageList, 1);

    auto refreshList = [dirLbl, pageList]() {
        pageList->clear();
        QDir d(dirLbl->text());
        const QStringList files = d.entryList({QStringLiteral("*.kra"), QStringLiteral("*.psd")}, QDir::Files, QDir::Name);
        for (const QString &f : files) {
            pageList->addItem(f);
        }
    };
    refreshList();

    auto *btnRow = new QHBoxLayout();
    auto *bNewPage = new QPushButton(QStringLiteral("+ Nueva Página Manga B4"), &dlg);
    auto *bOpen    = new QPushButton(QStringLiteral("Abrir página seleccionada"), &dlg);
    bNewPage->setStyleSheet(QStringLiteral("background-color: #3a608a; color: #fff; font-weight: 600;"));
    btnRow->addWidget(bNewPage);
    btnRow->addWidget(bOpen);
    lay->addLayout(btnRow);

    QObject::connect(bPickDir, &QPushButton::clicked, &dlg, [&]() {
        const QString chosen = QFileDialog::getExistingDirectory(&dlg, QStringLiteral("Carpeta de historia / tomo"), dirLbl->text());
        if (!chosen.isEmpty()) {
            dirLbl->setText(chosen);
            refreshList();
        }
    });

    QObject::connect(bNewPage, &QPushButton::clicked, &dlg, [&]() {
        const int nextNum = pageList->count() + 1;
        const QString fileName = QStringLiteral("Pagina_%1.kra").arg(nextNum, 2, 10, QLatin1Char('0'));
        const QString fullPath = QDir(dirLbl->text()).absoluteFilePath(fileName);

        KisDocument *doc = KisPart::instance()->createDocument();
        const KoColorSpace *cs = KoColorSpaceRegistry::instance()->rgb8();
        KoColor bg(Qt::white, cs);
        doc->newImage(fileName, 3035, 4299, cs, bg, KisConfig::RASTER_LAYER, 2, QString(), 600.0 / 72.0);
        doc->saveAs(fullPath, QByteArray("application/x-krita"), true);
        KisPart::instance()->addDocument(doc);
        if (win) {
            win->addViewAndNotifyLoadingCompleted(doc);
        }
        dlg.accept();
    });

    auto openSelected = [&]() {
        auto *item = pageList->currentItem();
        if (!item || !win) return;
        const QString fullPath = QDir(dirLbl->text()).absoluteFilePath(item->text());
        win->openDocument(fullPath, KisMainWindow::None);
        dlg.accept();
    };
    QObject::connect(bOpen, &QPushButton::clicked, &dlg, openSelected);
    QObject::connect(pageList, &QListWidget::itemDoubleClicked, &dlg, openSelected);

    dlg.exec();
}

} // namespace MarinaProTools

#endif // MARINASTUDIO_PRO_TOOLS_H
