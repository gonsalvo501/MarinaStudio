/*
 * Marina Studio — Advanced Rulers & Perspective Assistants Suite (v2.6.0)
 * 1-click creation of magnetized native painting assistants:
 *   - 1-Point, 2-Point, 3-Point Perspective Rulers
 *   - Fisheye Perspective Ruler ("fisheye-point")
 *   - Parallel Lines, Radial Focus Lines, Concentric Ellipses & Curve Spline
 *   - Clear All Rulers
 */

#ifndef MARINASTUDIO_RULERS_PRO_H
#define MARINASTUDIO_RULERS_PRO_H

#include <QDialog>
#include <QGridLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPointF>
#include <QPushButton>
#include <QVBoxLayout>

#include "KisMainWindow.h"
#include "KisViewManager.h"
#include "canvas/kis_canvas2.h"
#include "kis_image.h"
#include "kis_painting_assistant.h"
#include "kis_painting_assistants_decoration.h"

namespace MarinaRulersPro
{

inline bool addNativeAssistant(KisViewManager *vm, const QString &factoryId, const QVector<QPair<QPointF, HandleType>> &handles)
{
    if (!vm || !vm->canvasBase() || !vm->image()) return false;
    auto deco = vm->canvasBase()->paintingAssistantsDecoration();
    if (!deco) return false;
    KisPaintingAssistantFactory *fac = KisPaintingAssistantFactoryRegistry::instance()->get(factoryId);
    if (!fac) return false;
    KisPaintingAssistantSP asst(fac->createPaintingAssistant());
    if (!asst) return false;
    KisImageSP img = vm->image();
    for (const auto &h : handles) {
        // KisPaintingAssistant handles live in Document coordinates (PostScript points = px / res)!
        asst->addHandle(new KisPaintingAssistantHandle(img->pixelToDocument(h.first)), h.second);
    }
    deco->addAssistant(asst);
    deco->setVisible(true);
    deco->setAssistantVisible(true);
    return true;
}

inline void createPerspectivePreset(KisViewManager *vm, int points)
{
    if (!vm || !vm->image()) return;
    const double w = vm->image()->width();
    const double h = vm->image()->height();
    const double hy = h * 0.45;

    if (points == 1) {
        // Pass ONLY the main vanishing point NORMAL handle; VanishingPointAssistant auto-creates all 4 valid SIDE handles safely!
        addNativeAssistant(vm, QStringLiteral("vanishing point"), {
            {QPointF(w * 0.50, hy), HandleType::NORMAL}
        });
    } else if (points == 2) {
        addNativeAssistant(vm, QStringLiteral("two point"), {
            {QPointF(w * 0.08, hy), HandleType::NORMAL},
            {QPointF(w * 0.92, hy), HandleType::NORMAL},
            {QPointF(w * 0.50, hy + h * 0.25), HandleType::NORMAL}
        });
    } else if (points == 3) {
        addNativeAssistant(vm, QStringLiteral("two point"), {
            {QPointF(w * 0.06, hy * 0.85), HandleType::NORMAL},
            {QPointF(w * 0.94, hy * 0.85), HandleType::NORMAL},
            {QPointF(w * 0.50, hy + h * 0.20), HandleType::NORMAL}
        });
        addNativeAssistant(vm, QStringLiteral("vanishing point"), {
            {QPointF(w * 0.50, h * 1.15), HandleType::NORMAL}
        });
    }
}

inline void openRulersProDialog(KisMainWindow *win, KisViewManager *vm)
{
    if (!vm || !vm->image() || !vm->canvasBase()) {
        QMessageBox::information(win, QStringLiteral("Reglas Avanzadas — Marina Studio"),
                                 QStringLiteral("Abre un lienzo primero para añadir reglas imantadas."));
        return;
    }

    const double w = vm->image()->width();
    const double h = vm->image()->height();

    QDialog dlg(win);
    dlg.setWindowTitle(QStringLiteral("Reglas Avanzadas Imantadas — Marina Studio"));
    dlg.setMinimumWidth(420);
    auto *lay = new QVBoxLayout(&dlg);
    lay->addWidget(new QLabel(QStringLiteral("Añade reglas reales imantadas directamente al lienzo (activa 'Ajustar a asistentes' en tu pincel):"), &dlg));

    auto *grid = new QGridLayout();
    auto addBtn = [&](int r, int c, const QString &text, std::function<void()> fn) {
        auto *b = new QPushButton(text, &dlg);
        b->setMinimumHeight(34);
        QObject::connect(b, &QPushButton::clicked, &dlg, [fn, &dlg]() { fn(); dlg.accept(); });
        grid->addWidget(b, r, c);
    };

    addBtn(0, 0, QStringLiteral("Perspectiva 1 Punto"), [vm]() { createPerspectivePreset(vm, 1); });
    addBtn(0, 1, QStringLiteral("Perspectiva 2 Puntos"), [vm]() { createPerspectivePreset(vm, 2); });
    addBtn(1, 0, QStringLiteral("Perspectiva 3 Puntos"), [vm]() { createPerspectivePreset(vm, 3); });
    addBtn(1, 1, QStringLiteral("Ojo de Pez (Fisheye)"), [vm, w, h]() {
        addNativeAssistant(vm, QStringLiteral("fisheye-point"), {
            {QPointF(w * 0.12, h * 0.50), HandleType::NORMAL},
            {QPointF(w * 0.88, h * 0.50), HandleType::NORMAL},
            {QPointF(w * 0.50, h * 0.15), HandleType::NORMAL}
        });
    });
    addBtn(2, 0, QStringLiteral("Líneas Paralelas"), [vm, w, h]() {
        addNativeAssistant(vm, QStringLiteral("parallel ruler"), {
            {QPointF(w * 0.25, h * 0.50), HandleType::NORMAL},
            {QPointF(w * 0.75, h * 0.35), HandleType::NORMAL}
        });
    });
    addBtn(2, 1, QStringLiteral("Elipses Concéntricas"), [vm, w, h]() {
        addNativeAssistant(vm, QStringLiteral("concentric ellipse"), {
            {QPointF(w * 0.25, h * 0.50), HandleType::NORMAL},
            {QPointF(w * 0.75, h * 0.50), HandleType::NORMAL},
            {QPointF(w * 0.50, h * 0.28), HandleType::NORMAL}
        });
    });
    addBtn(3, 0, QStringLiteral("Curva Especial (Spline)"), [vm, w, h]() {
        addNativeAssistant(vm, QStringLiteral("spline"), {
            {QPointF(w * 0.18, h * 0.65), HandleType::NORMAL},
            {QPointF(w * 0.38, h * 0.25), HandleType::NORMAL},
            {QPointF(w * 0.62, h * 0.75), HandleType::NORMAL},
            {QPointF(w * 0.82, h * 0.35), HandleType::NORMAL}
        });
    });
    addBtn(3, 1, QStringLiteral("Plano 4 Puntos (Cuadrícula)"), [vm, w, h]() {
        addNativeAssistant(vm, QStringLiteral("perspective"), {
            {QPointF(w * 0.25, h * 0.28), HandleType::NORMAL},
            {QPointF(w * 0.75, h * 0.28), HandleType::NORMAL},
            {QPointF(w * 0.88, h * 0.78), HandleType::NORMAL},
            {QPointF(w * 0.12, h * 0.78), HandleType::NORMAL}
        });
    });

    lay->addLayout(grid);

    auto *bClear = new QPushButton(QStringLiteral("✕ Limpiar Todas las Reglas del Lienzo"), &dlg);
    QObject::connect(bClear, &QPushButton::clicked, &dlg, [vm, &dlg]() {
        if (vm->canvasBase()->paintingAssistantsDecoration()) {
            vm->canvasBase()->paintingAssistantsDecoration()->removeAll();
        }
        dlg.accept();
    });
    lay->addWidget(bClear);
    dlg.exec();
}

} // namespace MarinaRulersPro

#endif // MARINASTUDIO_RULERS_PRO_H
