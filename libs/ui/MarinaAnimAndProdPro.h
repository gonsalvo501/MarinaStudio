/*
 * Marina Studio — Animation EX & Productivity Pro Suite (v2.9.0)
 *   1. Background Canvas Timelapse Recorder (zero UI clutter, MP4 15s/30s/60s, Original / 1:1 / 9:16)
 *   2. Color Match (True CIE L*a*b* Reinhard Perceptual Color & Mood Transfer with Live Preview + Strength)
 *   3. Search Layer (Instant filter by name + type: Paint, Vector, Group, Hidden, Locked)
 *   4. Animation Light Table (Non-consecutive keyframe translucent blue/red overlay with offset & rotation)
 *   5. 4-Mode Bilinear Liquify (Push, Bloat, Pinch, Swirl) & Configurable Mesh Warp (3x3 / 5x5 / 8x8 / 10x10)
 *   6. Simple Minimalist Mode (safe CSP layout restore) & Wi-Fi Mobile Companion Server (QTcpServer port 8787)
 */

#ifndef MARINASTUDIO_ANIM_AND_PROD_PRO_H
#define MARINASTUDIO_ANIM_AND_PROD_PRO_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <vector>

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDialog>
#include <QDir>
#include <QDockWidget>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHostAddress>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMouseEvent>
#include <QNetworkInterface>
#include <QPainter>
#include <QPen>
#include <QPointer>
#include <QPointF>
#include <QProcess>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSet>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUuid>
#include <QVBoxLayout>
#include <QWidget>
#include <QtConcurrent>

#include <KoCanvasResourceProvider.h>
#include <KoColor.h>
#include <KoColorSpaceRegistry.h>
#include <KoToolManager.h>
#include <kactioncollection.h>

#include "KisMainWindow.h"
#include "KisPart.h"
#include "KisViewManager.h"
#include "MarinaComicAndLayerPro.h"
#include "flake/kis_shape_layer.h"
#include "kis_group_layer.h"
#include "kis_image.h"
#include "kis_image_animation_interface.h"
#include "kis_node_manager.h"
#include "kis_paint_device.h"
#include "kis_paint_layer.h"

namespace MarinaAnimProdPro
{

// Helper: smooth bilinear pixel sampling for Liquify and Mesh Warp
inline QRgb sampleBilinear(const QImage &im, double fx, double fy)
{
    const int w = im.width(), h = im.height();
    if (w <= 0 || h <= 0) return 0;
    fx = std::max(0.0, std::min(static_cast<double>(w - 1), fx));
    fy = std::max(0.0, std::min(static_cast<double>(h - 1), fy));
    const int x0 = static_cast<int>(fx);
    const int y0 = static_cast<int>(fy);
    const int x1 = std::min(w - 1, x0 + 1);
    const int y1 = std::min(h - 1, y0 + 1);
    const double tx = fx - x0;
    const double ty = fy - y0;

    const QRgb *r0 = reinterpret_cast<const QRgb *>(im.constScanLine(y0));
    const QRgb *r1 = reinterpret_cast<const QRgb *>(im.constScanLine(y1));
    const QRgb c00 = r0[x0], c10 = r0[x1], c01 = r1[x0], c11 = r1[x1];

    auto lerpCh = [tx, ty](int v00, int v10, int v01, int v11) -> int {
        const double top = v00 + (v10 - v00) * tx;
        const double bot = v01 + (v11 - v01) * tx;
        return std::max(0, std::min(255, static_cast<int>(top + (bot - top) * ty + 0.5)));
    };
    return qRgba(
        lerpCh(qRed(c00),   qRed(c10),   qRed(c01),   qRed(c11)),
        lerpCh(qGreen(c00), qGreen(c10), qGreen(c01), qGreen(c11)),
        lerpCh(qBlue(c00),  qBlue(c10),  qBlue(c01),  qBlue(c11)),
        lerpCh(qAlpha(c00), qAlpha(c10), qAlpha(c01), qAlpha(c11)));
}

// ============================================================================
// 1. Background Canvas Timelapse Recorder & Social MP4 Exporter (15s/30s/60s)
// ============================================================================
struct TimelapseSession {
    bool recording = false;
    QString folder;
    int frameCount = 0;
    QByteArray lastHash;
    QPointer<QTimer> timer;
};

inline TimelapseSession &timelapseState()
{
    static TimelapseSession s;
    return s;
}

inline void openTimelapseDialog(KisMainWindow *win, KisViewManager *vm)
{
    auto &st = timelapseState();
    if (st.folder.isEmpty()) {
        // Unique per-session subfolder prevents mixing stale frames from previous runs
        st.folder = QStandardPaths::writableLocation(QStandardPaths::TempLocation)
                  + QStringLiteral("/marina_timelapse_")
                  + QUuid::createUuid().toString(QUuid::Id128).left(10);
        QDir().mkpath(st.folder);
    }
    if (!st.timer && win) {
        st.timer = new QTimer(win);
        st.timer->setInterval(2200);
        QPointer<KisViewManager> safeVm(vm);
        QObject::connect(st.timer, &QTimer::timeout, win, [safeVm]() {
            auto &s = timelapseState();
            KisMainWindow *curWin = KisPart::instance() ? KisPart::instance()->currentMainwindow() : nullptr;
            KisViewManager *activeVm = (curWin && curWin->viewManager()) ? curWin->viewManager() : safeVm.data();
            if (!s.recording || !activeVm || !activeVm->image() || !activeVm->image()->projection()) return;
            QImage fullSnap = activeVm->image()->projection()->convertToQImage(nullptr, activeVm->image()->bounds());
            if (fullSnap.isNull()) return;

            // Hash a FULL 128x128 RGB888 downscale (49KB = covers 100% of the canvas reliably!)
            QImage thumb = fullSnap.scaled(128, 128, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                                   .convertToFormat(QImage::Format_RGB888);
            QByteArray hash = QCryptographicHash::hash(
                QByteArray::fromRawData(reinterpret_cast<const char *>(thumb.constBits()),
                                        static_cast<int>(thumb.sizeInBytes())),
                QCryptographicHash::Md5);
            if (hash == s.lastHash) return; // Skip idle identical frames
            s.lastHash = hash;
            const int frameIdx = ++s.frameCount;
            const QString outFile = QStringLiteral("%1/tl_%2.png").arg(s.folder).arg(frameIdx, 5, 10, QLatin1Char('0'));
            // Offload heavy 1080p scale + PNG encode off the UI thread so drawing never stutters!
            QtConcurrent::run([fullSnap, outFile]() {
                QImage hd = fullSnap.scaled(1080, 1080, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                                    .convertToFormat(QImage::Format_RGB888);
                hd.save(outFile, "PNG");
            });
        });
    }

    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Grabación Timelapse Automática (Sin Interfaz) — Marina Studio"));
    dlg.setMinimumWidth(440);
    auto *lay = new QVBoxLayout(&dlg);

    auto *lblStatus = new QLabel(
        st.recording
            ? QStringLiteral("● GRABANDO en segundo plano (%1 capturas limpias del lienzo)").arg(st.frameCount)
            : QStringLiteral("Detenido (%1 capturas acumuladas en esta sesión)").arg(st.frameCount),
        &dlg);
    lblStatus->setStyleSheet(QStringLiteral("font-weight:600;"));
    lay->addWidget(lblStatus);

    auto *lblHint = new QLabel(
        QStringLiteral("Captura solo el lienzo final cada 2.2 s ignorando pausas y sin grabar menús ni zoom."),
        &dlg);
    lblHint->setWordWrap(true);
    lblHint->setStyleSheet(QStringLiteral("color:#a6b2c2; font-size:10px;"));
    lay->addWidget(lblHint);

    auto *rowRec = new QHBoxLayout();
    auto *bToggle = new QPushButton(st.recording ? QStringLiteral("⏹ Pausar Grabación") : QStringLiteral("● Iniciar Grabación Timelapse"), &dlg);
    auto *bClear  = new QPushButton(QStringLiteral("Reiniciar Sesión"), &dlg);
    rowRec->addWidget(bToggle, 1); rowRec->addWidget(bClear);
    lay->addLayout(rowRec);

    auto *rowExp = new QHBoxLayout();
    auto *cbDur = new QComboBox(&dlg);
    cbDur->addItems({QStringLiteral("15 segundos"), QStringLiteral("30 segundos"), QStringLiteral("60 segundos")});
    auto *cbRatio = new QComboBox(&dlg);
    cbRatio->addItems({QStringLiteral("Original (1080p)"), QStringLiteral("1:1 Cuadrado (Instagram)"), QStringLiteral("9:16 Vertical (TikTok/Reels)")});
    rowExp->addWidget(cbDur, 1); rowExp->addWidget(cbRatio, 1);
    lay->addLayout(rowExp);

    auto *bExport = new QPushButton(QStringLiteral("🎬 Exportar Video Timelapse MP4 (FFmpeg)"), &dlg);
    bExport->setStyleSheet(QStringLiteral("background:#3a608a; color:#fff; font-weight:600; padding:7px;"));
    lay->addWidget(bExport);

    QObject::connect(bToggle, &QPushButton::clicked, &dlg, [bToggle, lblStatus]() {
        auto &s = timelapseState();
        s.recording = !s.recording;
        if (s.timer) {
            if (s.recording) s.timer->start(); else s.timer->stop();
        }
        bToggle->setText(s.recording ? QStringLiteral("⏹ Pausar Grabación") : QStringLiteral("● Iniciar Grabación Timelapse"));
        lblStatus->setText(s.recording ? QStringLiteral("● GRABANDO en segundo plano (%1 capturas)").arg(s.frameCount)
                                       : QStringLiteral("Detenido (%1 capturas)").arg(s.frameCount));
    });
    QObject::connect(bClear, &QPushButton::clicked, &dlg, [lblStatus]() {
        auto &s = timelapseState();
        s.frameCount = 0; s.lastHash.clear();
        QDir d(s.folder);
        for (const QString &f : d.entryList({QStringLiteral("tl_*.png")}, QDir::Files)) d.remove(f);
        lblStatus->setText(QStringLiteral("Sesión reiniciada (0 capturas)."));
    });
    QObject::connect(bExport, &QPushButton::clicked, &dlg, [&]() {
        auto &s = timelapseState();
        if (s.frameCount < 2) {
            QMessageBox::information(&dlg, QStringLiteral("Timelapse"),
                                     QStringLiteral("Necesitas al menos 2 capturas (dibuja unos trazos con la grabación activa)."));
            return;
        }
        const QString ff = QCoreApplication::applicationDirPath() + QStringLiteral("/ffmpeg.exe");
        if (!QFile::exists(ff)) {
            QMessageBox::warning(&dlg, QStringLiteral("FFmpeg no encontrado"),
                                 QStringLiteral("No se encontró ffmpeg.exe junto a MarinaStudio.exe."));
            return;
        }
        const QString out = QFileDialog::getSaveFileName(&dlg, QStringLiteral("Guardar Timelapse MP4"),
            QStandardPaths::writableLocation(QStandardPaths::DesktopLocation) + QStringLiteral("/marina_timelapse.mp4"),
            QStringLiteral("Video MP4 (*.mp4)"));
        if (out.isEmpty()) return;

        const double targetSec = (cbDur->currentIndex() == 0) ? 15.0 : (cbDur->currentIndex() == 1 ? 30.0 : 60.0);
        const double fps = std::max(2.0, std::min(60.0, s.frameCount / targetSec));
        QString vf = QStringLiteral("scale=trunc(iw/2)*2:trunc(ih/2)*2");
        if (cbRatio->currentIndex() == 1) vf = QStringLiteral("scale=1080:1080:force_original_aspect_ratio=decrease,pad=1080:1080:(ow-iw)/2:(oh-ih)/2:black");
        else if (cbRatio->currentIndex() == 2) vf = QStringLiteral("scale=1080:1920:force_original_aspect_ratio=decrease,pad=1080:1920:(ow-iw)/2:(oh-ih)/2:black");

        QProcess proc;
        proc.start(ff, {QStringLiteral("-y"), QStringLiteral("-framerate"), QString::number(fps, 'f', 2),
                        QStringLiteral("-i"), s.folder + QStringLiteral("/tl_%05d.png"),
                        QStringLiteral("-vf"), vf, QStringLiteral("-c:v"), QStringLiteral("libx264"),
                        QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"), out});
        const bool ok = proc.waitForFinished(60000) && proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0 && QFile::exists(out);
        if (ok) {
            QMessageBox::information(&dlg, QStringLiteral("Timelapse Exportado"), QStringLiteral("Video guardado:\n%1").arg(out));
        } else {
            QMessageBox::warning(&dlg, QStringLiteral("Error al exportar Timelapse"),
                                 QStringLiteral("FFmpeg devolvió un error:\n%1").arg(QString::fromUtf8(proc.readAllStandardError()).right(350)));
        }
    });
    dlg.exec();
}

// ============================================================================
// 2. Color Match (Exact D65 CIE L*a*b* Reinhard Perceptual Color Transfer)
// ============================================================================
inline void srgbToLab(int r, int g, int b, double &L, double &a, double &bv)
{
    auto lin = [](double c) {
        c /= 255.0;
        return (c <= 0.04045) ? (c / 12.92) : std::pow((c + 0.055) / 1.055, 2.4);
    };
    const double R = lin(r), G = lin(g), B = lin(b);
    const double X = (0.4124564 * R + 0.3575761 * G + 0.1804375 * B) / 0.95047;
    const double Y = (0.2126729 * R + 0.7151522 * G + 0.0721750 * B) / 1.00000;
    const double Z = (0.0193339 * R + 0.1191920 * G + 0.9503041 * B) / 1.08883;
    auto f = [](double t) { return (t > 0.008856) ? std::cbrt(t) : (7.787 * t + 16.0 / 116.0); };
    const double fx = f(X), fy = f(Y), fz = f(Z);
    L  = 116.0 * fy - 16.0;
    a  = 500.0 * (fx - fy);
    bv = 200.0 * (fy - fz);
}

inline QRgb labToSrgb(double L, double a, double bv, int alpha)
{
    const double fy = (L + 16.0) / 116.0;
    const double fx = a / 500.0 + fy;
    const double fz = fy - bv / 200.0;
    auto finv = [](double t) {
        const double t3 = t * t * t;
        return (t3 > 0.008856) ? t3 : ((t - 16.0 / 116.0) / 7.787);
    };
    const double X = finv(fx) * 0.95047;
    const double Y = finv(fy) * 1.00000;
    const double Z = finv(fz) * 1.08883;
    const double R =  3.2404542 * X - 1.5371385 * Y - 0.4985314 * Z;
    const double G = -0.9692660 * X + 1.8760108 * Y + 0.0415560 * Z;
    const double B =  0.0556434 * X - 0.2040259 * Y + 1.0572252 * Z;
    auto delin = [](double c) {
        c = std::max(0.0, std::min(1.0, c));
        const double s = (c <= 0.0031308) ? (12.92 * c) : (1.055 * std::pow(c, 1.0 / 2.4) - 0.055);
        return std::max(0, std::min(255, static_cast<int>(s * 255.0 + 0.5)));
    };
    return qRgba(delin(R), delin(G), delin(B), alpha);
}

inline QImage applyLabColorMatch(const QImage &src, const double sMean[3], const double sStd[3],
                                 const double rMean[3], const double rStd[3], double strength, bool preserveLuma)
{
    QImage out(src.size(), QImage::Format_ARGB32);
    for (int y = 0; y < src.height(); ++y) {
        const QRgb *sRow = reinterpret_cast<const QRgb *>(src.constScanLine(y));
        QRgb *dRow = reinterpret_cast<QRgb *>(out.scanLine(y));
        for (int x = 0; x < src.width(); ++x) {
            const int al = qAlpha(sRow[x]);
            if (al < 10) { dRow[x] = 0; continue; }
            double orig[3];
            srgbToLab(qRed(sRow[x]), qGreen(sRow[x]), qBlue(sRow[x]), orig[0], orig[1], orig[2]);
            double c[3] = {orig[0], orig[1], orig[2]};
            for (int k = 0; k < 3; ++k) {
                if (k == 0 && preserveLuma) continue;
                const double ratio = std::max(0.35, std::min(2.2, rStd[k] / sStd[k]));
                const double target = (orig[k] - sMean[k]) * ratio + rMean[k];
                c[k] = orig[k] + (target - orig[k]) * strength;
            }
            dRow[x] = labToSrgb(c[0], c[1], c[2], al);
        }
    }
    return out;
}

inline void openColorMatchDialog(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image() || !vm->activeNode() || !vm->activeNode()->paintDevice()) {
        QMessageBox::information(win, QStringLiteral("Color Match"),
                                 QStringLiteral("Abre un documento y selecciona una capa de pintura primero."));
        return;
    }
    const QString refPath = QFileDialog::getOpenFileName(
        win, QStringLiteral("Color Match — Elige imagen de referencia para copiar su paleta/atmósfera"),
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
        QStringLiteral("Imágenes (*.png *.jpg *.jpeg *.webp)"));
    if (refPath.isEmpty()) return;
    QImage refImg(refPath);
    if (refImg.isNull()) return;
    refImg = refImg.scaled(256, 256, Qt::KeepAspectRatio, Qt::SmoothTransformation).convertToFormat(QImage::Format_ARGB32);

    KisImageSP img = vm->image();
    const QRect rc = img->bounds();
    QImage src = vm->activeNode()->paintDevice()->convertToQImage(nullptr, rc.x(), rc.y(), rc.width(), rc.height()).convertToFormat(QImage::Format_ARGB32);
    QImage previewSrc = src.scaled(420, 340, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    auto computeStats = [](const QImage &im, double mean[3], double stdv[3]) {
        double sum[3] = {0, 0, 0}, sq[3] = {0, 0, 0};
        uint64_t n = 0;
        for (int y = 0; y < im.height(); ++y) {
            const QRgb *row = reinterpret_cast<const QRgb *>(im.constScanLine(y));
            for (int x = 0; x < im.width(); ++x) {
                if (qAlpha(row[x]) < 20) continue;
                double c[3]; srgbToLab(qRed(row[x]), qGreen(row[x]), qBlue(row[x]), c[0], c[1], c[2]);
                for (int k = 0; k < 3; ++k) { sum[k] += c[k]; sq[k] += c[k] * c[k]; }
                ++n;
            }
        }
        if (n == 0) n = 1;
        for (int k = 0; k < 3; ++k) {
            mean[k] = sum[k] / n;
            stdv[k] = std::sqrt(std::max(1e-4, sq[k] / n - mean[k] * mean[k]));
        }
    };

    double sMean[3], sStd[3], rMean[3], rStd[3];
    computeStats(previewSrc, sMean, sStd);
    computeStats(refImg, rMean, rStd);

    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Color Match CIE L*a*b* — Marina Studio"));
    dlg.resize(520, 440);
    auto *lay = new QVBoxLayout(&dlg);

    auto *lblPrev = new QLabel(&dlg);
    lblPrev->setAlignment(Qt::AlignCenter);
    lblPrev->setMinimumSize(440, 300);
    lblPrev->setStyleSheet(QStringLiteral("background:#1e2128; border:1px solid #353b47;"));
    lay->addWidget(lblPrev, 1);

    auto *ctrl = new QHBoxLayout();
    auto *slStr = new QSlider(Qt::Horizontal, &dlg); slStr->setRange(0, 100); slStr->setValue(80);
    auto *lblStr = new QLabel(QStringLiteral("Intensidad: 80%"), &dlg);
    auto *chkLuma = new QCheckBox(QStringLiteral("Conservar Luminosidad"), &dlg);
    ctrl->addWidget(lblStr); ctrl->addWidget(slStr, 1); ctrl->addWidget(chkLuma);
    lay->addLayout(ctrl);

    auto *bApply = new QPushButton(QStringLiteral("✓ Aplicar Color Match en Nueva Capa"), &dlg);
    bApply->setStyleSheet(QStringLiteral("background:#3a608a; color:#fff; font-weight:600; padding:6px;"));
    lay->addWidget(bApply);

    auto refreshPrev = [&]() {
        lblStr->setText(QStringLiteral("Intensidad: %1%").arg(slStr->value()));
        QImage p = applyLabColorMatch(previewSrc, sMean, sStd, rMean, rStd, slStr->value() / 100.0, chkLuma->isChecked());
        lblPrev->setPixmap(QPixmap::fromImage(p));
    };
    refreshPrev();

    QObject::connect(slStr, &QSlider::valueChanged, &dlg, [&](int) { refreshPrev(); });
    QObject::connect(chkLuma, &QCheckBox::toggled, &dlg, [&](bool) { refreshPrev(); });
    QObject::connect(bApply, &QPushButton::clicked, &dlg, [&]() {
        QImage out = applyLabColorMatch(src, sMean, sStd, rMean, rStd, slStr->value() / 100.0, chkLuma->isChecked());
        MarinaComicStudio::addQImageAsNewLayer(vm, out, QStringLiteral("Color Match CIE Lab"));
        dlg.accept();
    });
    dlg.exec();
}

// ============================================================================
// 3. Search Layer (Instant Search & Type Filter over Entire Layer Hierarchy)
// ============================================================================
inline void openSearchLayerDialog(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image() || !vm->image()->rootLayer()) {
        QMessageBox::information(win, QStringLiteral("Buscador de Capas"),
                                 QStringLiteral("Abre un documento primero para buscar entre sus capas."));
        return;
    }
    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Buscador y Filtro de Capas (Search Layer) — Marina Studio"));
    dlg.resize(440, 440);
    auto *lay = new QVBoxLayout(&dlg);

    auto *row = new QHBoxLayout();
    auto *edQ = new QLineEdit(&dlg); edQ->setPlaceholderText(QStringLiteral("Filtrar por nombre..."));
    auto *cbType = new QComboBox(&dlg);
    cbType->addItems({QStringLiteral("Todas"), QStringLiteral("Pintura"), QStringLiteral("Vector"), QStringLiteral("Grupo"), QStringLiteral("Ocultas"), QStringLiteral("Bloqueadas")});
    row->addWidget(edQ, 1); row->addWidget(cbType);
    lay->addLayout(row);

    auto *list = new QListWidget(&dlg);
    lay->addWidget(list, 1);

    QVector<KisNodeSP> allNodes;
    std::function<void(KisNodeSP)> collect = [&](KisNodeSP parent) {
        for (KisNodeSP ch = parent->firstChild(); ch; ch = ch->nextSibling()) {
            allNodes.append(ch);
            collect(ch);
        }
    };
    collect(vm->image()->rootLayer());

    QVector<KisNodeSP> visibleNodes;
    auto refresh = [&]() {
        list->clear();
        visibleNodes.clear();
        const QString q = edQ->text().trimmed();
        const int fIdx = cbType->currentIndex();
        for (const KisNodeSP &n : allNodes) {
            if (!q.isEmpty() && !n->name().contains(q, Qt::CaseInsensitive)) continue;
            const bool isPaint = (dynamic_cast<const KisPaintLayer *>(n.data()) != nullptr);
            const bool isVec   = (dynamic_cast<const KisShapeLayer *>(n.data()) != nullptr);
            const bool isGrp   = (dynamic_cast<const KisGroupLayer *>(n.data()) != nullptr);
            if (fIdx == 1 && !isPaint) continue;
            if (fIdx == 2 && !isVec) continue;
            if (fIdx == 3 && !isGrp) continue;
            if (fIdx == 4 && n->visible()) continue;
            if (fIdx == 5 && !n->userLocked()) continue;
            QString tag = isVec ? QStringLiteral("[Vector] ") : (isGrp ? QStringLiteral("[Grupo] ") : QStringLiteral("[Pintura] "));
            list->addItem(tag + n->name() + (n->visible() ? QString() : QStringLiteral(" (Oculta)")));
            visibleNodes.append(n);
        }
    };
    refresh();

    QObject::connect(edQ, &QLineEdit::textChanged, &dlg, [&](const QString &) { refresh(); });
    QObject::connect(cbType, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { refresh(); });
    auto activateSelected = [&]() {
        const int r = list->currentRow();
        if (r >= 0 && r < visibleNodes.size() && vm->nodeManager()) {
            vm->nodeManager()->slotNonUiActivatedNode(visibleNodes[r]);
            dlg.accept();
        }
    };
    QObject::connect(list, &QListWidget::itemDoubleClicked, &dlg, [&](QListWidgetItem *) { activateSelected(); });
    auto *bGo = new QPushButton(QStringLiteral("Ir a la Capa Seleccionada"), &dlg);
    QObject::connect(bGo, &QPushButton::clicked, &dlg, activateSelected);
    lay->addWidget(bGo);
    dlg.exec();
}

// ============================================================================
// 4. Animation Light Table (Non-Consecutive Keyframe Blue/Red Reference Overlay)
// ============================================================================
inline void openLightTableDialog(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image() || !vm->image()->animationInterface()) {
        QMessageBox::information(win, QStringLiteral("Mesa de Luz"),
                                 QStringLiteral("Abre un documento de animación primero."));
        return;
    }
    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Mesa de Luz de Animación (Light Table) — Marina Studio"));
    dlg.setMinimumWidth(400);
    auto *lay = new QVBoxLayout(&dlg);
    lay->addWidget(new QLabel(QStringLiteral("Combina dos fotogramas clave (A en azul, B en rojo) como capa translúcida para intercalar:"), &dlg));

    auto *r1 = new QHBoxLayout();
    auto *spA = new QSpinBox(&dlg); spA->setRange(0, 500); spA->setValue(0); spA->setPrefix(QStringLiteral("Frame A (Azul): "));
    auto *spB = new QSpinBox(&dlg); spB->setRange(0, 500); spB->setValue(4); spB->setPrefix(QStringLiteral("Frame B (Rojo): "));
    r1->addWidget(spA); r1->addWidget(spB);
    lay->addLayout(r1);

    auto *r2 = new QHBoxLayout();
    auto *spOffX = new QSpinBox(&dlg); spOffX->setRange(-400, 400); spOffX->setValue(0); spOffX->setPrefix(QStringLiteral("Despl. X: "));
    auto *spOffY = new QSpinBox(&dlg); spOffY->setRange(-400, 400); spOffY->setValue(0); spOffY->setPrefix(QStringLiteral("Despl. Y: "));
    auto *spRot  = new QSpinBox(&dlg); spRot->setRange(-45, 45); spRot->setValue(0); spRot->setPrefix(QStringLiteral("Rot °: "));
    r2->addWidget(spOffX); r2->addWidget(spOffY); r2->addWidget(spRot);
    lay->addLayout(r2);

    auto *bGen = new QPushButton(QStringLiteral("✦ Generar Capa Mesa de Luz (Light Table)"), &dlg);
    bGen->setStyleSheet(QStringLiteral("background:#3a608a; color:#fff; font-weight:600; padding:6px;"));
    lay->addWidget(bGen);

    QObject::connect(bGen, &QPushButton::clicked, &dlg, [&]() {
        KisImageSP img = vm->image();
        auto *ai = img->animationInterface();
        const int curF = ai->currentTime();
        auto tintFrame = [&](int fIdx, QColor tint) -> QImage {
            ai->switchCurrentTimeAsync(fIdx);
            img->waitForDone();
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents, 40);
            if (!img->projection()) return QImage();
            QImage q = img->projection()->convertToQImage(nullptr, img->bounds()).convertToFormat(QImage::Format_ARGB32);
            for (int y = 0; y < q.height(); ++y) {
                QRgb *row = reinterpret_cast<QRgb *>(q.scanLine(y));
                for (int x = 0; x < q.width(); ++x) {
                    const int al = qAlpha(row[x]);
                    const int lum = qGray(row[x]);
                    if (al < 20 || lum > 240) row[x] = 0;
                    else row[x] = qRgba(tint.red(), tint.green(), tint.blue(), std::min(150, ((255 - lum) * al) / 255));
                }
            }
            return q;
        };
        QImage imA = tintFrame(spA->value(), QColor(52, 132, 245));
        QImage imB = tintFrame(spB->value(), QColor(235, 72, 92));
        ai->switchCurrentTimeAsync(curF);
        img->waitForDone();
        if (imA.isNull() || imB.isNull()) return;

        QImage combined(img->size(), QImage::Format_ARGB32);
        combined.fill(Qt::transparent);
        QPainter p(&combined);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.drawImage(0, 0, imA);
        p.translate(combined.width() * 0.5 + spOffX->value(), combined.height() * 0.5 + spOffY->value());
        p.rotate(spRot->value());
        p.drawImage(-combined.width() * 0.5, -combined.height() * 0.5, imB);
        p.end();
        MarinaComicStudio::addQImageAsNewLayer(vm, combined, QStringLiteral("Mesa de Luz (A+B)"), 170);
        dlg.accept();
    });
    dlg.exec();
}

// ============================================================================
// 5. 4-Mode Bilinear Liquify & Configurable Mesh Transform (3x3 / 5x5 / 8x8 / 10x10)
// ============================================================================
inline QImage renderMeshWarp(const QImage &src, const std::vector<QPointF> &pts, int gridN, const QSize &outSize)
{
    QImage dst(outSize, QImage::Format_ARGB32);
    dst.fill(Qt::transparent);
    const int stride = gridN + 1;
    const double sx = static_cast<double>(outSize.width())  / std::max(1, src.width());
    const double sy = static_cast<double>(outSize.height()) / std::max(1, src.height());

    auto rasterTri = [&](QPointF p0, QPointF p1, QPointF p2,
                         QPointF u0, QPointF u1, QPointF u2) {
        const double area = (p1.x() - p0.x()) * (p2.y() - p0.y()) - (p2.x() - p0.x()) * (p1.y() - p0.y());
        if (std::abs(area) < 1e-3) return;
        const double invA = 1.0 / area;
        const int x0 = std::max(0, static_cast<int>(std::floor(std::min({p0.x(), p1.x(), p2.x()}))));
        const int x1 = std::min(outSize.width() - 1,  static_cast<int>(std::ceil(std::max({p0.x(), p1.x(), p2.x()}))));
        const int y0 = std::max(0, static_cast<int>(std::floor(std::min({p0.y(), p1.y(), p2.y()}))));
        const int y1 = std::min(outSize.height() - 1, static_cast<int>(std::ceil(std::max({p0.y(), p1.y(), p2.y()}))));

        for (int y = y0; y <= y1; ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(dst.scanLine(y));
            const double py = y + 0.5;
            for (int x = x0; x <= x1; ++x) {
                const double px = x + 0.5;
                const double w0 = ((p1.x() - px) * (p2.y() - py) - (p2.x() - px) * (p1.y() - py)) * invA;
                const double w1 = ((p2.x() - px) * (p0.y() - py) - (p0.x() - px) * (p2.y() - py)) * invA;
                const double w2 = 1.0 - w0 - w1;
                if (w0 >= -1e-4 && w1 >= -1e-4 && w2 >= -1e-4) {
                    const double su = (w0 * u0.x() + w1 * u1.x() + w2 * u2.x()) * (src.width() - 1);
                    const double sv = (w0 * u0.y() + w1 * u1.y() + w2 * u2.y()) * (src.height() - 1);
                    row[x] = sampleBilinear(src, su, sv);
                }
            }
        }
    };

    for (int gy = 0; gy < gridN; ++gy) {
        for (int gx = 0; gx < gridN; ++gx) {
            auto ptScaled = [&](int x, int y) {
                const QPointF &p = pts[y * stride + x];
                return QPointF(p.x() * sx, p.y() * sy);
            };
            const QPointF p00 = ptScaled(gx,     gy);
            const QPointF p10 = ptScaled(gx + 1, gy);
            const QPointF p01 = ptScaled(gx,     gy + 1);
            const QPointF p11 = ptScaled(gx + 1, gy + 1);
            const QPointF u00(static_cast<double>(gx) / gridN,     static_cast<double>(gy) / gridN);
            const QPointF u10(static_cast<double>(gx + 1) / gridN, static_cast<double>(gy) / gridN);
            const QPointF u01(static_cast<double>(gx) / gridN,     static_cast<double>(gy + 1) / gridN);
            const QPointF u11(static_cast<double>(gx + 1) / gridN, static_cast<double>(gy + 1) / gridN);
            rasterTri(p00, p10, p11, u00, u10, u11);
            rasterTri(p00, p11, p01, u00, u11, u01);
        }
    }
    return dst;
}

inline void openLiquifyAndMeshProDialog(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image() || !vm->activeNode() || !vm->activeNode()->paintDevice()) {
        QMessageBox::information(win, QStringLiteral("Licuar / Malla"),
                                 QStringLiteral("Abre un documento y selecciona una capa de pintura primero."));
        return;
    }
    KisImageSP img = vm->image();
    const QRect rc = img->bounds();
    QImage orig = vm->activeNode()->paintDevice()->convertToQImage(nullptr, rc.x(), rc.y(), rc.width(), rc.height()).convertToFormat(QImage::Format_ARGB32);
    const double sc = std::min(1.0, 620.0 / std::max(1, std::max(orig.width(), orig.height())));
    QImage work = orig.scaled(std::max(16, static_cast<int>(orig.width() * sc)),
                              std::max(16, static_cast<int>(orig.height() * sc)),
                              Qt::IgnoreAspectRatio, Qt::SmoothTransformation);

    // Tab 1: 4-Mode Bilinear Liquify
    class LiquifyWidget : public QWidget {
    public:
        QImage cur;
        int mode = 0; // 0=Empujar, 1=Expandir, 2=Pellizcar, 3=Remolino Der, 4=Remolino Izq
        int radius = 48;
        double strength = 0.48;
        QPointF lastPt;
        bool active = false;

        LiquifyWidget(const QImage &im, QWidget *p) : QWidget(p), cur(im) {
            setMinimumSize(540, 420); setCursor(Qt::CrossCursor);
        }
        QRectF fit() const {
            const double s = std::min(static_cast<double>(width()) / cur.width(), static_cast<double>(height()) / cur.height());
            return QRectF((width() - cur.width() * s) * 0.5, (height() - cur.height() * s) * 0.5, cur.width() * s, cur.height() * s);
        }
        QPointF toImg(const QPointF &pt) const {
            const QRectF r = fit();
            return QPointF(((pt.x() - r.left()) / std::max(1.0, r.width())) * cur.width(),
                           ((pt.y() - r.top()) / std::max(1.0, r.height())) * cur.height());
        }
        void applyBrush(const QPointF &center, const QPointF &delta) {
            const int w = cur.width(), h = cur.height();
            const int x0 = std::max(0, static_cast<int>(center.x() - radius));
            const int x1 = std::min(w - 1, static_cast<int>(center.x() + radius));
            const int y0 = std::max(0, static_cast<int>(center.y() - radius));
            const int y1 = std::min(h - 1, static_cast<int>(center.y() + radius));
            QImage copy = cur;
            const double r2 = static_cast<double>(radius * radius);
            for (int y = y0; y <= y1; ++y) {
                QRgb *dRow = reinterpret_cast<QRgb *>(cur.scanLine(y));
                for (int x = x0; x <= x1; ++x) {
                    const double dx = x - center.x(), dy = y - center.y();
                    const double d2 = dx * dx + dy * dy;
                    if (d2 >= r2) continue;
                    const double fall = (1.0 - std::sqrt(d2) / radius);
                    const double f = fall * fall * strength;
                    double sx = x, sy = y;
                    if (mode == 0)      { sx -= delta.x() * f * 1.4; sy -= delta.y() * f * 1.4; }
                    else if (mode == 1) { sx -= dx * f * 0.35;       sy -= dy * f * 0.35; }
                    else if (mode == 2) { sx += dx * f * 0.35;       sy += dy * f * 0.35; }
                    else {
                        const double ang = (mode == 3 ? 0.28 : -0.28) * f;
                        const double ca = std::cos(ang), sa = std::sin(ang);
                        sx = center.x() + dx * ca - dy * sa;
                        sy = center.y() + dx * sa + dy * ca;
                    }
                    dRow[x] = sampleBilinear(copy, sx, sy);
                }
            }
            update();
        }
    protected:
        void paintEvent(QPaintEvent *) override {
            QPainter p(this); p.fillRect(rect(), QColor(34, 37, 44));
            p.drawImage(fit(), cur);
        }
        void mousePressEvent(QMouseEvent *e) override { if (e->button() == Qt::LeftButton) { active = true; lastPt = toImg(e->localPos()); if (mode != 0) applyBrush(lastPt, {0, 0}); } }
        void mouseMoveEvent(QMouseEvent *e) override  { if (active) { QPointF np = toImg(e->localPos()); applyBrush(np, np - lastPt); lastPt = np; } }
        void mouseReleaseEvent(QMouseEvent *) override { active = false; }
    };

    // Tab 2: Configurable Mesh Warp (3x3 / 5x5 / 8x8 / 10x10)
    class MeshWarpWidget : public QWidget {
    public:
        QImage base;
        QImage warped;
        int gridN = 5;
        std::vector<QPointF> pts; // stored in base-image pixel coords
        int dragIdx = -1;

        MeshWarpWidget(const QImage &im, QWidget *p) : QWidget(p), base(im), warped(im) {
            setMinimumSize(540, 420);
            resetGrid(5);
        }
        void resetGrid(int n) {
            gridN = std::max(2, std::min(10, n));
            pts.clear();
            for (int gy = 0; gy <= gridN; ++gy) {
                for (int gx = 0; gx <= gridN; ++gx) {
                    pts.emplace_back((static_cast<double>(gx) / gridN) * base.width(),
                                     (static_cast<double>(gy) / gridN) * base.height());
                }
            }
            warped = base;
            update();
        }
        QRectF fit() const {
            const double pad = 28.0;
            const double aw = std::max(10.0, width() - 2 * pad);
            const double ah = std::max(10.0, height() - 2 * pad);
            const double s = std::min(aw / base.width(), ah / base.height());
            return QRectF((width() - base.width() * s) * 0.5, (height() - base.height() * s) * 0.5,
                          base.width() * s, base.height() * s);
        }
        QPointF toScreen(const QPointF &ip) const {
            const QRectF r = fit();
            return QPointF(r.left() + (ip.x() / base.width()) * r.width(),
                           r.top()  + (ip.y() / base.height()) * r.height());
        }
        QPointF toImg(const QPointF &sp) const {
            const QRectF r = fit();
            return QPointF(((sp.x() - r.left()) / std::max(1.0, r.width())) * base.width(),
                           ((sp.y() - r.top())  / std::max(1.0, r.height())) * base.height());
        }
    protected:
        void paintEvent(QPaintEvent *) override {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing, true);
            p.fillRect(rect(), QColor(34, 37, 44));
            p.drawImage(fit(), warped);

            const int st = gridN + 1;
            p.setPen(QPen(QColor(80, 175, 255, 190), 1.3));
            for (int gy = 0; gy <= gridN; ++gy) {
                for (int gx = 0; gx <= gridN; ++gx) {
                    const QPointF a = toScreen(pts[gy * st + gx]);
                    if (gx < gridN) p.drawLine(a, toScreen(pts[gy * st + (gx + 1)]));
                    if (gy < gridN) p.drawLine(a, toScreen(pts[(gy + 1) * st + gx]));
                }
            }
            for (int i = 0; i < static_cast<int>(pts.size()); ++i) {
                const QPointF scPt = toScreen(pts[i]);
                p.setBrush(i == dragIdx ? QColor(255, 185, 60) : QColor(74, 155, 245));
                p.setPen(QPen(Qt::white, 1.2));
                p.drawEllipse(scPt, 4.5, 4.5);
            }
        }
        void mousePressEvent(QMouseEvent *e) override {
            if (e->button() != Qt::LeftButton) return;
            dragIdx = -1;
            double best = 14.0;
            for (int i = 0; i < static_cast<int>(pts.size()); ++i) {
                const double d = QLineF(e->localPos(), toScreen(pts[i])).length();
                if (d < best) { best = d; dragIdx = i; }
            }
            update();
        }
        void mouseMoveEvent(QMouseEvent *e) override {
            if (dragIdx < 0) return;
            pts[dragIdx] = toImg(e->localPos());
            warped = renderMeshWarp(base, pts, gridN, base.size());
            update();
        }
        void mouseReleaseEvent(QMouseEvent *) override { dragIdx = -1; update(); }
    };

    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Licuar 4 Modos & Malla Configurable (Mesh Warp) — Marina Studio"));
    dlg.resize(700, 580);
    auto *lay = new QVBoxLayout(&dlg);
    auto *tabs = new QTabWidget(&dlg);
    lay->addWidget(tabs, 1);

    // Tab 1: Liquify
    auto *tabLiq = new QWidget(&dlg);
    auto *lLiq = new QVBoxLayout(tabLiq);
    auto *barL = new QHBoxLayout();
    auto *cbM = new QComboBox(tabLiq);
    cbM->addItems({QStringLiteral("Empujar"), QStringLiteral("Expandir (Bloat)"), QStringLiteral("Pellizcar (Pinch)"),
                   QStringLiteral("Remolino Der"), QStringLiteral("Remolino Izq")});
    auto *spR = new QSpinBox(tabLiq); spR->setRange(12, 160); spR->setValue(48); spR->setPrefix(QStringLiteral("Radio: "));
    auto *bResetL = new QPushButton(QStringLiteral("Reiniciar"), tabLiq);
    auto *bApplyL = new QPushButton(QStringLiteral("✓ Aplicar Licuado"), tabLiq);
    bApplyL->setStyleSheet(QStringLiteral("background:#3a608a; color:#fff; font-weight:600; padding:5px 10px;"));
    barL->addWidget(cbM, 1); barL->addWidget(spR); barL->addWidget(bResetL); barL->addWidget(bApplyL);
    lLiq->addLayout(barL);
    auto *lw = new LiquifyWidget(work, tabLiq);
    lLiq->addWidget(lw, 1);
    tabs->addTab(tabLiq, QStringLiteral("Licuar 4 Modos"));

    // Tab 2: Configurable Mesh Warp
    auto *tabMesh = new QWidget(&dlg);
    auto *lMesh = new QVBoxLayout(tabMesh);
    auto *barM = new QHBoxLayout();
    auto *cbGrid = new QComboBox(tabMesh);
    cbGrid->addItems({QStringLiteral("Malla 3×3"), QStringLiteral("Malla 5×5"), QStringLiteral("Malla 8×8"), QStringLiteral("Malla 10×10")});
    cbGrid->setCurrentIndex(1);
    auto *bResetM = new QPushButton(QStringLiteral("Reiniciar Malla"), tabMesh);
    auto *bApplyM = new QPushButton(QStringLiteral("✓ Aplicar Malla en Alta Res."), tabMesh);
    bApplyM->setStyleSheet(QStringLiteral("background:#3a608a; color:#fff; font-weight:600; padding:5px 10px;"));
    barM->addWidget(cbGrid); barM->addWidget(bResetM); barM->addStretch(1); barM->addWidget(bApplyM);
    lMesh->addLayout(barM);
    auto *mw = new MeshWarpWidget(work, tabMesh);
    lMesh->addWidget(mw, 1);
    tabs->addTab(tabMesh, QStringLiteral("Malla Configurable (Mesh)"));

    QObject::connect(cbM, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [lw](int i) { lw->mode = i; });
    QObject::connect(spR, QOverload<int>::of(&QSpinBox::valueChanged), &dlg, [lw](int v) { lw->radius = v; });
    QObject::connect(bResetL, &QPushButton::clicked, &dlg, [lw, work]() { lw->cur = work; lw->update(); });
    QObject::connect(bApplyL, &QPushButton::clicked, &dlg, [&]() {
        QImage hi = lw->cur.scaled(orig.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        MarinaComicStudio::addQImageAsNewLayer(vm, hi, QStringLiteral("Licuar Pro"));
        dlg.accept();
    });

    const int gridSizes[4] = {3, 5, 8, 10};
    QObject::connect(cbGrid, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [mw, gridSizes](int i) {
        if (i >= 0 && i < 4) mw->resetGrid(gridSizes[i]);
    });
    QObject::connect(bResetM, &QPushButton::clicked, &dlg, [mw, cbGrid, gridSizes]() {
        mw->resetGrid(gridSizes[std::max(0, std::min(3, cbGrid->currentIndex()))]);
    });
    QObject::connect(bApplyM, &QPushButton::clicked, &dlg, [&]() {
        // Scale control points from preview space to full original resolution and render crisp full-res mesh warp
        std::vector<QPointF> hiPts = mw->pts;
        const double sx = static_cast<double>(orig.width())  / std::max(1, work.width());
        const double sy = static_cast<double>(orig.height()) / std::max(1, work.height());
        for (QPointF &p : hiPts) p = QPointF(p.x() * sx, p.y() * sy);
        QImage hi = renderMeshWarp(orig, hiPts, mw->gridN, orig.size());
        MarinaComicStudio::addQImageAsNewLayer(vm, hi, QStringLiteral("Malla Configurable %1x%1").arg(mw->gridN));
        dlg.accept();
    });

    dlg.exec();
}

// ============================================================================
// 6. Simple Minimalist Mode + Wi-Fi Mobile Companion Remote Server (Port 8787)
// ============================================================================
inline bool toggleSimpleMinimalistMode(KisMainWindow *win, const std::function<void()> &onRestoreFullLayout)
{
    if (!win) return false;
    const bool currentlySimple = win->property("marinaSimpleMode").toBool();
    const bool nextSimple = !currentlySimple;
    win->setProperty("marinaSimpleMode", nextSimple);

    if (nextSimple) {
        const QSet<QString> keepSimple = {
            QStringLiteral("ToolBox"),
            QStringLiteral("ColorSelectorNg"),
            QStringLiteral("KisLayerBox")
        };
        for (QDockWidget *d : win->findChildren<QDockWidget *>()) {
            d->setVisible(keepSimple.contains(d->objectName()));
        }
    } else if (onRestoreFullLayout) {
        onRestoreFullLayout();
    }
    return nextSimple;
}

inline void openMobileCompanionServerDialog(KisMainWindow *win, KisViewManager *vm)
{
    Q_UNUSED(vm);
    static QPointer<QTcpServer> srv;
    static QString sessionPin;
    if (sessionPin.isEmpty()) {
        sessionPin = QStringLiteral("%1").arg(QRandomGenerator::global()->bounded(100000, 999999));
    }

    if (!srv && win) {
        srv = new QTcpServer(qApp);
        QObject::connect(srv, &QTcpServer::newConnection, srv, []() {
            if (!srv) return;
            while (QTcpSocket *sock = srv->nextPendingConnection()) {
                auto *rxBuf = new QByteArray();
                QObject::connect(sock, &QTcpSocket::destroyed, [rxBuf]() { delete rxBuf; });
                QObject::connect(sock, &QTcpSocket::readyRead, sock, [sock, rxBuf]() {
                    rxBuf->append(sock->readAll());
                    if (!rxBuf->contains("\r\n\r\n") && rxBuf->size() < 4096) return;

                    const QByteArray req = *rxBuf;
                    rxBuf->clear();
                    const int lineEnd = req.indexOf("\r\n");
                    const QByteArray reqLine = (lineEnd > 0) ? req.left(lineEnd) : req;
                    const QByteArray tokenHeader = QByteArray("X-Marina-Token: ") + sessionPin.toLatin1();
                    const QByteArray tokenQuery  = QByteArray("token=") + sessionPin.toLatin1();
                    const bool authOk = req.contains(tokenHeader) || reqLine.contains(tokenQuery);

                    if (!authOk) {
                        sock->write("HTTP/1.1 403 Forbidden\r\nContent-Type: text/plain; charset=utf-8\r\nConnection: close\r\n\r\nPIN de Marina Studio requerido.");
                        sock->disconnectFromHost();
                        return;
                    }

                    // Always route commands to the currently active Marina Studio window (supports multi-window!)
                    KisMainWindow *curWin = KisPart::instance() ? KisPart::instance()->currentMainwindow() : nullptr;
                    KisViewManager *curVm = curWin ? curWin->viewManager() : nullptr;
                    auto trig = [curWin](const QString &act) {
                        if (curWin && curWin->actionCollection()) {
                            if (QAction *a = curWin->actionCollection()->action(act)) a->trigger();
                        }
                    };

                    bool isApi = true;
                    if (reqLine.startsWith("POST /cmd/undo"))         trig(QStringLiteral("edit_undo"));
                    else if (reqLine.startsWith("POST /cmd/redo"))    trig(QStringLiteral("edit_redo"));
                    else if (reqLine.startsWith("POST /cmd/flip"))    trig(QStringLiteral("mirror_canvas"));
                    else if (reqLine.startsWith("POST /cmd/save"))    trig(QStringLiteral("file_save"));
                    else if (reqLine.startsWith("POST /cmd/brush"))   KoToolManager::instance()->switchToolRequested(QStringLiteral("KritaShape/KisToolBrush"));
                    else if (reqLine.startsWith("POST /cmd/erase"))   trig(QStringLiteral("erase_action"));
                    else if (reqLine.startsWith("POST /cmd/pick"))    KoToolManager::instance()->switchToolRequested(QStringLiteral("KritaSelected/KisToolColorSampler"));
                    else if (reqLine.startsWith("POST /cmd/zoomin"))  trig(QStringLiteral("view_zoom_in"));
                    else if (reqLine.startsWith("POST /cmd/zoomout")) trig(QStringLiteral("view_zoom_out"));
                    else if (reqLine.startsWith("POST /size/") && curVm && curVm->canvasResourceProvider()) {
                        const int sp = reqLine.indexOf(' ', 11);
                        const double sz = QString::fromLatin1(reqLine.mid(11, sp > 11 ? sp - 11 : 4)).toDouble();
                        if (sz >= 1.0 && sz <= 1000.0) curVm->canvasResourceProvider()->setSize(sz);
                    } else if (reqLine.startsWith("POST /color/") && curVm && curVm->canvasResourceProvider()) {
                        const QString hex = QString::fromLatin1(reqLine.mid(12, 6));
                        QColor c(QStringLiteral("#") + hex);
                        if (c.isValid()) curVm->canvasResourceProvider()->setFGColor(KoColor(c, KoColorSpaceRegistry::instance()->rgb8()));
                    } else {
                        isApi = false;
                    }

                    if (isApi) {
                        sock->write("HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 2\r\nConnection: close\r\n\r\nOK");
                    } else {
                        const QByteArray html =
                            "HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nConnection: close\r\n\r\n"
                            "<!doctype html><html><head><meta name=viewport content='width=device-width,initial-scale=1'>"
                            "<title>Marina Companion</title><style>body{background:#181b22;color:#eee;font-family:sans-serif;text-align:center;margin:12px}"
                            ".g{display:grid;grid-template-columns:1fr 1fr;gap:10px;max-width:420px;margin:auto}"
                            "button{padding:18px;font-size:16px;font-weight:600;border-radius:10px;border:1px solid #3c4658;background:#262c38;color:#fff}"
                            "button:active{background:#3a608a}input[type=range]{width:85%;max-width:360px}</style></head><body>"
                            "<h2>Marina Studio — Modo Compañero</h2><script>const T='" + sessionPin.toLatin1() + "';"
                            "function go(u){fetch(u,{method:'POST',headers:{'X-Marina-Token':T}});}</script><div class=g>"
                            "<button onclick=\"go('/cmd/undo')\">↶ Deshacer</button><button onclick=\"go('/cmd/redo')\">↷ Rehacer</button>"
                            "<button onclick=\"go('/cmd/brush')\">✏ Pincel</button><button onclick=\"go('/cmd/erase')\">⌫ Borrador</button>"
                            "<button onclick=\"go('/cmd/pick')\">💧 Cuentagotas</button><button onclick=\"go('/cmd/flip')\">⇄ Voltear Lienzo</button>"
                            "<button onclick=\"go('/cmd/zoomin')\">＋ Zoom +</button><button onclick=\"go('/cmd/zoomout')\">－ Zoom -</button>"
                            "<button onclick=\"go('/cmd/save')\" style='grid-column:span 2;background:#2f7d4b'>💾 Guardar Proyecto</button>"
                            "</div><p>Tamaño Pincel: <span id=sv>20</span> px<br>"
                            "<input type=range min=2 max=300 value=20 oninput=\"sv.textContent=this.value;go('/size/'+this.value)\"></p>"
                            "<p>Color activo: <input type=color value='#3a608a' onchange=\"go('/color/'+this.value.slice(1))\"></p></body></html>";
                        sock->write(html);
                    }
                    sock->disconnectFromHost();
                });
                QObject::connect(sock, &QTcpSocket::disconnected, sock, &QTcpSocket::deleteLater);
            }
        });
    }

    if (srv && !srv->isListening()) {
        srv->listen(QHostAddress::AnyIPv4, 8787);
    }

    QString lanIp = QStringLiteral("127.0.0.1");
    for (const QHostAddress &addr : QNetworkInterface::allAddresses()) {
        if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isLoopback()) {
            lanIp = addr.toString();
            break;
        }
    }

    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Modo Compañero Wi-Fi (Protegido con PIN) — Marina Studio"));
    dlg.setMinimumWidth(450);
    auto *lay = new QVBoxLayout(&dlg);
    auto *lbl = new QLabel(
        (srv && srv->isListening())
            ? QStringLiteral("Servidor táctil ACTIVO y protegido con PIN de sesión.\n\nAbre esta URL exacta en tu móvil o tablet:\nhttp://%1:8787/?token=%2\n\n(Todas las acciones usan POST + token PIN de 6 dígitos para evitar accesos no autorizados en la red local.)").arg(lanIp, sessionPin)
            : QStringLiteral("No se pudo iniciar el servidor en el puerto 8787 (puede estar ocupado por otra app)."),
        &dlg);
    lbl->setWordWrap(true);
    lbl->setTextInteractionFlags(Qt::TextSelectableByMouse);
    lay->addWidget(lbl);

    auto *row = new QHBoxLayout();
    auto *bStop = new QPushButton(QStringLiteral("⏹ Detener Servidor"), &dlg);
    auto *bOk   = new QPushButton(QStringLiteral("Mantener Activo y Cerrar"), &dlg);
    bOk->setStyleSheet(QStringLiteral("background:#3a608a; color:#fff; font-weight:600;"));
    row->addWidget(bStop); row->addWidget(bOk, 1);
    lay->addLayout(row);
    QObject::connect(bStop, &QPushButton::clicked, &dlg, [&]() {
        if (srv) srv->close();
        dlg.accept();
    });
    QObject::connect(bOk, &QPushButton::clicked, &dlg, &QDialog::accept);
    dlg.exec();
}

} // namespace MarinaAnimProdPro

#endif // MARINASTUDIO_ANIM_AND_PROD_PRO_H
