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

#include <QBuffer>
#include <QByteArray>
#include <QDir>
#include <QDomDocument>
#include <QDomElement>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QUuid>
#include <QVariant>

#include <KisBrushServerProvider.h>
#include <KisGlobalResourcesInterface.h>
#include <KoPattern.h>
#include <KoResourceServerProvider.h>
#include <kis_png_brush.h>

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

inline void importSutFiles(KisMainWindow *win, KisViewManager *viewManager, const QStringList &files)
{
    if (!win || files.isEmpty()) return;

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

    auto *brushServer = KisBrushServerProvider::instance() ? KisBrushServerProvider::instance()->brushServer() : nullptr;
    auto *patServer   = KoResourceServerProvider::instance() ? KoResourceServerProvider::instance()->patternServer() : nullptr;

    for (const QString &path : files) {
        SutBrushInfo info;
        if (!parseSutFile(path, info)) {
            failedNames.append(QFileInfo(path).fileName());
            continue;
        }

        QString safeName = info.name;
        safeName.replace(QRegularExpression(QStringLiteral("[^a-zA-Z0-9_-]")), QStringLiteral("_"));

        KisBrushSP loadedTip;
        KoPatternSP loadedTex;

        // Register real KisPngBrush tip & KoPattern paper texture into resource servers!
        for (int i = 0; i < info.embeddedPngs.size(); ++i) {
            const QString fname = (i == 0)
                ? QStringLiteral("csp_%1.png").arg(safeName)
                : QStringLiteral("csp_%1_tex%2.png").arg(safeName).arg(i);
            const QString outPath = (i == 0)
                ? (brushTipsDir + QLatin1Char('/') + fname)
                : (patternsDir  + QLatin1Char('/') + fname);
            QFile f(outPath);
            if (f.open(QIODevice::WriteOnly)) {
                f.write(info.embeddedPngs[i]);
                f.close();
            }

            if (i == 0 && brushServer) {
                QSharedPointer<KisPngBrush> pb(new KisPngBrush(outPath));
                QByteArray copy = info.embeddedPngs[i];
                QBuffer buf(&copy);
                buf.open(QIODevice::ReadOnly);
                if (pb->loadFromDevice(&buf, KisGlobalResourcesInterface::instance()) && pb->valid()) {
                    pb->setName(QStringLiteral("csp_") + safeName);
                    pb->setFilename(fname);
                    pb->setSpacing(info.spacing);
                    brushServer->addResource(pb, true);
                    loadedTip = pb;
                }
            } else if (i == 1 && patServer) {
                KoPatternSP pat(new KoPattern(outPath));
                QByteArray copy = info.embeddedPngs[i];
                QBuffer buf(&copy);
                buf.open(QIODevice::ReadOnly);
                if (pat->loadFromDevice(&buf, KisGlobalResourcesInterface::instance()) && pat->valid()) {
                    pat->setName(QStringLiteral("csp_tex_") + safeName);
                    pat->setFilename(fname);
                    patServer->addResource(pat, true);
                    loadedTex = pat;
                }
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
            // Bind REAL extracted PNG tip into brush_definition XML!
            if (loadedTip) {
                QDomDocument d;
                QDomElement e = d.createElement(QStringLiteral("Brush"));
                loadedTip->toXML(d, e);
                d.appendChild(e);
                newPreset->settings()->setProperty(QStringLiteral("brush_definition"), d.toString());
            }
            newPreset->settings()->setPaintOpSize(info.brushSize);
            newPreset->settings()->setPaintOpOpacity(info.opacity);
            newPreset->settings()->setPaintOpFlow(info.flow);
            newPreset->settings()->setPaintOpAngle(info.angleDeg);

            // Bind REAL secondary PNG texture using exact verified KisTextureOptionData keys!
            if (loadedTex) {
                newPreset->settings()->setProperty(QStringLiteral("Texture/Pattern/Enabled"), true);
                newPreset->settings()->setProperty(QStringLiteral("Texture/Pattern/PatternMD5Sum"), loadedTex->md5Sum());
                newPreset->settings()->setProperty(QStringLiteral("Texture/Pattern/PatternFileName"), loadedTex->filename());
                newPreset->settings()->setProperty(QStringLiteral("Texture/Pattern/Name"), loadedTex->name());
                newPreset->settings()->setProperty(QStringLiteral("Texture/Pattern/Scale"), 1.0);
                newPreset->settings()->setProperty(QStringLiteral("Texture/Pattern/TexturingMode"), 0);
            }
            if (info.isDualBrush && loadedTip) {
                newPreset->settings()->setProperty(QStringLiteral("MaskingBrush/MaskingCompositeOp"), QStringLiteral("multiply"));
            }
        }

        server->addResource(newPreset, true);
        if (viewManager && viewManager->canvasResourceProvider()) {
            viewManager->canvasResourceProvider()->setPaintOpPreset(newPreset);
        }

        importedDetails.append(
            QStringLiteral("%1 (%2 px · Op %3% · Flujo %4% · Punta PNG: %5%6)")
                .arg(presetName)
                .arg(info.brushSize, 0, 'f', 1)
                .arg(static_cast<int>(info.opacity * 100))
                .arg(static_cast<int>(info.flow * 100))
                .arg(loadedTip ? QStringLiteral("Sí") : QStringLiteral("Base"))
                .arg(loadedTex ? QStringLiteral(" · Textura vinculada") : QString()));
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

inline void importSutDialog(KisMainWindow *win, KisViewManager *viewManager)
{
    if (!win) return;
    const QStringList files = QFileDialog::getOpenFileNames(
        win,
        QStringLiteral("Importar pinceles .sut (Punta PNG + Textura) — Marina Studio"),
        QStandardPaths::writableLocation(QStandardPaths::DesktopLocation),
        QStringLiteral("Clip Studio Paint Brush (*.sut);;Todos los archivos (*.*)"));
    importSutFiles(win, viewManager, files);
}

} // namespace MarinaSutImporter

#endif // MARINASTUDIO_SUT_IMPORTER_H
