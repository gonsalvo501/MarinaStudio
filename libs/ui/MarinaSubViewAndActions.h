/*
 * Marina Studio — Sub View (Reference + Eyedropper + Auto Palette) & Auto Actions (v1.8.0)
 * Native C++/Qt dockers matching & surpassing Clip Studio Paint:
 *   - Sub View: multi-image reference viewer, zoom/pan/rotate/flip H, direct 1-click eyedropper
 *     to active brush foreground color, and 1-click 12-color dominant palette extractor.
 *   - Auto Actions: 1-click macro engine persisted in JSON + 8 built-in pro manga/illustration actions
 *     including Live Multi-Layer Liquify directly on the main canvas.
 */

#ifndef MARINASTUDIO_SUBVIEW_AND_ACTIONS_H
#define MARINASTUDIO_SUBVIEW_AND_ACTIONS_H

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

#include <QAction>
#include <QColor>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QStandardPaths>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWidget>

#include <KoCanvasResourceProvider.h>
#include <KoColor.h>
#include <KoColorSpaceRegistry.h>
#include <KoCompositeOpRegistry.h>
#include <KoToolManager.h>
#include <kactioncollection.h>

#include "KisMainWindow.h"
#include "KisViewManager.h"
#include "MarinaComicAndLayerPro.h"
#include "kis_group_layer.h"
#include "kis_image.h"
#include "kis_node_manager.h"
#include "kis_paint_device.h"
#include "kis_paint_layer.h"

namespace MarinaSubViewActions
{

inline void setActiveFgColor(KisViewManager *viewManager, const QColor &c)
{
    if (!viewManager || !viewManager->canvasResourceProvider() || !c.isValid()) return;
    KoColor kc(c, KoColorSpaceRegistry::instance()->rgb8());
    viewManager->canvasResourceProvider()->setFGColor(kc);
}

// ============================================================================
// 1. Sub View Interactive Reference Canvas (Eyedropper + Zoom/Rotate/Flip)
// ============================================================================
class SubViewCanvas : public QWidget
{
public:
    QImage image;
    float zoom = 1.0f;
    float panX = 0.0f;
    float panY = 0.0f;
    int rotDeg = 0;
    bool flipH = false;
    QColor lastPicked;
    std::function<void(const QColor &)> onColorPicked;

    explicit SubViewCanvas(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumSize(120, 95);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setCursor(Qt::CrossCursor);
        setMouseTracking(true);
    }

    void setImage(const QImage &img) {
        image = img;
        zoom = 1.0f;
        panX = 0.0f;
        panY = 0.0f;
        rotDeg = 0;
        flipH = false;
        update();
    }

    QImage transformedImage() const {
        if (image.isNull()) return QImage();
        QTransform tr;
        if (flipH) tr.scale(-1.0, 1.0);
        if (rotDeg != 0) tr.rotate(rotDeg);
        return (flipH || rotDeg != 0) ? image.transformed(tr, Qt::SmoothTransformation) : image;
    }

    QRectF computeDrawRect(const QImage &src) const {
        if (src.isNull() || width() <= 0 || height() <= 0) return QRectF();
        const float sx = static_cast<float>(width()) / static_cast<float>(src.width());
        const float sy = static_cast<float>(height()) / static_cast<float>(src.height());
        const float baseScale = std::min(sx, sy) * 0.94f * zoom;
        const float dw = src.width() * baseScale;
        const float dh = src.height() * baseScale;
        const float ox = 0.5f * (width() - dw) + panX;
        const float oy = 0.5f * (height() - dh) + panY;
        return QRectF(ox, oy, dw, dh);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor(34, 37, 44));
        if (image.isNull()) {
            p.setPen(QColor(150, 160, 175));
            p.drawText(rect(), Qt::AlignCenter,
                       QStringLiteral("Sub View\nPulsa '+' para cargar referencias\nClic izquierdo = Cuentagotas"));
            return;
        }
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        const QImage src = transformedImage();
        const QRectF dst = computeDrawRect(src);
        p.drawImage(dst, src);

        if (lastPicked.isValid()) {
            p.setPen(QPen(Qt::white, 1.5));
            p.setBrush(lastPicked);
            p.drawRoundedRect(QRectF(6, height() - 26, 20, 20), 4, 4);
            p.setPen(QColor(225, 232, 240));
            p.setFont(QFont(QStringLiteral("Segoe UI"), 8));
            p.drawText(32, height() - 12, lastPicked.name().toUpper());
        }
    }

    void pickAt(const QPoint &pos) {
        if (image.isNull()) return;
        const QImage src = transformedImage();
        const QRectF dst = computeDrawRect(src);
        if (!dst.contains(pos)) return;
        const int ix = std::max(0, std::min(src.width() - 1,
            static_cast<int>(((pos.x() - dst.left()) / dst.width()) * src.width())));
        const int iy = std::max(0, std::min(src.height() - 1,
            static_cast<int>(((pos.y() - dst.top()) / dst.height()) * src.height())));
        lastPicked = src.pixelColor(ix, iy);
        if (onColorPicked) onColorPicked(lastPicked);
        update();
    }

    void mousePressEvent(QMouseEvent *ev) override {
        lastMouse = ev->pos();
        if (ev->button() == Qt::LeftButton) {
            picking = true;
            pickAt(ev->pos());
        } else if (ev->button() == Qt::RightButton || ev->button() == Qt::MiddleButton) {
            panning = true;
        }
    }

    void mouseMoveEvent(QMouseEvent *ev) override {
        const QPoint d = ev->pos() - lastMouse;
        lastMouse = ev->pos();
        if (picking) {
            pickAt(ev->pos());
        } else if (panning) {
            panX += d.x();
            panY += d.y();
            update();
        }
    }

    void mouseReleaseEvent(QMouseEvent *) override {
        picking = false;
        panning = false;
    }

    void wheelEvent(QWheelEvent *ev) override {
        const float factor = (ev->angleDelta().y() > 0) ? 1.15f : (1.0f / 1.15f);
        zoom = std::max(0.25f, std::min(12.0f, zoom * factor));
        update();
    }

private:
    QPoint lastMouse;
    bool picking = false;
    bool panning = false;
};

// Extract 12 dominant colors from a reference image (quantized histogram clustering)
inline QVector<QColor> extractDominantPalette(const QImage &img, int maxColors = 12)
{
    QVector<QColor> result;
    if (img.isNull()) return result;
    QImage small = img.scaled(96, 96, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                      .convertToFormat(QImage::Format_RGB32);
    struct Bucket { uint64_t r = 0, g = 0, b = 0, count = 0; };
    std::map<int, Bucket> hist;
    for (int y = 0; y < small.height(); ++y) {
        const QRgb *scan = reinterpret_cast<const QRgb *>(small.constScanLine(y));
        for (int x = 0; x < small.width(); ++x) {
            const int r = qRed(scan[x]), g = qGreen(scan[x]), b = qBlue(scan[x]);
            const int key = ((r >> 5) << 6) | ((g >> 5) << 3) | (b >> 5);
            auto &bk = hist[key];
            bk.r += r; bk.g += g; bk.b += b; bk.count += 1;
        }
    }
    std::vector<Bucket> sorted;
    sorted.reserve(hist.size());
    for (const auto &kv : hist) sorted.push_back(kv.second);
    std::sort(sorted.begin(), sorted.end(), [](const Bucket &a, const Bucket &b) { return a.count > b.count; });

    for (const auto &bk : sorted) {
        if (result.size() >= maxColors) break;
        QColor c(static_cast<int>(bk.r / bk.count),
                 static_cast<int>(bk.g / bk.count),
                 static_cast<int>(bk.b / bk.count));
        bool tooClose = false;
        for (const QColor &ex : result) {
            const int dr = c.red() - ex.red(), dg = c.green() - ex.green(), db = c.blue() - ex.blue();
            if (dr * dr + dg * dg + db * db < 900) { tooClose = true; break; }
        }
        if (!tooClose) result.append(c);
    }
    return result;
}

inline QDockWidget *createSubViewDocker(KisMainWindow *win, KisViewManager *viewManager)
{
    if (auto *existing = win->findChild<QDockWidget *>(QStringLiteral("MarinaSubViewDocker"))) {
        return existing;
    }
    auto *dock = new QDockWidget(QStringLiteral("Ref"), win);
    dock->setObjectName(QStringLiteral("MarinaSubViewDocker"));
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    auto *scroll = new QScrollArea(dock);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *root = new QWidget(scroll);
    auto *lay = new QVBoxLayout(root);
    lay->setContentsMargins(3, 3, 3, 3);
    lay->setSpacing(3);

    // Compact 2-row control bar so it fits cleanly in 180px width
    auto *bar1 = new QHBoxLayout();
    bar1->setSpacing(2);
    auto *btnAdd   = new QPushButton(QStringLiteral("+"), root); btnAdd->setFixedWidth(26); btnAdd->setToolTip(QStringLiteral("Cargar imágenes de referencia"));
    auto *btnPrev  = new QPushButton(QStringLiteral("◀"), root); btnPrev->setFixedWidth(24); btnPrev->setToolTip(QStringLiteral("Imagen anterior"));
    auto *btnNext  = new QPushButton(QStringLiteral("▶"), root); btnNext->setFixedWidth(24); btnNext->setToolTip(QStringLiteral("Imagen siguiente"));
    auto *lblIdx   = new QLabel(QStringLiteral("0/0"), root);
    lblIdx->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    bar1->addWidget(btnAdd); bar1->addWidget(btnPrev); bar1->addWidget(btnNext); bar1->addWidget(lblIdx, 1);
    lay->addLayout(bar1);

    auto *bar2 = new QHBoxLayout();
    bar2->setSpacing(2);
    auto *btnFlip  = new QPushButton(QStringLiteral("⇄"), root); btnFlip->setFixedWidth(26); btnFlip->setToolTip(QStringLiteral("Voltear horizontal"));
    auto *btnRot   = new QPushButton(QStringLiteral("↻"), root); btnRot->setFixedWidth(26); btnRot->setToolTip(QStringLiteral("Rotar 90°"));
    auto *btnFit   = new QPushButton(QStringLiteral("1:1"), root); btnFit->setFixedWidth(28); btnFit->setToolTip(QStringLiteral("Ajustar vista"));
    auto *btnPal   = new QPushButton(QStringLiteral("Paleta"), root); btnPal->setToolTip(QStringLiteral("Extraer 12 colores dominantes"));
    bar2->addWidget(btnFlip); bar2->addWidget(btnRot); bar2->addWidget(btnFit); bar2->addWidget(btnPal, 1);
    lay->addLayout(bar2);

    auto *canvas = new SubViewCanvas(root);
    lay->addWidget(canvas, 1);

    // Extracted palette swatches container (2 rows x 6 cols)
    auto *palBox = new QWidget(root);
    auto *palGrid = new QGridLayout(palBox);
    palGrid->setContentsMargins(0, 2, 0, 0);
    palGrid->setSpacing(3);
    lay->addWidget(palBox);

    struct SubViewState {
        QVector<QImage> images;
        int current = -1;
    };
    auto *state = new SubViewState();
    QObject::connect(dock, &QObject::destroyed, [state]() { delete state; });

    auto refreshView = [state, canvas, lblIdx]() {
        if (state->current >= 0 && state->current < state->images.size()) {
            canvas->setImage(state->images[state->current]);
            lblIdx->setText(QStringLiteral("%1/%2").arg(state->current + 1).arg(state->images.size()));
        } else {
            canvas->setImage(QImage());
            lblIdx->setText(QStringLiteral("0/0"));
        }
    };

    canvas->onColorPicked = [viewManager](const QColor &c) {
        setActiveFgColor(viewManager, c);
    };

    QObject::connect(btnAdd, &QPushButton::clicked, dock, [dock, state, refreshView]() {
        const QStringList files = QFileDialog::getOpenFileNames(
            dock, QStringLiteral("Añadir imágenes de referencia a Sub View"),
            QStandardPaths::writableLocation(QStandardPaths::PicturesLocation),
            QStringLiteral("Imágenes (*.png *.jpg *.jpeg *.webp *.bmp)"));
        if (files.isEmpty()) return;
        for (const QString &f : files) {
            QImage img(f);
            if (!img.isNull()) state->images.append(img);
        }
        if (!state->images.isEmpty()) {
            state->current = state->images.size() - 1;
            refreshView();
        }
    });
    QObject::connect(btnPrev, &QPushButton::clicked, dock, [state, refreshView]() {
        if (state->images.isEmpty()) return;
        state->current = (state->current - 1 + state->images.size()) % state->images.size();
        refreshView();
    });
    QObject::connect(btnNext, &QPushButton::clicked, dock, [state, refreshView]() {
        if (state->images.isEmpty()) return;
        state->current = (state->current + 1) % state->images.size();
        refreshView();
    });
    QObject::connect(btnFlip, &QPushButton::clicked, canvas, [canvas]() {
        canvas->flipH = !canvas->flipH; canvas->update();
    });
    QObject::connect(btnRot, &QPushButton::clicked, canvas, [canvas]() {
        canvas->rotDeg = (canvas->rotDeg + 90) % 360; canvas->update();
    });
    QObject::connect(btnFit, &QPushButton::clicked, canvas, [canvas]() {
        canvas->zoom = 1.0f; canvas->panX = 0.0f; canvas->panY = 0.0f; canvas->update();
    });
    QObject::connect(btnPal, &QPushButton::clicked, dock, [canvas, palBox, palGrid, viewManager]() {
        if (canvas->image.isNull()) return;
        while (QLayoutItem *it = palGrid->takeAt(0)) {
            if (it->widget()) it->widget()->deleteLater();
            delete it;
        }
        const QVector<QColor> cols = extractDominantPalette(canvas->image, 12);
        for (int i = 0; i < cols.size(); ++i) {
            const QColor c = cols[i];
            auto *sw = new QPushButton(palBox);
            sw->setFixedHeight(20);
            sw->setToolTip(c.name().toUpper());
            sw->setStyleSheet(QStringLiteral("background-color:%1; border:1px solid #555; border-radius:3px;").arg(c.name()));
            QObject::connect(sw, &QPushButton::clicked, [viewManager, c]() {
                setActiveFgColor(viewManager, c);
            });
            palGrid->addWidget(sw, i / 6, i % 6);
        }
    });

    scroll->setWidget(root);
    dock->setWidget(scroll);
    return dock;
}

// ============================================================================
// 2. Live Multi-Layer Liquify directly on Main Canvas
// ============================================================================
inline void triggerLiveMultiLayerLiquify(KisMainWindow *win, KisViewManager *viewManager)
{
    if (!win || !viewManager || !viewManager->image() || !viewManager->nodeManager()) return;
    KisImageSP image = viewManager->image();
    KisNodeManager *nm = viewManager->nodeManager();

    // Group selected layers (or all visible top-level paint layers) so Transform/Liquify affects all at once
    KisNodeList selected = nm->selectedNodes();
    if (selected.size() <= 1 && image->rootLayer()) {
        KisNodeList visibles;
        for (KisNodeSP ch = image->rootLayer()->firstChild(); ch; ch = ch->nextSibling()) {
            if (ch->visible() && !ch->userLocked()) visibles.append(ch);
        }
        if (visibles.size() > 1) {
            KisGroupLayerSP grp = new KisGroupLayer(image, QStringLiteral("Licuar Multicapa (En Vivo)"), OPACITY_OPAQUE_U8);
            image->addNode(grp, image->rootLayer());
            for (KisNodeSP n : visibles) {
                image->moveNode(n, grp, grp->lastChild());
            }
            nm->slotNonUiActivatedNode(grp);
        }
    } else if (selected.size() > 1) {
        if (QAction *grpAct = win->actionCollection()->action(QStringLiteral("create_quick_group"))) {
            grpAct->trigger();
        }
    }

    // Activate native Transform tool (supports Liquify mode directly on the main canvas!)
    KoToolManager::instance()->switchToolRequested(QStringLiteral("KisToolTransform"));
}

// ============================================================================
// 3. Auto Actions (1-Click Macros + JSON Recorder + 8 Built-In Pro Actions)
// ============================================================================
struct AutoActionDef {
    QString name;
    QString builtinId;        // Non-empty for built-in C++ pro actions
    QStringList actionNames;  // Sequence of KActionCollection action names
};

inline QString autoActionsJsonPath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir + QStringLiteral("/marina_auto_actions.json");
}

inline QVector<AutoActionDef> loadCustomAutoActions()
{
    QVector<AutoActionDef> out;
    QFile f(autoActionsJsonPath());
    if (!f.open(QIODevice::ReadOnly)) return out;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    for (const QJsonValue &v : doc.array()) {
        const QJsonObject o = v.toObject();
        AutoActionDef d;
        d.name = o.value(QStringLiteral("name")).toString();
        for (const QJsonValue &a : o.value(QStringLiteral("steps")).toArray()) {
            d.actionNames.append(a.toString());
        }
        if (!d.name.isEmpty() && !d.actionNames.isEmpty()) out.append(d);
    }
    return out;
}

inline void saveCustomAutoActions(const QVector<AutoActionDef> &list)
{
    QJsonArray arr;
    for (const auto &d : list) {
        if (!d.builtinId.isEmpty()) continue;
        QJsonObject o;
        o.insert(QStringLiteral("name"), d.name);
        QJsonArray steps;
        for (const QString &s : d.actionNames) steps.append(s);
        o.insert(QStringLiteral("steps"), steps);
        arr.append(o);
    }
    QFile f(autoActionsJsonPath());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Indented));
    }
}

inline void runBuiltinAutoAction(const QString &id, KisMainWindow *win, KisViewManager *viewManager)
{
    if (!win || !viewManager) return;
    auto trig = [win](const QString &actName) {
        if (QAction *a = win->actionCollection()->action(actName)) a->trigger();
    };

    if (id == QLatin1String("liquify_multi")) {
        triggerLiveMultiLayerLiquify(win, viewManager);
    } else if (id == QLatin1String("anime_shadow")) {
        if (!viewManager->image() || !viewManager->activeNode()) return;
        KisImageSP img = viewManager->image();
        KisPaintLayerSP sh = new KisPaintLayer(img, QStringLiteral("Sombra Anime (Multiplicar)"), static_cast<quint8>(0.45 * 255));
        sh->setCompositeOpId(COMPOSITE_MULT);
        img->addNode(sh, viewManager->activeNode()->parent(), viewManager->activeNode());
        setActiveFgColor(viewManager, QColor(95, 108, 168));
        viewManager->nodeManager()->slotNonUiActivatedNode(sh);
    } else if (id == QLatin1String("sticker_border")) {
        if (!viewManager->image() || !viewManager->activeNode() || !viewManager->activeNode()->paintDevice()) return;
        KisImageSP img = viewManager->image();
        const QRect rc = img->bounds();
        QImage src = viewManager->activeNode()->paintDevice()->convertToQImage(nullptr, rc.x(), rc.y(), rc.width(), rc.height()).convertToFormat(QImage::Format_ARGB32);
        QImage out(rc.size(), QImage::Format_ARGB32);
        out.fill(Qt::transparent);
        const int rad = std::max(4, std::min(16, rc.width() / 180));
        const int r2 = rad * rad;
        for (int y = 0; y < rc.height(); ++y) {
            const QRgb *cur = reinterpret_cast<const QRgb *>(src.constScanLine(y));
            QRgb *dst = reinterpret_cast<QRgb *>(out.scanLine(y));
            for (int x = 0; x < rc.width(); ++x) {
                if (qAlpha(cur[x]) > 180) continue;
                bool nearOpaque = false;
                for (int dy = -rad; dy <= rad && !nearOpaque; ++dy) {
                    const int ny = y + dy;
                    if (ny < 0 || ny >= rc.height()) continue;
                    const int maxDx = static_cast<int>(std::sqrt(static_cast<double>(r2 - dy * dy)));
                    const QRgb *srow = reinterpret_cast<const QRgb *>(src.constScanLine(ny));
                    const int x0 = std::max(0, x - maxDx), x1 = std::min(rc.width() - 1, x + maxDx);
                    for (int nx = x0; nx <= x1; ++nx) {
                        if (qAlpha(srow[nx]) > 40) { nearOpaque = true; break; }
                    }
                }
                if (nearOpaque) dst[x] = qRgba(255, 255, 255, 255);
            }
        }
        MarinaComicStudio::addQImageAsNewLayer(viewManager, out, QStringLiteral("Borde Sticker Blanco"));
    } else if (id == QLatin1String("bloom_glow")) {
        // Direct synchronous C++ projection copy avoids async activeNode() race condition!
        if (!viewManager->image() || !viewManager->image()->projection()) return;
        QImage vis = viewManager->image()->projection()->convertToQImage(nullptr, viewManager->image()->bounds());
        MarinaComicStudio::addQImageAsNewLayer(viewManager, vis, QStringLiteral("Resplandor Bloom"),
                                               static_cast<quint8>(0.42 * 255), COMPOSITE_SCREEN);
    } else if (id == QLatin1String("blue_sketch")) {
        if (!viewManager->image() || !viewManager->activeNode() || !viewManager->activeNode()->paintDevice()) return;
        KisImageSP img = viewManager->image();
        const QRect rc = img->bounds();
        QImage q = viewManager->activeNode()->paintDevice()->convertToQImage(nullptr, rc.x(), rc.y(), rc.width(), rc.height()).convertToFormat(QImage::Format_ARGB32);
        for (int y = 0; y < q.height(); ++y) {
            QRgb *row = reinterpret_cast<QRgb *>(q.scanLine(y));
            for (int x = 0; x < q.width(); ++x) {
                const int a = qAlpha(row[x]);
                if (a > 0) {
                    const int lum = qGray(row[x]);
                    const int inv = 255 - lum;
                    row[x] = qRgba(std::min(255, 65 + lum / 2), std::min(255, 138 + lum / 3), 245, std::min(a, inv + 35));
                }
            }
        }
        MarinaComicStudio::addQImageAsNewLayer(viewManager, q, QStringLiteral("Boceto Azul"));
    } else if (id == QLatin1String("dup_multiply")) {
        // Direct synchronous C++ copy of active layer avoids async duplicatelayer race condition!
        if (!viewManager->image() || !viewManager->activeNode() || !viewManager->activeNode()->paintDevice()) return;
        const QRect rc = viewManager->image()->bounds();
        QImage copy = viewManager->activeNode()->paintDevice()->convertToQImage(nullptr, rc.x(), rc.y(), rc.width(), rc.height());
        MarinaComicStudio::addQImageAsNewLayer(viewManager, copy, viewManager->activeNode()->name() + QStringLiteral(" (Multiplicar)"),
                                               static_cast<quint8>(0.65 * 255), COMPOSITE_MULT);
    } else if (id == QLatin1String("flatten_copy")) {
        trig(QStringLiteral("new_from_visible"));
    } else if (id == QLatin1String("invert_clear")) {
        trig(QStringLiteral("invert_selection"));
        trig(QStringLiteral("clear"));
    }
}

inline QDockWidget *createAutoActionsDocker(KisMainWindow *win, KisViewManager *viewManager)
{
    if (auto *existing = win->findChild<QDockWidget *>(QStringLiteral("MarinaAutoActionsDocker"))) {
        return existing;
    }
    auto *dock = new QDockWidget(QStringLiteral("Macros"), win);
    dock->setObjectName(QStringLiteral("MarinaAutoActionsDocker"));
    dock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);

    auto *scroll = new QScrollArea(dock);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *root = new QWidget(scroll);
    auto *lay = new QVBoxLayout(root);
    lay->setContentsMargins(3, 3, 3, 3);
    lay->setSpacing(3);

    auto *topRow = new QHBoxLayout();
    topRow->setSpacing(2);
    auto *btnRun = new QPushButton(QStringLiteral("▶ Ejecutar"), root);
    auto *btnNew = new QPushButton(QStringLiteral("+ Macro"), root);
    auto *btnDel = new QPushButton(QStringLiteral("✕"), root);
    btnDel->setFixedWidth(24);
    topRow->addWidget(btnRun, 1);
    topRow->addWidget(btnNew, 1);
    topRow->addWidget(btnDel);
    lay->addLayout(topRow);

    auto *listWidget = new QListWidget(root);
    lay->addWidget(listWidget, 1);

    auto *actions = new QVector<AutoActionDef>({
        {QStringLiteral("✦ Licuar Multicapa en Vivo (Lienzo)"), QStringLiteral("liquify_multi"), {}},
        {QStringLiteral("✦ Sombra Anime (Capa Multiplicar + Color)"), QStringLiteral("anime_shadow"), {}},
        {QStringLiteral("✦ Borde Blanco Tipo Sticker"), QStringLiteral("sticker_border"), {}},
        {QStringLiteral("✦ Resplandor Bloom (Pantalla 42%)"), QStringLiteral("bloom_glow"), {}},
        {QStringLiteral("✦ Convertir Boceto a Tinta Azul"), QStringLiteral("blue_sketch"), {}},
        {QStringLiteral("✦ Duplicar Capa + Multiplicar"), QStringLiteral("dup_multiply"), {}},
        {QStringLiteral("✦ Nueva Capa desde Visible"), QStringLiteral("flatten_copy"), {}},
        {QStringLiteral("✦ Invertir Selección y Borrar Exterior"), QStringLiteral("invert_clear"), {}}
    });
    for (const auto &c : loadCustomAutoActions()) actions->append(c);
    QObject::connect(dock, &QObject::destroyed, [actions]() { delete actions; });

    auto refreshList = [listWidget, actions]() {
        listWidget->clear();
        for (const auto &a : *actions) listWidget->addItem(a.name);
        if (listWidget->count() > 0) listWidget->setCurrentRow(0);
    };
    refreshList();

    auto executeSelected = [listWidget, actions, win, viewManager]() {
        const int row = listWidget->currentRow();
        if (row < 0 || row >= actions->size()) return;
        const AutoActionDef &def = (*actions)[row];
        if (!def.builtinId.isEmpty()) {
            runBuiltinAutoAction(def.builtinId, win, viewManager);
        } else {
            for (const QString &actName : def.actionNames) {
                if (QAction *a = win->actionCollection()->action(actName)) a->trigger();
            }
        }
    };

    QObject::connect(btnRun, &QPushButton::clicked, dock, executeSelected);
    QObject::connect(listWidget, &QListWidget::itemDoubleClicked, dock, [executeSelected](QListWidgetItem *) {
        executeSelected();
    });

    QObject::connect(btnNew, &QPushButton::clicked, dock, [dock, win, actions, refreshList]() {
        QDialog dlg(dock);
        dlg.setWindowTitle(QStringLiteral("Crear Auto-Acción (Macro)"));
        dlg.resize(400, 360);
        auto *dl = new QVBoxLayout(&dlg);
        auto *edName = new QLineEdit(&dlg);
        edName->setPlaceholderText(QStringLiteral("Nombre de la macro (ej. Mi Acabado Rápido)"));
        dl->addWidget(edName);

        auto *edFilter = new QLineEdit(&dlg);
        edFilter->setPlaceholderText(QStringLiteral("Buscar comando para añadir..."));
        dl->addWidget(edFilter);

        auto *allList = new QListWidget(&dlg);
        auto *stepsList = new QListWidget(&dlg);
        QStringList allActs;
        for (QAction *a : win->actionCollection()->actions()) {
            if (!a->objectName().isEmpty() && !a->text().isEmpty()) {
                allActs.append(a->objectName() + QStringLiteral("  —  ") + a->text().remove(QLatin1Char('&')));
            }
        }
        allActs.sort();
        allList->addItems(allActs);

        QObject::connect(edFilter, &QLineEdit::textChanged, &dlg, [allList, allActs](const QString &q) {
            allList->clear();
            for (const QString &s : allActs) {
                if (q.isEmpty() || s.contains(q, Qt::CaseInsensitive)) allList->addItem(s);
            }
        });

        auto *btnAddStep = new QPushButton(QStringLiteral("⬇ Añadir paso a la Macro"), &dlg);
        QObject::connect(btnAddStep, &QPushButton::clicked, &dlg, [allList, stepsList]() {
            if (auto *it = allList->currentItem()) {
                const QString actId = it->text().split(QStringLiteral("  —  ")).first().trimmed();
                stepsList->addItem(actId);
            }
        });

        dl->addWidget(allList, 2);
        dl->addWidget(btnAddStep);
        dl->addWidget(new QLabel(QStringLiteral("Pasos de la macro:"), &dlg));
        dl->addWidget(stepsList, 1);

        auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
        QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
        QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
        dl->addWidget(bb);

        if (dlg.exec() == QDialog::Accepted && !edName->text().trimmed().isEmpty() && stepsList->count() > 0) {
            AutoActionDef def;
            def.name = QStringLiteral("★ ") + edName->text().trimmed();
            for (int i = 0; i < stepsList->count(); ++i) def.actionNames.append(stepsList->item(i)->text());
            actions->append(def);
            saveCustomAutoActions(*actions);
            refreshList();
        }
    });

    QObject::connect(btnDel, &QPushButton::clicked, dock, [listWidget, actions, refreshList]() {
        const int row = listWidget->currentRow();
        if (row < 0 || row >= actions->size()) return;
        if (!(*actions)[row].builtinId.isEmpty()) return; // Protect built-ins
        actions->remove(row);
        saveCustomAutoActions(*actions);
        refreshList();
    });

    scroll->setWidget(root);
    dock->setWidget(scroll);
    return dock;
}

} // namespace MarinaSubViewActions

#endif // MARINASTUDIO_SUBVIEW_AND_ACTIONS_H
