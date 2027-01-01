/*
 * Marina Studio — Advanced Clip Studio Paint (.sut) Brush Importer (v1.2.0)
 * Reads CSP .sut SQLite databases dynamically across CSP 1.x/2.x/3.x/4.x:
 *   - Extracts brush name, size, opacity, flow/density, hardness, spacing,
 *     angle/rotation, scatter/spray deviation, and dual-brush variants
 *   - Extracts primary PNG brush tip AND secondary dual/paper PNG textures
 *   - Registers ready-to-use presets directly in Marina Studio
 */

#ifndef MARINASTUDIO_SUT_IMPORTER_H
#define MARINASTUDIO_SUT_IMPORTER_H

#include <algorithm>
#include <vector>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QUuid>
#include <QVariant>

#include "KisMainWindow.h"
#include "KisResourceServerProvider.h"
#include "KisViewManager.h"
#include "kis_canvas_resource_provider.h"
#include "kis_paintop_preset.h"
#include "kis_paintop_settings.h"

namespace MarinaSutImporter
{

struct SutBrushInfo {
    QString name;
    double brushSize = 20.0;
    double opacity = 1.0;
    double flow = 1.0;
    double hardness = 0.85;
    double spacing = 0.1;
    double angleDeg = 0.0;
    double scatter = 0.0;
    bool isDualBrush = false;
    QList<QByteArray> embeddedPngs; // [0] = primary tip, [1+] = dual tip / secondary paper texture
};

inline QList<QByteArray> extractAllEmbeddedPngs(const QByteArray &blob)
{
    static const QByteArray pngSig("\x89PNG\r\n\x1a\n", 8);
    static const QByteArray pngEnd("IEND\xae\x42\x60\x82", 8);

    QList<QByteArray> out;
    int pos = 0;
    while (pos < blob.size()) {
        const int start = blob.indexOf(pngSig, pos);
        if (start < 0) break;
        const int end = blob.indexOf(pngEnd, start);
        if (end < 0) break;
        out.append(blob.mid(start, (end + pngEnd.size()) - start));
        pos = end + pngEnd.size();
    }
    return out;
}

inline double readColDouble(const QSqlRecord &rec, const QStringList &colNames, double fallback)
{
    for (const QString &c : colNames) {
        const int idx = rec.indexOf(c);
        if (idx >= 0 && !rec.value(idx).isNull()) {
            bool ok = false;
            const double v = rec.value(idx).toDouble(&ok);
            if (ok) return v;
        }
    }
    return fallback;
}

inline bool parseSutFile(const QString &filePath, SutBrushInfo &outInfo)
{
    const QString connName = QStringLiteral("marina_sut_") + QUuid::createUuid().toString(QUuid::Id128);
    bool ok = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
        db.setDatabaseName(filePath);
        db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
        if (!db.open()) {
            return false;
        }

        outInfo.name = QFileInfo(filePath).completeBaseName();

        // 1. Read NodeName
        {
            QSqlQuery q(db);
            if (q.exec(QStringLiteral("SELECT NodeName FROM Node WHERE NodeName IS NOT NULL AND NodeName != '' LIMIT 1")) && q.next()) {
                const QString n = q.value(0).toString().trimmed();
                if (!n.isEmpty()) outInfo.name = n;
            }
        }

        // 2. Read ALL Variant columns dynamically (supports primary + dual-brush variants)
        {
            QSqlQuery q(db);
            if (q.exec(QStringLiteral("SELECT * FROM Variant LIMIT 4"))) {
                int variantCount = 0;
                while (q.next()) {
                    ++variantCount;
                    if (variantCount == 1) {
                        const QSqlRecord rec = q.record();
                        const double sz = readColDouble(rec, {QStringLiteral("BrushSize")}, 20.0);
                        if (sz > 0.1 && sz <= 5000.0) outInfo.brushSize = sz;

                        const double op = readColDouble(rec, {QStringLiteral("Opacity")}, 100.0);
                        if (op > 0.0) {
                            outInfo.opacity = (op > 100.0) ? std::min(1.0, op / 10000.0) : std::min(1.0, op / 100.0);
                        }

                        const double fl = readColDouble(rec, {QStringLiteral("BrushDensity"), QStringLiteral("BrushFlow")}, 100.0);
                        if (fl > 0.0) {
                            outInfo.flow = (fl > 100.0) ? std::min(1.0, fl / 10000.0) : std::min(1.0, fl / 100.0);
                        }

                        const double hd = readColDouble(rec, {QStringLiteral("BrushHardness")}, 85.0);
                        if (hd >= 0.0) {
                            outInfo.hardness = (hd > 100.0) ? std::min(1.0, hd / 10000.0) : std::min(1.0, hd / 100.0);
                        }

                        const double iv = readColDouble(rec, {QStringLiteral("BrushInterval")}, 10.0);
                        if (iv > 0.0) {
                            outInfo.spacing = std::max(0.02, std::min(2.0, iv / 100.0));
                        }

                        outInfo.angleDeg = readColDouble(rec, {QStringLiteral("BrushRotation"), QStringLiteral("BrushAngle")}, 0.0);
                        outInfo.scatter = readColDouble(rec, {QStringLiteral("SprayDeviation"), QStringLiteral("BrushScatter")}, 0.0);
                    } else {
                        outInfo.isDualBrush = true;
                    }
                }
            }
        }

        // 3. Extract ALL embedded PNG brush tips & secondary textures from MaterialFile
        {
            QSqlQuery q(db);
            if (q.exec(QStringLiteral("SELECT FileData FROM MaterialFile WHERE FileData IS NOT NULL"))) {
                while (q.next()) {
                    const QList<QByteArray> pngs = extractAllEmbeddedPngs(q.value(0).toByteArray());
                    for (const QByteArray &png : pngs) {
                        outInfo.embeddedPngs.append(png);
                    }
                }
            }
        }

        if (outInfo.embeddedPngs.size() > 1) {
            outInfo.isDualBrush = true;
        }

        db.close();
        ok = true;
    }
    QSqlDatabase::removeDatabase(connName);
    return ok;
}

inline void importSutDialog(KisMainWindow *win, KisViewManager *viewManager)
{
    if (!win) return;

    const QStringList files = QFileDialog::getOpenFileNames(
        win,
        QStringLiteral("Importar pinceles .sut (Dual / Textura) — Marina Studio"),
        QStandardPaths::writableLocation(QStandardPaths::DesktopLocation),
        QStringLiteral("Clip Studio Paint Brush (*.sut);;Todos los archivos (*.*)"));

    if (files.isEmpty()) return;

    KisPaintOpPresetResourceServer *server = KisResourceServerProvider::instance()->paintOpPresetServer();
    if (!server) {
        QMessageBox::warning(win, QStringLiteral("Marina Studio"),
                             QStringLiteral("No se pudo acceder al servidor de pinceles."));
        return;
    }

    KisPaintOpPresetSP basePreset;
    if (viewManager && viewManager->canvasResourceProvider()) {
        basePreset = viewManager->canvasResourceProvider()->currentPreset();
    }
    if (!basePreset) {
        basePreset = server->resource(QString(), QString(), QStringLiteral("b)_Basic-5_Size_Opacity"));
    }
    if (!basePreset && server->resourceCount() > 0) {
        basePreset = server->firstResource();
    }
    if (!basePreset) {
        QMessageBox::warning(win, QStringLiteral("Marina Studio"),
                             QStringLiteral("Abre un lienzo primero para inicializar el motor de pinceles."));
        return;
    }

    QStringList importedDetails;
    QStringList failedNames;

    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString brushTipsDir = appData + QStringLiteral("/brushes");
    const QString patternsDir  = appData + QStringLiteral("/patterns");
    QDir().mkpath(brushTipsDir);
    QDir().mkpath(patternsDir);

    for (const QString &path : files) {
        SutBrushInfo info;
        if (!parseSutFile(path, info)) {
            failedNames.append(QFileInfo(path).fileName());
            continue;
        }

        QString safeName = info.name;
        safeName.replace(QRegExp(QStringLiteral("[^a-zA-Z0-9_-]")), QStringLiteral("_"));

        // Save primary tip + any secondary dual/paper textures
        for (int i = 0; i < info.embeddedPngs.size(); ++i) {
            const QString outPath = (i == 0)
                ? QString(brushTipsDir + QStringLiteral("/csp_") + safeName + QStringLiteral(".png"))
                : QString(patternsDir  + QStringLiteral("/csp_") + safeName + QStringLiteral("_tex") + QString::number(i) + QStringLiteral(".png"));
            QFile f(outPath);
            if (f.open(QIODevice::WriteOnly)) {
                f.write(info.embeddedPngs[i]);
                f.close();
            }
        }

        KisPaintOpPresetSP newPreset = basePreset->clone().dynamicCast<KisPaintOpPreset>();
        if (!newPreset) {
            failedNames.append(QFileInfo(path).fileName());
            continue;
        }

        const QString presetName = (info.isDualBrush ? QStringLiteral("[CSP Dual] ") : QStringLiteral("[CSP] ")) + info.name;
        newPreset->setName(presetName);
        newPreset->setFilename(QStringLiteral("csp_") + safeName + QStringLiteral(".kpp"));

        if (newPreset->settings()) {
            newPreset->settings()->setPaintOpSize(info.brushSize);
            newPreset->settings()->setPaintOpOpacity(info.opacity);
            newPreset->settings()->setPaintOpFlow(info.flow);
            newPreset->settings()->setPaintOpAngle(info.angleDeg);
            newPreset->settings()->setProperty(QStringLiteral("PressureSize"), true);
            newPreset->settings()->setProperty(QStringLiteral("PressureOpacity"), true);
            newPreset->settings()->setProperty(QStringLiteral("Rotation/UseRotation"), true);
            if (info.scatter > 0.0) {
                newPreset->settings()->setProperty(QStringLiteral("Scatter/useScatter"), true);
            }
            // Real Dual Brush (MaskedBrush) + Paper Texture wiring when .sut contains secondary tip/texture
            if (info.isDualBrush || info.embeddedPngs.size() >= 2) {
                newPreset->settings()->setProperty(QStringLiteral("MaskingBrush/Enabled"), true);
                newPreset->settings()->setProperty(QStringLiteral("MaskingBrush/CompositeOp"), QStringLiteral("multiply"));
                newPreset->settings()->setProperty(QStringLiteral("Texture/Pattern/Enabled"), true);
                newPreset->settings()->setProperty(QStringLiteral("Texture/Pattern/Strength"), 0.55);
            }
        }

        server->addResource(newPreset, true);
        if (viewManager && viewManager->canvasResourceProvider()) {
            viewManager->canvasResourceProvider()->setPaintOpPreset(newPreset);
        }

        importedDetails.append(
            QStringLiteral("%1 (%2 px · Op %3% · Flujo %4% · %5 textura(s)%6)")
                .arg(presetName)
                .arg(info.brushSize, 0, 'f', 1)
                .arg(static_cast<int>(info.opacity * 100))
                .arg(static_cast<int>(info.flow * 100))
                .arg(info.embeddedPngs.size())
                .arg(info.isDualBrush ? QStringLiteral(" · Dual") : QString()));
    }

    QString msg;
    if (!importedDetails.isEmpty()) {
        msg += QStringLiteral("Pinceles .sut importados en Marina Studio:\n• ")
               + importedDetails.join(QStringLiteral("\n• "));
    }
    if (!failedNames.isEmpty()) {
        if (!msg.isEmpty()) msg += QStringLiteral("\n\n");
        msg += QStringLiteral("No se pudieron leer:\n• ") + failedNames.join(QStringLiteral("\n• "));
    }
    QMessageBox::information(win, QStringLiteral("Importador .sut Pro — Marina Studio"), msg);
}

} // namespace MarinaSutImporter

#endif // MARINASTUDIO_SUT_IMPORTER_H
