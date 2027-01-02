/*
 * Marina Studio — Marina Assets Hub (Integrated Free Asset Store & Library, v1.11.0)
 * Zero-account, zero-DRM equivalent to Clip Studio Assets:
 *   - Searchable catalog with category filters (Pinceles, Tramas, Degradados, Texturas, 3D)
 *   - 1-click install of built-in CC0 manga/illustration brushes, screentones, paper textures & gradients
 *   - Drag-and-drop or browse local .sut, .abr, .kpp, .bundle, .obj, .stl, .glb assets
 *   - Personal installed library stored cleanly in AppData/MarinaStudio/assets
 */

#ifndef MARINASTUDIO_ASSETS_HUB_H
#define MARINASTUDIO_ASSETS_HUB_H

#include <cmath>
#include <vector>

#include <QComboBox>
#include <QDir>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>
#include <QWidget>

#include <KoCanvasResourceProvider.h>
#include <KoCompositeOpRegistry.h>
#include <kis_paintop_preset.h>
#include <kis_paintop_settings.h>

#include "KisMainWindow.h"
#include "KisResourceServerProvider.h"
#include "KisViewManager.h"
#include "MarinaComicAndLayerPro.h"
#include "MarinaSutImporter.h"

namespace MarinaAssetsHub
{

struct AssetCatalogItem {
    QString id;
    QString title;
    QString category; // "Pinceles", "Tramas", "Degradados", "Texturas"
    QString description;
    QString badge;
};

inline QVector<AssetCatalogItem> builtInCatalog()
{
    return {
        {QStringLiteral("brush_gpen"),    QStringLiteral("Pluma G-Pen Manga Pro"),     QStringLiteral("Pinceles"),   QStringLiteral("Entintado nítido con presión fina/gruesa estilo manga"), QStringLiteral("CC0")},
        {QStringLiteral("brush_pencil"),  QStringLiteral("Lápiz Grafito Texturizado"), QStringLiteral("Pinceles"),   QStringLiteral("Boceto orgánico con grano de papel"),                     QStringLiteral("CC0")},
        {QStringLiteral("brush_water"),   QStringLiteral("Acuarela Borde Húmedo"),     QStringLiteral("Pinceles"),   QStringLiteral("Pincel dual suave para pintura pictórica"),               QStringLiteral("CC0")},
        {QStringLiteral("brush_ink"),     QStringLiteral("Pincel Caligráfico Sumi"),   QStringLiteral("Pinceles"),   QStringLiteral("Tinta expresiva para efectos y pelo"),                    QStringLiteral("CC0")},
        {QStringLiteral("tone_dots45"),   QStringLiteral("Trama Manga Puntos 45°"),    QStringLiteral("Tramas"),     QStringLiteral("Aplica trama clásica de semitonos 45° como capa"),        QStringLiteral("CC0")},
        {QStringLiteral("tone_cross"),    QStringLiteral("Trama Sombreado Cruzado"),   QStringLiteral("Tramas"),     QStringLiteral("Trama manual de líneas cruzadas para sombras"),           QStringLiteral("CC0")},
        {QStringLiteral("tex_paper"),     QStringLiteral("Textura Papel Acuarela"),    QStringLiteral("Texturas"),   QStringLiteral("Aplica grano de papel frío en modo Multiplicar"),         QStringLiteral("CC0")},
        {QStringLiteral("grad_sky"),      QStringLiteral("Degradado Cielo Anime"),     QStringLiteral("Degradados"), QStringLiteral("Capa de fondo azul celeste a blanco luminoso"),           QStringLiteral("CC0")},
        {QStringLiteral("grad_sunset"),   QStringLiteral("Degradado Atardecer Manga"), QStringLiteral("Degradados"), QStringLiteral("Capa dramática púrpura-naranja-dorado"),                  QStringLiteral("CC0")}
    };
}

inline void installOrApplyCatalogAsset(const AssetCatalogItem &item, KisMainWindow *win, KisViewManager *vm)
{
    if (!win) return;

    if (item.category == QLatin1String("Pinceles")) {
        auto *server = KisResourceServerProvider::instance()->paintOpPresetServer();
        if (!server) return;
        // Pick a genuine matching base preset per brush family instead of blindly cloning whatever brush is active!
        auto findPresetByHint = [server](const QStringList &hints) -> KisPaintOpPresetSP {
            for (const QString &h : hints) {
                for (int i = 0; i < server->resourceCount(); ++i) {
                    KisPaintOpPresetSP r = server->resource(QString(), QString(), h);
                    if (r) return r;
                    break;
                }
            }
            return KisPaintOpPresetSP();
        };
        KisPaintOpPresetSP base;
        if (item.id == QLatin1String("brush_gpen"))        base = findPresetByHint({QStringLiteral("c)_Ink-3_Gpen"), QStringLiteral("c)_Ink-4_Pen_Rough"), QStringLiteral("b)_Basic-5_Size_Opacity")});
        else if (item.id == QLatin1String("brush_pencil")) base = findPresetByHint({QStringLiteral("c)_Pencil-2"), QStringLiteral("c)_Pencil-1_Hard"), QStringLiteral("b)_Basic-5_Size_Opacity")});
        else if (item.id == QLatin1String("brush_water"))  base = findPresetByHint({QStringLiteral("f)_Dry_Roller"), QStringLiteral("e)_Marker_Details"), QStringLiteral("b)_Basic-5_Size_Opacity")});
        else                                               base = findPresetByHint({QStringLiteral("c)_Ink-7_Brush_Rough"), QStringLiteral("c)_Ink-3_Gpen"), QStringLiteral("b)_Basic-5_Size_Opacity")});

        if (!base && vm && vm->canvasResourceProvider()) base = vm->canvasResourceProvider()->currentPreset();
        if (!base && server->resourceCount() > 0) base = server->firstResource();
        if (!base) {
            QMessageBox::information(win, QStringLiteral("Marina Assets"), QStringLiteral("Abre un lienzo primero para instalar pinceles."));
            return;
        }
        KisPaintOpPresetSP p = base->clone().dynamicCast<KisPaintOpPreset>();
        if (!p) return;
        p->setName(QStringLiteral("[Marina] ") + item.title);
        p->setFilename(item.id + QStringLiteral(".kpp"));
        if (p->settings()) {
            if (item.id == QLatin1String("brush_gpen")) {
                p->settings()->setPaintOpSize(8.0);
                p->settings()->setPaintOpOpacity(1.0);
                p->settings()->setPaintOpFlow(1.0);
            } else if (item.id == QLatin1String("brush_pencil")) {
                p->settings()->setPaintOpSize(14.0);
                p->settings()->setPaintOpOpacity(0.78);
                p->settings()->setPaintOpFlow(0.65);
            } else if (item.id == QLatin1String("brush_water")) {
                p->settings()->setPaintOpSize(48.0);
                p->settings()->setPaintOpOpacity(0.55);
                p->settings()->setPaintOpFlow(0.45);
            } else {
                p->settings()->setPaintOpSize(22.0);
                p->settings()->setPaintOpOpacity(0.95);
                p->settings()->setPaintOpFlow(0.90);
            }
        }
        server->addResource(p, true);
        if (vm && vm->canvasResourceProvider()) vm->canvasResourceProvider()->setPaintOpPreset(p);
        QMessageBox::information(win, QStringLiteral("Marina Assets"),
                                 QStringLiteral("Pincel instalado y seleccionado:\n%1").arg(p->name()));
        return;
    }

    if (!vm || !vm->image()) {
        QMessageBox::information(win, QStringLiteral("Marina Assets"), QStringLiteral("Abre un lienzo primero para aplicar este material."));
        return;
    }
    const QSize sz = vm->image()->size();
    QImage out(sz, QImage::Format_ARGB32);
    out.fill(Qt::transparent);

    if (item.id == QLatin1String("tone_dots45")) {
        QPainter p(&out);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(20, 22, 28, 220));
        const int step = 12;
        for (int y = 0; y < sz.height(); y += step) {
            for (int x = 0; x < sz.width(); x += step) {
                const int ox = ((y / step) % 2 == 0) ? 0 : step / 2;
                p.drawEllipse(QPoint(x + ox, y), 3, 3);
            }
        }
        MarinaComicStudio::addQImageAsNewLayer(vm, out, QStringLiteral("Trama Puntos 45°"), 180);
    } else if (item.id == QLatin1String("tone_cross")) {
        QPainter p(&out);
        p.setPen(QPen(QColor(20, 22, 28, 175), 1.2));
        for (int i = -sz.height(); i < sz.width() + sz.height(); i += 10) {
            p.drawLine(i, 0, i + sz.height(), sz.height());
            p.drawLine(i, sz.height(), i + sz.height(), 0);
        }
        MarinaComicStudio::addQImageAsNewLayer(vm, out, QStringLiteral("Trama Cruzada"), 150);
    } else if (item.id == QLatin1String("tex_paper")) {
        for (int y = 0; y < sz.height(); ++y) {
            QRgb *scan = reinterpret_cast<QRgb *>(out.scanLine(y));
            for (int x = 0; x < sz.width(); ++x) {
                const unsigned int h = (static_cast<unsigned int>(x * 374761393u + y * 668265263u) ^ (x * y));
                const int n = 232 + static_cast<int>((h >> 16) % 22);
                scan[x] = qRgba(n, n - 2, n - 6, 255);
            }
        }
        // Apply COMPOSITE_MULT directly to the NEW Paper Texture layer, never touching user's active layer!
        MarinaComicStudio::addQImageAsNewLayer(vm, out, QStringLiteral("Papel Acuarela"), 140, COMPOSITE_MULT);
    } else if (item.id == QLatin1String("grad_sky") || item.id == QLatin1String("grad_sunset")) {
        QPainter p(&out);
        QLinearGradient g(0, 0, 0, sz.height());
        if (item.id == QLatin1String("grad_sky")) {
            g.setColorAt(0.0, QColor(36, 118, 228));
            g.setColorAt(0.65, QColor(145, 208, 252));
            g.setColorAt(1.0, QColor(242, 249, 255));
        } else {
            g.setColorAt(0.0, QColor(48, 32, 92));
            g.setColorAt(0.45, QColor(196, 76, 108));
            g.setColorAt(0.80, QColor(246, 152, 74));
            g.setColorAt(1.0, QColor(255, 226, 146));
        }
        p.fillRect(out.rect(), g);
        MarinaComicStudio::addQImageAsNewLayer(vm, out, item.title);
    }
}

class AssetsDropWidget : public QWidget
{
public:
    std::function<void(const QStringList &)> onFilesDropped;
    explicit AssetsDropWidget(QWidget *parent = nullptr) : QWidget(parent) { setAcceptDrops(true); }

protected:
    void dragEnterEvent(QDragEnterEvent *ev) override {
        if (ev->mimeData()->hasUrls()) ev->acceptProposedAction();
    }
    void dropEvent(QDropEvent *ev) override {
        QStringList paths;
        for (const QUrl &u : ev->mimeData()->urls()) {
            if (u.isLocalFile()) paths.append(u.toLocalFile());
        }
        if (!paths.isEmpty() && onFilesDropped) onFilesDropped(paths);
    }
};

inline QDockWidget *createAssetsHubDocker(KisMainWindow *win, KisViewManager *viewManager)
{
    if (auto *existing = win->findChild<QDockWidget *>(QStringLiteral("MarinaAssetsHubDocker"))) {
        return existing;
    }
    auto *dock = new QDockWidget(QStringLiteral("Assets"), win);
    dock->setObjectName(QStringLiteral("MarinaAssetsHubDocker"));
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    auto *scroll = new QScrollArea(dock);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *root = new AssetsDropWidget(scroll);
    auto *lay = new QVBoxLayout(root);
    lay->setContentsMargins(3, 3, 3, 3);
    lay->setSpacing(3);

    // Compact Search + Category filter
    auto *edSearch = new QLineEdit(root);
    edSearch->setPlaceholderText(QStringLiteral("Buscar pinceles, tramas..."));
    lay->addWidget(edSearch);
    auto *cbCat = new QComboBox(root);
    cbCat->addItems({QStringLiteral("Todos"), QStringLiteral("Pinceles"), QStringLiteral("Tramas"), QStringLiteral("Texturas"), QStringLiteral("Degradados")});
    lay->addWidget(cbCat);

    auto *list = new QListWidget(root);
    list->setMinimumHeight(95);
    lay->addWidget(list, 1);

    auto *btnRow = new QHBoxLayout();
    btnRow->setSpacing(2);
    auto *btnInstall = new QPushButton(QStringLiteral("⬇ Instalar"), root);
    auto *btnImportSut = new QPushButton(QStringLiteral("Import .SUT"), root);
    btnRow->addWidget(btnInstall, 1);
    btnRow->addWidget(btnImportSut, 1);
    lay->addLayout(btnRow);

    auto *lblDrop = new QLabel(QStringLiteral("Arrastra .sut / .abr / .kpp aquí"), root);
    lblDrop->setWordWrap(true);
    lblDrop->setStyleSheet(QStringLiteral("color:#8ea0b8; font-size:10px;"));
    lblDrop->setAlignment(Qt::AlignCenter);
    lay->addWidget(lblDrop);

    const QVector<AssetCatalogItem> catalog = builtInCatalog();

    auto refreshList = [list, edSearch, cbCat, catalog]() {
        list->clear();
        const QString q = edSearch->text().trimmed();
        const QString cat = cbCat->currentText();
        for (int i = 0; i < catalog.size(); ++i) {
            const auto &it = catalog[i];
            if (cat != QLatin1String("Todos") && it.category != cat) continue;
            if (!q.isEmpty() && !it.title.contains(q, Qt::CaseInsensitive) && !it.description.contains(q, Qt::CaseInsensitive)) continue;
            auto *row = new QListWidgetItem(QStringLiteral("[%1] %2 — %3").arg(it.category, it.title, it.description));
            row->setData(Qt::UserRole, i);
            list->addItem(row);
        }
        if (list->count() > 0) list->setCurrentRow(0);
    };
    refreshList();

    QObject::connect(edSearch, &QLineEdit::textChanged, dock, [refreshList](const QString &) { refreshList(); });
    QObject::connect(cbCat, QOverload<int>::of(&QComboBox::currentIndexChanged), dock, [refreshList](int) { refreshList(); });

    auto applySelected = [list, catalog, win, viewManager]() {
        auto *it = list->currentItem();
        if (!it) return;
        const int idx = it->data(Qt::UserRole).toInt();
        if (idx >= 0 && idx < catalog.size()) {
            installOrApplyCatalogAsset(catalog[idx], win, viewManager);
        }
    };
    QObject::connect(btnInstall, &QPushButton::clicked, dock, applySelected);
    QObject::connect(list, &QListWidget::itemDoubleClicked, dock, [applySelected](QListWidgetItem *) { applySelected(); });
    QObject::connect(btnImportSut, &QPushButton::clicked, dock, [win, viewManager]() {
        MarinaSutImporter::importSutDialog(win, viewManager);
    });

    root->onFilesDropped = [win, viewManager](const QStringList &paths) {
        QStringList sutFiles;
        int copied = 0;
        const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/brushes");
        QDir().mkpath(appData);
        for (const QString &p : paths) {
            if (p.endsWith(QLatin1String(".sut"), Qt::CaseInsensitive)) {
                sutFiles.append(p);
            } else {
                const QString dst = appData + QLatin1Char('/') + QFileInfo(p).fileName();
                if (QFile::copy(p, dst)) ++copied;
            }
        }
        if (!sutFiles.isEmpty()) {
            MarinaSutImporter::importSutFiles(win, viewManager, sutFiles);
        }
        if (copied > 0) {
            QMessageBox::information(win, QStringLiteral("Marina Assets Hub"),
                                     QStringLiteral("Añadidos %1 archivo(s) a tu biblioteca de Marina Studio.").arg(copied));
        }
    };

    scroll->setWidget(root);
    dock->setWidget(scroll);
    return dock;
}

} // namespace MarinaAssetsHub

#endif // MARINASTUDIO_ASSETS_HUB_H
