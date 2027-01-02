/*
 * Marina Studio — Multi-Page Comic / Manga Story Editor EX (v1.10.0)
 * Surpasses Clip Studio Paint EX Story Management (free & native):
 *   - Multi-page chapter project (story.json + page images/documents) with Manga B4 / Comic A4 / Webtoon presets
 *   - Visual thumbnail grid with add, duplicate, reorder, delete & double-click open on canvas
 *   - Double-Page Spread preview respecting Manga (Right-to-Left) or Western (Left-to-Right) reading order
 *   - 1-Click Print-Ready Multi-Page PDF Exporter (QPdfWriter) with optional crop marks & page numbers
 *   - 1-Click Webtoon / Tapas Auto-Slicer (800x1280 numbered vertical strips)
 */

#ifndef MARINASTUDIO_STORY_EDITOR_H
#define MARINASTUDIO_STORY_EDITOR_H

#include <algorithm>

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QIcon>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QPen>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStandardPaths>
#include <QVBoxLayout>
#include <QWidget>

#include "KisDocument.h"
#include "KisMainWindow.h"
#include "KisPart.h"
#include "KisViewManager.h"
#include "MarinaComicEditorialPro.h"
#include "kis_image.h"
#include "kis_paint_device.h"

namespace MarinaStoryEditor
{

struct StoryProject {
    QString folder;
    QString title = QStringLiteral("Capítulo 01");
    int pageWidth = 2100;
    int pageHeight = 2970;
    bool rightToLeft = true; // Manga default
    int nextPageId = 1;      // Monotonic counter prevents ever overwriting deleted/existing pages
    QStringList pages;       // Relative filenames (.kra or .png) inside folder

    static QString previewPathFor(const QString &dir, const QString &rel) {
        if (rel.endsWith(QLatin1String(".kra"), Qt::CaseInsensitive)) {
            const QString png = dir + QLatin1Char('/') + QFileInfo(rel).completeBaseName() + QStringLiteral(".png");
            if (QFile::exists(png)) return png;
        }
        return dir + QLatin1Char('/') + rel;
    }

    bool saveManifest() const {
        if (folder.isEmpty()) return false;
        QJsonObject o;
        o.insert(QStringLiteral("title"), title);
        o.insert(QStringLiteral("width"), pageWidth);
        o.insert(QStringLiteral("height"), pageHeight);
        o.insert(QStringLiteral("rtl"), rightToLeft);
        o.insert(QStringLiteral("nextPageId"), nextPageId);
        QJsonArray arr;
        for (const QString &p : pages) arr.append(p);
        o.insert(QStringLiteral("pages"), arr);
        QFile f(folder + QStringLiteral("/story.json"));
        if (!f.open(QIODevice::WriteOnly)) return false;
        f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
        return true;
    }

    bool loadManifest(const QString &dir) {
        QFile f(dir + QStringLiteral("/story.json"));
        if (!f.open(QIODevice::ReadOnly)) return false;
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        folder = dir;
        title = o.value(QStringLiteral("title")).toString(QStringLiteral("Capítulo"));
        pageWidth = o.value(QStringLiteral("width")).toInt(2100);
        pageHeight = o.value(QStringLiteral("height")).toInt(2970);
        rightToLeft = o.value(QStringLiteral("rtl")).toBool(true);
        pages.clear();
        for (const QJsonValue &v : o.value(QStringLiteral("pages")).toArray()) {
            const QString rel = v.toString();
            if (!rel.isEmpty()) pages.append(rel);
        }
        nextPageId = std::max(o.value(QStringLiteral("nextPageId")).toInt(pages.size() + 1), pages.size() + 1);
        return true;
    }

    QString allocateUniqueBaseName() {
        while (true) {
            const QString base = QStringLiteral("page_%1").arg(nextPageId++, 3, 10, QLatin1Char('0'));
            if (!QFile::exists(folder + QLatin1Char('/') + base + QStringLiteral(".png")) &&
                !QFile::exists(folder + QLatin1Char('/') + base + QStringLiteral(".kra"))) {
                return base;
            }
        }
    }
};

inline QImage createBlankComicPage(int w, int h, int pageNum)
{
    QImage img(w, h, QImage::Format_RGB32);
    img.fill(Qt::white);
    QPainter p(&img);
    // Subtle non-intrusive cyan safe-area & bleed guide border
    const int bleed = std::max(24, w / 28);
    const int safe = bleed * 2;
    p.setPen(QPen(QColor(180, 220, 248), 2, Qt::DashLine));
    p.drawRect(bleed, bleed, w - bleed * 2, h - bleed * 2);
    p.setPen(QPen(QColor(195, 228, 250), 2, Qt::SolidLine));
    p.drawRect(safe, safe, w - safe * 2, h - safe * 2);
    p.setPen(QColor(160, 175, 195));
    p.setFont(QFont(QStringLiteral("Segoe UI"), std::max(14, w / 75)));
    p.drawText(QRect(0, h - bleed + 2, w, bleed - 4), Qt::AlignCenter, QString::number(pageNum));
    return img;
}

inline bool exportChapterToPrintPdf(const StoryProject &proj, const QString &pdfPath, bool cropMarks, bool pageNumbers, bool cmykProof)
{
    if (proj.pages.isEmpty() || pdfPath.isEmpty()) return false;
    QPdfWriter writer(pdfPath);
    writer.setResolution(300);
    // Match project's real physical page dimensions (300 dpi -> mm) instead of forcing A4!
    const double wMm = std::max(80.0, (proj.pageWidth  / 300.0) * 25.4);
    const double hMm = std::max(80.0, (proj.pageHeight / 300.0) * 25.4);
    writer.setPageSize(QPageSize(QSizeF(wMm, hMm), QPageSize::Millimeter));
    writer.setPageMargins(QMarginsF(0, 0, 0, 0), QPageLayout::Millimeter);
    QPainter painter(&writer);
    if (!painter.isActive()) return false;

    const QRect pageRect = painter.viewport();
    for (int i = 0; i < proj.pages.size(); ++i) {
        if (i > 0) writer.newPage();
        QImage pg(StoryProject::previewPathFor(proj.folder, proj.pages[i]));
        if (pg.isNull()) continue;
        if (cmykProof) pg = MarinaComicEditorial::convertToCmykPrintProof(pg);

        const QRect drawRc = cropMarks ? pageRect.adjusted(70, 70, -70, -70) : pageRect;
        QImage scaled = pg.scaled(drawRc.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        const int ox = drawRc.x() + (drawRc.width() - scaled.width()) / 2;
        const int oy = drawRc.y() + (drawRc.height() - scaled.height()) / 2;
        painter.drawImage(ox, oy, scaled);

        if (cropMarks) {
            painter.setPen(QPen(Qt::black, 2));
            const int x1 = ox, y1 = oy, x2 = ox + scaled.width(), y2 = oy + scaled.height();
            const int m = 42, gap = 10;
            // 4 corner registration crop marks
            painter.drawLine(x1 - m, y1, x1 - gap, y1); painter.drawLine(x1, y1 - m, x1, y1 - gap);
            painter.drawLine(x2 + gap, y1, x2 + m, y1); painter.drawLine(x2, y1 - m, x2, y1 - gap);
            painter.drawLine(x1 - m, y2, x1 - gap, y2); painter.drawLine(x1, y2 + gap, x1, y2 + m);
            painter.drawLine(x2 + gap, y2, x2 + m, y2); painter.drawLine(x2, y2 + gap, x2, y2 + m);
        }
        if (pageNumbers) {
            painter.setPen(QColor(60, 60, 60));
            painter.setFont(QFont(QStringLiteral("Segoe UI"), 9));
            painter.drawText(QRect(0, pageRect.height() - 62, pageRect.width(), 44),
                             Qt::AlignCenter, QString::number(i + 1));
        }
    }
    painter.end();
    return true;
}

inline int exportChapterToWebtoonSlices(const StoryProject &proj, const QString &outDir, int sliceW = 800, int sliceH = 1280)
{
    if (proj.pages.isEmpty() || outDir.isEmpty()) return 0;
    QDir().mkpath(outDir);
    QVector<QImage> strips;
    int totalH = 0;
    for (const QString &rel : proj.pages) {
        QImage pg(StoryProject::previewPathFor(proj.folder, rel));
        if (pg.isNull()) continue;
        QImage s = pg.scaledToWidth(sliceW, Qt::SmoothTransformation);
        totalH += s.height();
        strips.append(s);
    }
    if (strips.isEmpty() || totalH <= 0) return 0;

    QImage combined(sliceW, totalH, QImage::Format_RGB32);
    combined.fill(Qt::white);
    QPainter cp(&combined);
    int curY = 0;
    for (const QImage &s : strips) {
        cp.drawImage(0, curY, s);
        curY += s.height();
    }
    cp.end();

    int count = 0;
    for (int y = 0; y < totalH; y += sliceH) {
        const int h = std::min(sliceH, totalH - y);
        QImage slice = combined.copy(0, y, sliceW, h);
        ++count;
        const QString fname = QStringLiteral("%1/webtoon_%2.png")
                                  .arg(outDir)
                                  .arg(count, 3, 10, QLatin1Char('0'));
        slice.save(fname, "PNG");
    }
    return count;
}

inline QDockWidget *createStoryEditorDocker(KisMainWindow *win, KisViewManager *viewManager)
{
    if (auto *existing = win->findChild<QDockWidget *>(QStringLiteral("MarinaStoryEditorDocker"))) {
        return existing;
    }
    auto *dock = new QDockWidget(QStringLiteral("Story"), win);
    dock->setObjectName(QStringLiteral("MarinaStoryEditorDocker"));
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    auto *scroll = new QScrollArea(dock);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *root = new QWidget(scroll);
    auto *lay = new QVBoxLayout(root);
    lay->setContentsMargins(3, 3, 3, 3);
    lay->setSpacing(3);

    auto *rowTop = new QHBoxLayout();
    rowTop->setSpacing(2);
    auto *btnNew    = new QPushButton(QStringLiteral("Nuevo"), root);
    auto *btnOpen   = new QPushButton(QStringLiteral("Abrir"), root);
    auto *btnSpread = new QPushButton(QStringLiteral("Libro 3D"), root);
    btnSpread->setToolTip(QStringLiteral("Vista Previa de Encuadernado de Libro en 3D (Manga Der→Izq o Izq→Der)"));
    rowTop->addWidget(btnNew); rowTop->addWidget(btnOpen); rowTop->addWidget(btnSpread);
    lay->addLayout(rowTop);

    auto *lblChap = new QLabel(QStringLiteral("Sin capítulo — crea o abre uno"), root);
    lblChap->setWordWrap(true);
    lblChap->setStyleSheet(QStringLiteral("font-weight:600; color:#9ec5fe;"));
    lay->addWidget(lblChap);

    auto *grid = new QListWidget(root);
    grid->setMinimumHeight(110);
    grid->setViewMode(QListView::IconMode);
    grid->setIconSize(QSize(64, 90));
    grid->setGridSize(QSize(78, 112));
    grid->setResizeMode(QListView::Adjust);
    grid->setMovement(QListView::Static);
    lay->addWidget(grid, 1);

    auto *rowPg = new QHBoxLayout();
    rowPg->setSpacing(2);
    auto *btnAddPg  = new QPushButton(QStringLiteral("+Pág"), root);
    auto *btnSavePg = new QPushButton(QStringLiteral("Guardar"), root);
    btnSavePg->setToolTip(QStringLiteral("Guarda el lienzo actual en la página seleccionada"));
    auto *btnUp     = new QPushButton(QStringLiteral("◀"), root); btnUp->setFixedWidth(24);
    auto *btnDown   = new QPushButton(QStringLiteral("▶"), root); btnDown->setFixedWidth(24);
    auto *btnDelPg  = new QPushButton(QStringLiteral("✕"), root); btnDelPg->setFixedWidth(24);
    rowPg->addWidget(btnAddPg); rowPg->addWidget(btnSavePg, 1);
    rowPg->addWidget(btnUp); rowPg->addWidget(btnDown); rowPg->addWidget(btnDelPg);
    lay->addLayout(rowPg);

    auto *rowExp = new QHBoxLayout();
    rowExp->setSpacing(2);
    auto *btnPdf = new QPushButton(QStringLiteral("PDF Imprenta"), root);
    auto *btnWeb = new QPushButton(QStringLiteral("Webtoon"), root);
    rowExp->addWidget(btnPdf, 1);
    rowExp->addWidget(btnWeb, 1);
    lay->addLayout(rowExp);

    auto *proj = new StoryProject();
    QObject::connect(dock, &QObject::destroyed, [proj]() { delete proj; });

    auto refreshGrid = [grid, lblChap, proj]() {
        grid->clear();
        if (proj->folder.isEmpty()) {
            lblChap->setText(QStringLiteral("Sin capítulo cargado"));
            return;
        }
        lblChap->setText(QStringLiteral("%1 (%2 págs)").arg(proj->title).arg(proj->pages.size()));
        for (int i = 0; i < proj->pages.size(); ++i) {
            const QString full = StoryProject::previewPathFor(proj->folder, proj->pages[i]);
            QImage th(full);
            QPixmap px = th.isNull()
                ? QPixmap(78, 108)
                : QPixmap::fromImage(th.scaled(78, 108, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            auto *it = new QListWidgetItem(QIcon(px), QStringLiteral("Pág. %1").arg(i + 1));
            grid->addItem(it);
        }
    };

    QObject::connect(btnNew, &QPushButton::clicked, dock, [dock, proj, refreshGrid]() {
        const QString dir = QFileDialog::getExistingDirectory(
            dock, QStringLiteral("Elige carpeta para el nuevo capítulo de Cómic/Manga"),
            QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
        if (dir.isEmpty()) return;

        QDialog dlg(dock);
        dlg.setWindowTitle(QStringLiteral("Configurar Capítulo Multipágina"));
        auto *dl = new QVBoxLayout(&dlg);
        auto *cbFmt = new QComboBox(&dlg);
        cbFmt->addItems({QStringLiteral("Manga B4 (2100×2970)"), QStringLiteral("Cómic A4 (2480×3508)"), QStringLiteral("Webtoon Vertical (800×2560)")});
        auto *spPages = new QSpinBox(&dlg); spPages->setRange(1, 120); spPages->setValue(8);
        auto *chkRtl = new QCheckBox(QStringLiteral("Lectura Manga (Derecha → Izquierda)"), &dlg);
        chkRtl->setChecked(true);
        dl->addWidget(new QLabel(QStringLiteral("Formato de página:"), &dlg)); dl->addWidget(cbFmt);
        dl->addWidget(new QLabel(QStringLiteral("Número de páginas iniciales:"), &dlg)); dl->addWidget(spPages);
        dl->addWidget(chkRtl);
        auto *btnOk = new QPushButton(QStringLiteral("Crear Capítulo"), &dlg);
        QObject::connect(btnOk, &QPushButton::clicked, &dlg, &QDialog::accept);
        dl->addWidget(btnOk);
        if (dlg.exec() != QDialog::Accepted) return;

        proj->folder = dir;
        proj->title = QFileInfo(dir).fileName();
        proj->rightToLeft = chkRtl->isChecked();
        if (cbFmt->currentIndex() == 1) { proj->pageWidth = 2480; proj->pageHeight = 3508; }
        else if (cbFmt->currentIndex() == 2) { proj->pageWidth = 800; proj->pageHeight = 2560; }
        else { proj->pageWidth = 2100; proj->pageHeight = 2970; }

        proj->pages.clear();
        proj->nextPageId = 1;
        for (int i = 1; i <= spPages->value(); ++i) {
            const QString base = proj->allocateUniqueBaseName();
            const QString relPng = base + QStringLiteral(".png");
            createBlankComicPage(proj->pageWidth, proj->pageHeight, i).save(dir + QLatin1Char('/') + relPng, "PNG");
            proj->pages.append(relPng);
        }
        proj->saveManifest();
        refreshGrid();
    });

    QObject::connect(btnOpen, &QPushButton::clicked, dock, [dock, proj, refreshGrid]() {
        const QString dir = QFileDialog::getExistingDirectory(
            dock, QStringLiteral("Abrir carpeta de capítulo (story.json)"),
            QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
        if (!dir.isEmpty() && proj->loadManifest(dir)) refreshGrid();
    });

    QObject::connect(btnSpread, &QPushButton::clicked, dock, [dock, proj]() {
        QStringList previewRels;
        for (const QString &rel : proj->pages) {
            previewRels.append(QFileInfo(StoryProject::previewPathFor(proj->folder, rel)).fileName());
        }
        MarinaComicEditorial::show3DBookBindingPreview(dock, proj->title, proj->folder, previewRels, proj->rightToLeft);
    });

    QObject::connect(grid, &QListWidget::itemDoubleClicked, dock, [win, grid, proj](QListWidgetItem *) {
        const int idx = grid->currentRow();
        if (idx >= 0 && idx < proj->pages.size()) {
            const QString full = proj->folder + QLatin1Char('/') + proj->pages[idx];
            win->openDocument(full, KisMainWindow::None);
        }
    });

    QObject::connect(btnAddPg, &QPushButton::clicked, dock, [proj, refreshGrid]() {
        if (proj->folder.isEmpty()) return;
        const QString base = proj->allocateUniqueBaseName();
        const QString relPng = base + QStringLiteral(".png");
        createBlankComicPage(proj->pageWidth, proj->pageHeight, proj->pages.size() + 1)
            .save(proj->folder + QLatin1Char('/') + relPng, "PNG");
        proj->pages.append(relPng);
        proj->saveManifest();
        refreshGrid();
    });

    QObject::connect(btnSavePg, &QPushButton::clicked, dock, [dock, grid, proj, viewManager, refreshGrid]() {
        const int idx = grid->currentRow();
        if (proj->folder.isEmpty() || idx < 0 || idx >= proj->pages.size() || !viewManager || !viewManager->image() || !viewManager->document()) {
            QMessageBox::information(dock, QStringLiteral("Story Editor"), QStringLiteral("Selecciona una página del capítulo y ten un lienzo abierto."));
            return;
        }
        // Preserve ALL layers, vectors & masks in native .kra + keep crisp .png preview for thumbnails/PDF/Webtoon!
        const QString baseName = QFileInfo(proj->pages[idx]).completeBaseName();
        const QString kraRel   = baseName + QStringLiteral(".kra");
        const QString kraFull  = proj->folder + QLatin1Char('/') + kraRel;
        const QString pngFull  = proj->folder + QLatin1Char('/') + baseName + QStringLiteral(".png");

        viewManager->document()->saveAs(kraFull, QByteArray("application/x-krita"), true);
        KisImageSP img = viewManager->image();
        QImage flat = img->projection()->convertToQImage(nullptr, img->bounds());
        flat.save(pngFull, "PNG");

        proj->pages[idx] = kraRel;
        proj->saveManifest();
        refreshGrid();
        grid->setCurrentRow(idx);
    });

    QObject::connect(btnUp, &QPushButton::clicked, dock, [grid, proj, refreshGrid]() {
        const int idx = grid->currentRow();
        if (idx > 0 && idx < proj->pages.size()) {
            proj->pages.swapItemsAt(idx, idx - 1);
            proj->saveManifest();
            refreshGrid();
            grid->setCurrentRow(idx - 1);
        }
    });
    QObject::connect(btnDown, &QPushButton::clicked, dock, [grid, proj, refreshGrid]() {
        const int idx = grid->currentRow();
        if (idx >= 0 && idx + 1 < proj->pages.size()) {
            proj->pages.swapItemsAt(idx, idx + 1);
            proj->saveManifest();
            refreshGrid();
            grid->setCurrentRow(idx + 1);
        }
    });
    QObject::connect(btnDelPg, &QPushButton::clicked, dock, [dock, grid, proj, refreshGrid]() {
        const int idx = grid->currentRow();
        if (idx < 0 || idx >= proj->pages.size()) return;
        const auto ans = QMessageBox::question(
            dock, QStringLiteral("Quitar página"),
            QStringLiteral("¿Quitar la página %1 del capítulo? (Los archivos originales en disco se conservan por seguridad)").arg(idx + 1));
        if (ans != QMessageBox::Yes) return;
        proj->pages.removeAt(idx);
        proj->saveManifest();
        refreshGrid();
    });

    QObject::connect(btnPdf, &QPushButton::clicked, dock, [dock, proj]() {
        if (proj->pages.isEmpty()) return;
        QDialog opt(dock);
        opt.setWindowTitle(QStringLiteral("Opciones PDF Imprenta — Marina Studio"));
        auto *ol = new QVBoxLayout(&opt);
        auto *chkCrop = new QCheckBox(QStringLiteral("Incluir marcas de corte"), &opt); chkCrop->setChecked(true);
        auto *chkNum  = new QCheckBox(QStringLiteral("Numerar páginas"), &opt); chkNum->setChecked(true);
        auto *chkCmyk = new QCheckBox(QStringLiteral("Simulación CMYK Imprenta (TAC ≤ 300%)"), &opt); chkCmyk->setChecked(false);
        ol->addWidget(chkCrop); ol->addWidget(chkNum); ol->addWidget(chkCmyk);
        auto *bGo = new QPushButton(QStringLiteral("Elegir archivo PDF..."), &opt);
        QObject::connect(bGo, &QPushButton::clicked, &opt, &QDialog::accept);
        ol->addWidget(bGo);
        if (opt.exec() != QDialog::Accepted) return;

        const QString out = QFileDialog::getSaveFileName(
            dock, QStringLiteral("Exportar Capítulo a PDF de Imprenta"),
            proj->folder + QLatin1Char('/') + proj->title + QStringLiteral(".pdf"),
            QStringLiteral("PDF Imprenta (*.pdf)"));
        if (!out.isEmpty() && exportChapterToPrintPdf(*proj, out, chkCrop->isChecked(), chkNum->isChecked(), chkCmyk->isChecked())) {
            QMessageBox::information(dock, QStringLiteral("PDF Imprenta listo"),
                                     QStringLiteral("Exportado con dimensiones reales del proyecto:\n%1").arg(out));
        }
    });

    QObject::connect(btnWeb, &QPushButton::clicked, dock, [dock, proj]() {
        if (proj->pages.isEmpty()) return;
        const QString outDir = QFileDialog::getExistingDirectory(
            dock, QStringLiteral("Carpeta de salida para cortes Webtoon (800×1280)"), proj->folder);
        if (outDir.isEmpty()) return;
        const int slices = exportChapterToWebtoonSlices(*proj, outDir);
        QMessageBox::information(dock, QStringLiteral("Exportación Webtoon lista"),
                                 QStringLiteral("Generados %1 cortes verticales (800×1280 px) en:\n%2").arg(slices).arg(outDir));
    });

    scroll->setWidget(root);
    dock->setWidget(scroll);
    return dock;
}

} // namespace MarinaStoryEditor

#endif // MARINASTUDIO_STORY_EDITOR_H
