/*
 * Marina Studio — Non-Destructive Real-Time Manga Tone (Halftone) Engine (v2.1.0)
 * Equivalent to Clip Studio Paint's Layer Property -> Tone effect:
 *   - Paint freely with any grayscale brush or gradient on the source layer
 *   - Non-destructively converts luminance + alpha to crisp halftone manga screentones
 *   - Live adjustable Frequency (LPI), Angle (0..90 deg), and Dot Pattern (Circle, Line, Cross, Noise)
 */

#ifndef MARINASTUDIO_LIVE_TONE_H
#define MARINASTUDIO_LIVE_TONE_H

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <QComboBox>
#include <QDialog>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

#include "KisMainWindow.h"
#include "KisViewManager.h"
#include "kis_image.h"
#include "kis_node_manager.h"
#include "kis_paint_device.h"
#include "kis_paint_layer.h"

namespace MarinaLiveTone
{

enum class TonePattern : int {
    Dots = 0,
    Lines = 1,
    Crosshatch = 2,
    Noise = 3
};

inline QImage renderHalftoneFromGrayscale(const QImage &src, int cellPx, float angleDeg, TonePattern pat)
{
    const int w = src.width();
    const int h = src.height();
    QImage out(w, h, QImage::Format_ARGB32);
    out.fill(Qt::transparent);
    if (w <= 0 || h <= 0) return out;

    const float rad = angleDeg * (3.14159265f / 180.0f);
    const float ca = std::cos(rad), sa = std::sin(rad);
    const float invCell = 1.0f / static_cast<float>(std::max(3, cellPx));

    for (int y = 0; y < h; ++y) {
        const QRgb *sRow = reinterpret_cast<const QRgb *>(src.constScanLine(y));
        QRgb *dRow = reinterpret_cast<QRgb *>(out.scanLine(y));
        const float fy = static_cast<float>(y);

        for (int x = 0; x < w; ++x) {
            const QRgb px = sRow[x];
            const int alpha = qAlpha(px);
            if (alpha < 6) continue;

            // Darkness 0.0 (white/transparent) .. 1.0 (solid black)
            const float lum = static_cast<float>(qGray(px)) / 255.0f;
            const float darkness = (1.0f - lum) * (static_cast<float>(alpha) / 255.0f);
            if (darkness < 0.02f) continue;

            const float fx = static_cast<float>(x);
            const float u = (fx * ca + fy * sa) * invCell;
            const float v = (-fx * sa + fy * ca) * invCell;
            const float fu = u - std::floor(u) - 0.5f; // [-0.5, 0.5]
            const float fv = v - std::floor(v) - 0.5f;

            bool ink = false;
            if (pat == TonePattern::Dots) {
                const float r2 = fu * fu + fv * fv;
                // Area of circle = darkness -> radius = sqrt(darkness / pi)
                const float maxR2 = darkness * 0.48f;
                ink = (r2 <= maxR2);
            } else if (pat == TonePattern::Lines) {
                ink = (std::fabs(fv) <= darkness * 0.50f);
            } else if (pat == TonePattern::Crosshatch) {
                const float thr = darkness * 0.36f;
                ink = (std::fabs(fu) <= thr || std::fabs(fv) <= thr);
            } else {
                // Fine deterministic manga sand/noise grain
                const uint32_t hval = (static_cast<uint32_t>(x * 374761393u + y * 668265263u) ^ (x * y * 127u));
                const float rnd = static_cast<float>((hval >> 8) & 0xFFFFu) / 65535.0f;
                ink = (rnd < darkness);
            }

            if (ink) {
                dRow[x] = qRgba(16, 18, 24, 255);
            }
        }
    }
    return out;
}

inline void openLiveToneDialog(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image() || !vm->activeNode() || !vm->activeNode()->paintDevice()) {
        QMessageBox::information(win, QStringLiteral("Trama Manga en Vivo — Marina Studio"),
                                 QStringLiteral("Selecciona una capa con sombreado en grises para convertirla en Trama Manga no destructiva."));
        return;
    }

    KisImageSP img = vm->image();
    KisNodeSP srcNode = vm->activeNode();
    const QRect bounds = img->bounds();
    QImage srcGray = srcNode->paintDevice()->convertToQImage(nullptr, bounds.x(), bounds.y(), bounds.width(), bounds.height()).convertToFormat(QImage::Format_ARGB32);

    // Create or reuse paired non-destructive output tone layer above source layer
    const QString toneName = srcNode->name() + QStringLiteral(" [Trama En Vivo]");
    KisPaintLayerSP toneLayer;
    bool createdNew = false;
    if (srcNode->parent()) {
        for (KisNodeSP ch = srcNode->parent()->firstChild(); ch; ch = ch->nextSibling()) {
            if (ch->name() == toneName) {
                toneLayer = dynamic_cast<KisPaintLayer *>(ch.data());
                break;
            }
        }
    }
    if (!toneLayer) {
        toneLayer = new KisPaintLayer(img, toneName, OPACITY_OPAQUE_U8);
        img->addNode(toneLayer, srcNode->parent(), srcNode);
        createdNew = true;
    }

    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Trama Manga No Destructiva (Tone) — Marina Studio"));
    dlg.setMinimumWidth(380);
    auto *lay = new QVBoxLayout(&dlg);

    auto *lblInfo = new QLabel(QStringLiteral("Capa fuente intacta: <b>%1</b><br>Ajusta frecuencia (LPI), ángulo y forma (con debounce rápido):").arg(srcNode->name()), &dlg);
    lblInfo->setWordWrap(true);
    lay->addWidget(lblInfo);

    auto *rowCell = new QHBoxLayout();
    rowCell->addWidget(new QLabel(QStringLiteral("Tamaño celda (px):"), &dlg));
    auto *slCell = new QSlider(Qt::Horizontal, &dlg);
    slCell->setRange(4, 24);
    slCell->setValue(8);
    auto *lblCell = new QLabel(QStringLiteral("8 px"), &dlg);
    rowCell->addWidget(slCell, 1); rowCell->addWidget(lblCell);
    lay->addLayout(rowCell);

    auto *rowAng = new QHBoxLayout();
    rowAng->addWidget(new QLabel(QStringLiteral("Ángulo (°):"), &dlg));
    auto *slAng = new QSlider(Qt::Horizontal, &dlg);
    slAng->setRange(0, 90);
    slAng->setValue(45);
    auto *lblAng = new QLabel(QStringLiteral("45°"), &dlg);
    rowAng->addWidget(slAng, 1); rowAng->addWidget(lblAng);
    lay->addLayout(rowAng);

    auto *rowPat = new QHBoxLayout();
    rowPat->addWidget(new QLabel(QStringLiteral("Forma:"), &dlg));
    auto *cbPat = new QComboBox(&dlg);
    cbPat->addItems({QStringLiteral("Puntos Circulares (Manga)"), QStringLiteral("Líneas Paralelas"), QStringLiteral("Cruzado (Crosshatch)"), QStringLiteral("Ruido / Arena")});
    rowPat->addWidget(cbPat, 1);
    lay->addLayout(rowPat);

    auto updateToneLayer = [&]() {
        const int cell = slCell->value();
        const int ang = slAng->value();
        const auto pat = static_cast<TonePattern>(cbPat->currentIndex());
        lblCell->setText(QStringLiteral("%1 px").arg(cell));
        lblAng->setText(QStringLiteral("%1°").arg(ang));
        QImage ht = renderHalftoneFromGrayscale(srcGray, cell, static_cast<float>(ang), pat);
        toneLayer->paintDevice()->clear();
        toneLayer->paintDevice()->convertFromQImage(ht, nullptr, 0, 0);
        toneLayer->setDirty(bounds);
        img->refreshGraphAsync();
    };

    auto *debounce = new QTimer(&dlg);
    debounce->setSingleShot(true);
    debounce->setInterval(120);
    QObject::connect(debounce, &QTimer::timeout, &dlg, updateToneLayer);

    auto scheduleUpdate = [debounce, lblCell, lblAng, slCell, slAng]() {
        lblCell->setText(QStringLiteral("%1 px").arg(slCell->value()));
        lblAng->setText(QStringLiteral("%1°").arg(slAng->value()));
        debounce->start();
    };

    QObject::connect(slCell, &QSlider::valueChanged, &dlg, [scheduleUpdate](int) { scheduleUpdate(); });
    QObject::connect(slAng,  &QSlider::valueChanged, &dlg, [scheduleUpdate](int) { scheduleUpdate(); });
    QObject::connect(cbPat, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [scheduleUpdate](int) { scheduleUpdate(); });

    auto *btnRow = new QHBoxLayout();
    auto *btnReload = new QPushButton(QStringLiteral("↻ Releer Capa"), &dlg);
    auto *btnCancel = new QPushButton(QStringLiteral("Cancelar"), &dlg);
    auto *btnOk = new QPushButton(QStringLiteral("✓ Aplicar Trama"), &dlg);
    btnOk->setStyleSheet(QStringLiteral("background:#3a608a; color:#fff; font-weight:600; padding:6px 10px;"));
    btnRow->addWidget(btnReload); btnRow->addWidget(btnCancel); btnRow->addWidget(btnOk, 1);
    lay->addLayout(btnRow);

    QObject::connect(btnReload, &QPushButton::clicked, &dlg, [&]() {
        if (srcNode && srcNode->paintDevice()) {
            srcGray = srcNode->paintDevice()->convertToQImage(nullptr, bounds.x(), bounds.y(), bounds.width(), bounds.height()).convertToFormat(QImage::Format_ARGB32);
            updateToneLayer();
        }
    });
    QObject::connect(btnOk, &QPushButton::clicked, &dlg, &QDialog::accept);
    QObject::connect(btnCancel, &QPushButton::clicked, &dlg, &QDialog::reject);

    updateToneLayer();
    if (dlg.exec() != QDialog::Accepted && createdNew && toneLayer && toneLayer->parent()) {
        img->removeNode(toneLayer);
        img->refreshGraphAsync();
    }
}

} // namespace MarinaLiveTone

#endif // MARINASTUDIO_LIVE_TONE_H
