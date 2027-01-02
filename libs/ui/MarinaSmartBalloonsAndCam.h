/*
 * Marina Studio — Smart Auto-Sizing Speech Balloons (Horizontal & Vertical Manga Text)
 *                 & Live Animated 2D Camera with Cubic Bézier Easing (v2.3.0)
 */

#ifndef MARINASTUDIO_SMART_BALLOONS_AND_CAM_H
#define MARINASTUDIO_SMART_BALLOONS_AND_CAM_H

#include <algorithm>
#include <cmath>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFontComboBox>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

#include "KisMainWindow.h"
#include "KisViewManager.h"
#include "MarinaComicAndLayerPro.h"
#include "kis_image.h"
#include "kis_image_animation_interface.h"
#include "kis_paint_device.h"

namespace MarinaSmartBalloonsCam
{

// ============================================================================
// 1. Smart Auto-Sizing Comic/Manga Speech Balloon (with Horizontal / Vertical Text)
// ============================================================================
inline QImage renderSmartBalloon(const QString &text, int style, bool verticalManga, int fontSize, int tailDir, int borderPx,
                                 const QString &fontFamily = QStringLiteral("Segoe UI"))
{
    QFont font(fontFamily.isEmpty() ? QStringLiteral("Segoe UI") : fontFamily, fontSize, QFont::Bold);
    QFontMetrics fm(font);

    QStringList lines = text.split(QLatin1Char('\n'));
    if (lines.isEmpty()) lines << QStringLiteral("¡Hola!");

    int textW = 60, textH = 40;
    if (verticalManga) {
        int maxChars = 1;
        for (const QString &l : lines) maxChars = std::max(maxChars, l.length());
        const int colStep = static_cast<int>(fontSize * 1.45);
        const int rowStep = static_cast<int>(fontSize * 1.25);
        textW = std::max(colStep, lines.size() * colStep);
        textH = std::max(rowStep, maxChars * rowStep);
    } else {
        int maxW = 0;
        for (const QString &l : lines) maxW = std::max(maxW, fm.horizontalAdvance(l));
        textW = std::max(60, maxW);
        textH = std::max(30, lines.size() * fm.lineSpacing());
    }

    const int padX = (style == 3) ? 28 : std::max(44, textW / 3);
    const int padY = (style == 3) ? 24 : std::max(40, textH / 3);
    const int tailExtra = (tailDir == 0 || style == 3) ? 16 : 64;

    const int bw = textW + padX * 2;
    const int bh = textH + padY * 2;
    // Extra proportional margin for Shout Burst spikes (radF = 0.56 -> +6% beyond bw/2) so spikes NEVER clip!
    const int spikeMarginX = (style == 2) ? std::max(36, static_cast<int>(bw * 0.14) + borderPx * 2) : (24 + borderPx);
    const int spikeMarginY = (style == 2) ? std::max(36, static_cast<int>(bh * 0.14) + borderPx * 2) : (18 + borderPx);
    const int totalW = bw + spikeMarginX * 2;
    const int totalH = bh + tailExtra + spikeMarginY * 2;

    QImage img(totalW, totalH, QImage::Format_ARGB32);
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF bRect(spikeMarginX, (tailDir == 3 || tailDir == 4) ? (tailExtra + spikeMarginY) : spikeMarginY, bw, bh);
    QPainterPath path;

    if (style == 0) {
        // Classic Manga Oval + Tail
        path.addEllipse(bRect);
        if (tailDir > 0) {
            QPolygonF tail;
            const double cx = bRect.center().x();
            if (tailDir == 1)      tail << QPointF(cx - bw * 0.18, bRect.bottom() - 8) << QPointF(cx - bw * 0.32, bRect.bottom() + 48) << QPointF(cx - bw * 0.02, bRect.bottom() - 4);
            else if (tailDir == 2) tail << QPointF(cx + bw * 0.02, bRect.bottom() - 4) << QPointF(cx + bw * 0.32, bRect.bottom() + 48) << QPointF(cx + bw * 0.18, bRect.bottom() - 8);
            else if (tailDir == 3) tail << QPointF(cx - bw * 0.18, bRect.top() + 8)    << QPointF(cx - bw * 0.32, bRect.top() - 48)    << QPointF(cx - bw * 0.02, bRect.top() + 4);
            else if (tailDir == 4) tail << QPointF(cx + bw * 0.02, bRect.top() + 4)    << QPointF(cx + bw * 0.32, bRect.top() - 48)    << QPointF(cx + bw * 0.18, bRect.top() + 8);
            QPainterPath tp; tp.addPolygon(tail); tp.closeSubpath();
            path = path.united(tp);
        }
    } else if (style == 1) {
        // Thought Cloud
        const int bumps = 14;
        for (int i = 0; i < bumps; ++i) {
            const double a = i * (6.2831853 / bumps);
            const double rx = bRect.width() * 0.43, ry = bRect.height() * 0.43;
            const QPointF c(bRect.center().x() + std::cos(a) * rx, bRect.center().y() + std::sin(a) * ry);
            const double r = std::min(bw, bh) * 0.18;
            QPainterPath sub; sub.addEllipse(c, r, r);
            path = path.united(sub);
        }
        QPainterPath inner; inner.addEllipse(bRect.adjusted(12, 12, -12, -12));
        path = path.united(inner);
    } else if (style == 2) {
        // Shout Burst (Spiky)
        const int spikes = 22;
        QPolygonF poly;
        for (int i = 0; i < spikes * 2; ++i) {
            const double a = i * (6.2831853 / (spikes * 2));
            const double radF = (i % 2 == 0) ? 0.56 : 0.43;
            poly << QPointF(bRect.center().x() + std::cos(a) * bw * radF,
                            bRect.center().y() + std::sin(a) * bh * radF);
        }
        path.addPolygon(poly); path.closeSubpath();
    } else {
        // Narration Rectangle
        path.addRect(bRect);
    }

    p.setBrush(Qt::white);
    p.setPen(QPen(Qt::black, borderPx, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(path);

    // Draw thought dots if Thought Cloud + tail
    if (style == 1 && tailDir > 0) {
        const double dirX = (tailDir == 2 || tailDir == 4) ? 1.0 : -1.0;
        const double dirY = (tailDir == 3 || tailDir == 4) ? -1.0 : 1.0;
        const QPointF base(bRect.center().x() + dirX * bw * 0.18, dirY > 0 ? bRect.bottom() + 14 : bRect.top() - 14);
        p.drawEllipse(base, 9, 9);
        p.drawEllipse(base + QPointF(dirX * 14, dirY * 18), 5.5, 5.5);
    }

    // Draw auto-centered text (Horizontal or Vertical Manga R->L)
    p.setPen(Qt::black);
    p.setFont(font);
    if (verticalManga) {
        const int colStep = static_cast<int>(fontSize * 1.45);
        const int rowStep = static_cast<int>(fontSize * 1.25);
        const double startX = bRect.center().x() + (lines.size() - 1) * colStep * 0.5;
        const double startY = bRect.center().y() - textH * 0.5 + rowStep * 0.8;
        for (int c = 0; c < lines.size(); ++c) {
            const QString &colStr = lines[c];
            const double cx = startX - c * colStep;
            for (int r = 0; r < colStr.length(); ++r) {
                const QString ch = colStr.mid(r, 1);
                const int cw = fm.horizontalAdvance(ch);
                p.drawText(QPointF(cx - cw * 0.5, startY + r * rowStep), ch);
            }
        }
    } else {
        p.drawText(bRect.adjusted(padX * 0.4, padY * 0.4, -padX * 0.4, -padY * 0.4),
                   Qt::AlignCenter | Qt::TextWordWrap, text);
    }

    p.end();
    return img;
}

inline void openSmartBalloonDialog(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image()) {
        QMessageBox::information(win, QStringLiteral("Globo Inteligente — Marina Studio"),
                                 QStringLiteral("Abre o crea primero un documento para insertar globos."));
        return;
    }
    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Globo Inteligente Autoajustable (Texto + Manga Vertical) — Marina Studio"));
    dlg.resize(520, 560);
    auto *lay = new QVBoxLayout(&dlg);

    auto *preview = new QLabel(&dlg);
    preview->setMinimumHeight(210);
    preview->setAlignment(Qt::AlignCenter);
    preview->setStyleSheet(QStringLiteral("background:#2b2f38; border:1px solid #444; border-radius:6px;"));
    lay->addWidget(preview, 1);

    auto *edText = new QPlainTextEdit(&dlg);
    edText->setMaximumHeight(76);
    edText->setPlainText(QStringLiteral("¡Esto es\nMarina Studio!"));
    lay->addWidget(edText);

    auto *row1 = new QHBoxLayout();
    auto *cbStyle = new QComboBox(&dlg);
    cbStyle->addItems({QStringLiteral("Óvalo Manga"), QStringLiteral("Pensamiento (Nube)"), QStringLiteral("Grito (Picos)"), QStringLiteral("Narración")});
    auto *cbTail = new QComboBox(&dlg);
    cbTail->addItems({QStringLiteral("Sin cola"), QStringLiteral("Cola Abajo-Izq"), QStringLiteral("Cola Abajo-Der"), QStringLiteral("Cola Arriba-Izq"), QStringLiteral("Cola Arriba-Der")});
    cbTail->setCurrentIndex(1);
    auto *cbFont = new QFontComboBox(&dlg);
    cbFont->setCurrentFont(QFont(QStringLiteral("Segoe UI")));
    row1->addWidget(cbStyle, 1); row1->addWidget(cbTail, 1); row1->addWidget(cbFont, 1);
    lay->addLayout(row1);

    auto *row2 = new QHBoxLayout();
    auto *chkVert = new QCheckBox(QStringLiteral("Texto Vertical Manga (Der→Izq)"), &dlg);
    auto *spFont = new QSpinBox(&dlg); spFont->setRange(10, 72); spFont->setValue(24); spFont->setPrefix(QStringLiteral("Letra: "));
    auto *spBord = new QSpinBox(&dlg); spBord->setRange(1, 12); spBord->setValue(4); spBord->setPrefix(QStringLiteral("Borde: "));
    row2->addWidget(chkVert, 1); row2->addWidget(spFont); row2->addWidget(spBord);
    lay->addLayout(row2);

    auto *btnAdd = new QPushButton(QStringLiteral("✦ Insertar Globo Autoajustado en el Lienzo"), &dlg);
    btnAdd->setStyleSheet(QStringLiteral("background:#3a608a; color:#fff; font-weight:600; padding:7px;"));
    lay->addWidget(btnAdd);

    auto refreshPreview = [&]() {
        QImage b = renderSmartBalloon(edText->toPlainText(), cbStyle->currentIndex(), chkVert->isChecked(),
                                      spFont->value(), cbTail->currentIndex(), spBord->value(), cbFont->currentFont().family());
        preview->setPixmap(QPixmap::fromImage(b.scaled(std::max(64, preview->width() - 16), std::max(64, preview->height() - 16),
                                                       Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    };
    QObject::connect(edText, &QPlainTextEdit::textChanged, &dlg, refreshPreview);
    QObject::connect(cbStyle, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { refreshPreview(); });
    QObject::connect(cbTail,  QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, [&](int) { refreshPreview(); });
    QObject::connect(cbFont,  &QFontComboBox::currentFontChanged, &dlg, [&](const QFont &) { refreshPreview(); });
    QObject::connect(chkVert, &QCheckBox::toggled, &dlg, [&](bool) { refreshPreview(); });
    QObject::connect(spFont,  QOverload<int>::of(&QSpinBox::valueChanged), &dlg, [&](int) { refreshPreview(); });
    QObject::connect(spBord,  QOverload<int>::of(&QSpinBox::valueChanged), &dlg, [&](int) { refreshPreview(); });

    QObject::connect(btnAdd, &QPushButton::clicked, &dlg, [&]() {
        QImage b = renderSmartBalloon(edText->toPlainText(), cbStyle->currentIndex(), chkVert->isChecked(),
                                      spFont->value(), cbTail->currentIndex(), spBord->value(), cbFont->currentFont().family());
        QImage layerImg(vm->image()->size(), QImage::Format_ARGB32);
        layerImg.fill(Qt::transparent);
        QPainter p(&layerImg);
        p.drawImage((layerImg.width() - b.width()) / 2, (layerImg.height() - b.height()) / 2, b);
        p.end();
        MarinaComicStudio::addQImageAsNewLayer(vm, layerImg, QStringLiteral("Globo Inteligente"));
        dlg.accept();
    });

    QTimer::singleShot(30, &dlg, refreshPreview);
    dlg.exec();
}

// ============================================================================
// 2. Live Animated 2D Camera with Cubic Bézier Easing + Real-Time Preview & MP4 Export
// ============================================================================
inline double evalEasing(double t, int mode)
{
    t = std::max(0.0, std::min(1.0, t));
    if (mode == 1) return t * t * (3.0 - 2.0 * t);              // Cubic Bézier Ease-In-Out
    if (mode == 2) return 1.0 - std::pow(1.0 - t, 3.0);         // Dramatic Ease-Out
    return t;                                                   // Linear
}

inline QImage render2DCameraFrame(const QImage &src, int outW, int outH, double cxNorm, double cyNorm, double zoom, double rotDeg)
{
    QImage out(outW, outH, QImage::Format_RGB32);
    out.fill(Qt::black);
    QPainter p(&out);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.translate(outW * 0.5, outH * 0.5);
    p.rotate(rotDeg);
    const double baseSc = std::max(static_cast<double>(outW) / std::max(1, src.width()),
                                   static_cast<double>(outH) / std::max(1, src.height())) * zoom;
    p.scale(baseSc, baseSc);
    p.translate(-src.width() * cxNorm, -src.height() * cyNorm);
    p.drawImage(0, 0, src);
    p.end();
    return out;
}

inline void openLive2DCameraDialog(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image() || !vm->image()->projection()) {
        QMessageBox::information(win, QStringLiteral("Cámara 2D Animada — Marina Studio"),
                                 QStringLiteral("Abre un lienzo primero para animar la Cámara 2D."));
        return;
    }

    KisImageSP img = vm->image();
    const QImage fullCanvas = img->projection()->convertToQImage(nullptr, img->bounds());
    const QImage previewSrc = fullCanvas.scaled(640, 640, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Cámara 2D Animada en Vivo (Curvas Bézier + MP4) — Marina Studio"));
    dlg.resize(600, 560);
    auto *lay = new QVBoxLayout(&dlg);

    auto *lblPrev = new QLabel(&dlg);
    lblPrev->setFixedHeight(230);
    lblPrev->setAlignment(Qt::AlignCenter);
    lblPrev->setStyleSheet(QStringLiteral("background:#15181e; border:1px solid #444; border-radius:6px;"));
    lay->addWidget(lblPrev);

    auto *playRow = new QHBoxLayout();
    auto *btnPlay = new QPushButton(QStringLiteral("▶ Previsualizar en Vivo"), &dlg);
    btnPlay->setCheckable(true);
    auto *slTime = new QSlider(Qt::Horizontal, &dlg); slTime->setRange(0, 100); slTime->setValue(0);
    auto *lblT = new QLabel(QStringLiteral("0%"), &dlg); lblT->setFixedWidth(34);
    playRow->addWidget(btnPlay); playRow->addWidget(slTime, 1); playRow->addWidget(lblT);
    lay->addLayout(playRow);

    auto makeRow = [&](const QString &lbl, int lo, int hi, int v1, int v2) -> QPair<QSpinBox*, QSpinBox*> {
        auto *r = new QHBoxLayout();
        r->addWidget(new QLabel(lbl, &dlg));
        auto *a = new QSpinBox(&dlg); a->setRange(lo, hi); a->setValue(v1); a->setPrefix(QStringLiteral("Inicio: "));
        auto *b = new QSpinBox(&dlg); b->setRange(lo, hi); b->setValue(v2); b->setPrefix(QStringLiteral("Fin: "));
        r->addWidget(a, 1); r->addWidget(b, 1);
        lay->addLayout(r);
        return {a, b};
    };

    auto zoomAB = makeRow(QStringLiteral("Zoom (%):"),    50, 350, 100, 155);
    auto panXAB = makeRow(QStringLiteral("Centro X (%):"), 10, 90,  50,  54);
    auto panYAB = makeRow(QStringLiteral("Centro Y (%):"), 10, 90,  50,  42);
    auto rotAB  = makeRow(QStringLiteral("Rotación (°):"), -45, 45, 0,   4);

    auto *optRow = new QHBoxLayout();
    auto *cbEase = new QComboBox(&dlg);
    cbEase->addItems({QStringLiteral("Lineal"), QStringLiteral("Bézier Ease-In-Out"), QStringLiteral("Ease-Out Dramático")});
    cbEase->setCurrentIndex(1);
    auto *cbRes = new QComboBox(&dlg);
    cbRes->addItems({QStringLiteral("1920×1080 (Full HD)"), QStringLiteral("1280×720 (HD)"), QStringLiteral("Resolución Nativa")});
    auto *spFrames = new QSpinBox(&dlg); spFrames->setRange(12, 300); spFrames->setValue(60); spFrames->setSuffix(QStringLiteral(" f"));
    auto *spFps = new QSpinBox(&dlg); spFps->setRange(12, 60); spFps->setValue(24); spFps->setSuffix(QStringLiteral(" fps"));
    optRow->addWidget(cbEase, 1); optRow->addWidget(cbRes, 1); optRow->addWidget(spFrames); optRow->addWidget(spFps);
    lay->addLayout(optRow);

    auto *chkUseTimeline = new QCheckBox(QStringLiteral("Avanzar fotogramas de la Línea de Tiempo de Animación al exportar"), &dlg);
    chkUseTimeline->setChecked(img->animationInterface() && img->animationInterface()->hasAnimation());
    lay->addWidget(chkUseTimeline);

    auto *btnExport = new QPushButton(QStringLiteral("🎬 Exportar Cámara 2D a MP4 (FFmpeg integrado)"), &dlg);
    btnExport->setStyleSheet(QStringLiteral("background:#3a608a; color:#fff; font-weight:600; padding:7px;"));
    lay->addWidget(btnExport);

    auto renderAt = [&](double tNorm) {
        const double e = evalEasing(tNorm, cbEase->currentIndex());
        const double zm = (zoomAB.first->value() + (zoomAB.second->value() - zoomAB.first->value()) * e) / 100.0;
        const double cx = (panXAB.first->value() + (panXAB.second->value() - panXAB.first->value()) * e) / 100.0;
        const double cy = (panYAB.first->value() + (panYAB.second->value() - panYAB.first->value()) * e) / 100.0;
        const double rt = rotAB.first->value() + (rotAB.second->value() - rotAB.first->value()) * e;
        QImage fr = render2DCameraFrame(previewSrc, 410, 222, cx, cy, zm, rt);
        lblPrev->setPixmap(QPixmap::fromImage(fr));
        lblT->setText(QStringLiteral("%1%").arg(static_cast<int>(tNorm * 100)));
    };

    auto *timer = new QTimer(&dlg);
    timer->setInterval(40);
    QObject::connect(timer, &QTimer::timeout, &dlg, [&]() {
        int next = (slTime->value() + 2) % 101;
        slTime->setValue(next);
    });
    QObject::connect(btnPlay, &QPushButton::toggled, &dlg, [timer, btnPlay](bool on) {
        btnPlay->setText(on ? QStringLiteral("⏸ Pausar") : QStringLiteral("▶ Previsualizar en Vivo"));
        if (on) timer->start(); else timer->stop();
    });
    QObject::connect(slTime, &QSlider::valueChanged, &dlg, [&](int v) { renderAt(v / 100.0); });

    QObject::connect(btnExport, &QPushButton::clicked, &dlg, [&]() {
        const QString ff = QCoreApplication::applicationDirPath() + QStringLiteral("/ffmpeg.exe");
        if (!QFile::exists(ff)) {
            QMessageBox::warning(&dlg, QStringLiteral("FFmpeg no encontrado"),
                                 QStringLiteral("No se encontró ffmpeg.exe junto a MarinaStudio.exe."));
            return;
        }
        const QString outMp4 = QFileDialog::getSaveFileName(
            &dlg, QStringLiteral("Guardar Video de Cámara 2D"),
            QStandardPaths::writableLocation(QStandardPaths::DesktopLocation) + QStringLiteral("/marina_camara2d.mp4"),
            QStringLiteral("Video MP4 (*.mp4)"));
        if (outMp4.isEmpty()) return;

        QTemporaryDir tmp;
        if (!tmp.isValid()) return;

        int outW = 1920, outH = 1080;
        if (cbRes->currentIndex() == 1) { outW = 1280; outH = 720; }
        else if (cbRes->currentIndex() == 2) {
            outW = (img->width()  / 2) * 2;
            outH = (img->height() / 2) * 2;
        }

        btnExport->setEnabled(false);
        const int nFrames = spFrames->value();
        auto *ai = img->animationInterface();
        const bool animMode = chkUseTimeline->isChecked() && ai && ai->hasAnimation();
        const int origTime = ai ? ai->currentTime() : 0;

        for (int i = 0; i < nFrames; ++i) {
            QImage frameSrc = fullCanvas;
            if (animMode) {
                ai->switchCurrentTimeAsync(origTime + i);
                img->waitForDone();
                if (img->projection()) frameSrc = img->projection()->convertToQImage(nullptr, img->bounds());
            }
            const double t = static_cast<double>(i) / std::max(1, nFrames - 1);
            const double e = evalEasing(t, cbEase->currentIndex());
            const double zm = (zoomAB.first->value() + (zoomAB.second->value() - zoomAB.first->value()) * e) / 100.0;
            const double cx = (panXAB.first->value() + (panXAB.second->value() - panXAB.first->value()) * e) / 100.0;
            const double cy = (panYAB.first->value() + (panYAB.second->value() - panYAB.first->value()) * e) / 100.0;
            const double rt = rotAB.first->value() + (rotAB.second->value() - rotAB.first->value()) * e;
            QImage fr = render2DCameraFrame(frameSrc, outW, outH, cx, cy, zm, rt);
            fr.save(tmp.path() + QStringLiteral("/f_%1.png").arg(i, 4, 10, QLatin1Char('0')), "PNG");
            btnExport->setText(QStringLiteral("Renderizando frame %1/%2...").arg(i + 1).arg(nFrames));
            QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        }
        if (animMode) { ai->switchCurrentTimeAsync(origTime); img->waitForDone(); }

        btnExport->setText(QStringLiteral("Codificando MP4 con FFmpeg..."));
        QProcess proc;
        QEventLoop waitLoop;
        QObject::connect(&proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), &waitLoop, &QEventLoop::quit);
        proc.start(ff, {QStringLiteral("-y"), QStringLiteral("-framerate"), QString::number(spFps->value()),
                        QStringLiteral("-i"), tmp.path() + QStringLiteral("/f_%04d.png"),
                        QStringLiteral("-c:v"), QStringLiteral("libx264"), QStringLiteral("-pix_fmt"), QStringLiteral("yuv420p"),
                        outMp4});
        if (proc.waitForStarted(3000)) waitLoop.exec();
        btnExport->setEnabled(true);
        btnExport->setText(QStringLiteral("🎬 Exportar Cámara 2D a MP4 (FFmpeg integrado)"));

        if (proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0 && QFile::exists(outMp4)) {
            QMessageBox::information(&dlg, QStringLiteral("Cámara 2D Exportada"),
                                     QStringLiteral("Video MP4 generado (%1×%2):\n%3").arg(outW).arg(outH).arg(outMp4));
        } else {
            QMessageBox::warning(&dlg, QStringLiteral("Error al exportar Cámara 2D"),
                                 QStringLiteral("FFmpeg devolvió un error:\n%1").arg(QString::fromUtf8(proc.readAllStandardError()).right(350)));
        }
    });

    renderAt(0.0);
    dlg.exec();
}

} // namespace MarinaSmartBalloonsCam

#endif // MARINASTUDIO_SMART_BALLOONS_AND_CAM_H
