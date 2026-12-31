/*
 * Marina Studio Native Clip Studio Paint (.sut) Brush Importer
 * Reads CSP .sut SQLite databases, extracts brush metadata & embedded PNG tips,
 * and registers them directly as usable presets in Marina Studio.
 */

#ifndef MARINASTUDIO_SUT_IMPORTER_H
#define MARINASTUDIO_SUT_IMPORTER_H

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QSqlDatabase>
#include <QSqlQuery>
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
    QByteArray embeddedPng;
};

inline QByteArray extractEmbeddedPng(const QByteArray &blob)
{
    static const QByteArray pngSig("\x89PNG\r\n\x1a\n", 8);
    static const QByteArray pngEnd("IEND\xae\x42\x60\x82", 8);

    const int start = blob.indexOf(pngSig);
    if (start < 0) {
        return {};
    }
    const int end = blob.indexOf(pngEnd, start);
    if (end < 0) {
        return {};
    }
    return blob.mid(start, (end + pngEnd.size()) - start);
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

        // 1. Read NodeName from Node table
        {
            QSqlQuery q(db);
            if (q.exec(QStringLiteral("SELECT NodeName FROM Node WHERE NodeName IS NOT NULL AND NodeName != '' LIMIT 1")) && q.next()) {
                const QString n = q.value(0).toString().trimmed();
                if (!n.isEmpty()) {
                    outInfo.name = n;
                }
            }
        }

        // 2. Read BrushSize / Opacity from Variant table
        {
            QSqlQuery q(db);
            if (q.exec(QStringLiteral("SELECT BrushSize, Opacity FROM Variant LIMIT 1")) && q.next()) {
                const double sz = q.value(0).toDouble();
                if (sz > 0.1 && sz <= 5000.0) {
                    outInfo.brushSize = sz;
                }
                const double op = q.value(1).toDouble();
                if (op > 0.0) {
                    // CSP stores opacity either as 0..100 or 0..10000
                    outInfo.opacity = (op > 100.0) ? std::min(1.0, op / 10000.0) : std::min(1.0, op / 100.0);
                }
            }
        }

        // 3. Scan MaterialFile.FileData for embedded PNG brush tip
        {
            QSqlQuery q(db);
            if (q.exec(QStringLiteral("SELECT FileData FROM MaterialFile WHERE FileData IS NOT NULL"))) {
                while (q.next()) {
                    const QByteArray png = extractEmbeddedPng(q.value(0).toByteArray());
                    if (!png.isEmpty()) {
                        outInfo.embeddedPng = png;
                        break;
                    }
                }
            }
        }

        db.close();
        ok = true;
    }
    QSqlDatabase::removeDatabase(connName);
    return ok;
}

inline void importSutDialog(KisMainWindow *win, KisViewManager *viewManager)
{
    if (!win) {
        return;
    }

    const QStringList files = QFileDialog::getOpenFileNames(
        win,
        QStringLiteral("Importar pinceles de Clip Studio Paint (.sut) — Marina Studio"),
        QStandardPaths::writableLocation(QStandardPaths::DesktopLocation),
        QStringLiteral("Clip Studio Paint Brush (*.sut);;Todos los archivos (*.*)"));

    if (files.isEmpty()) {
        return;
    }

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

    QStringList importedNames;
    QStringList failedNames;

    const QString brushTipsDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/brushes");
    QDir().mkpath(brushTipsDir);

    for (const QString &path : files) {
        SutBrushInfo info;
        if (!parseSutFile(path, info)) {
            failedNames.append(QFileInfo(path).fileName());
            continue;
        }

        // Save extracted PNG brush tip if present
        if (!info.embeddedPng.isEmpty()) {
            QString safeTip = info.name;
            safeTip.replace(QRegExp(QStringLiteral("[^a-zA-Z0-9_-]")), QStringLiteral("_"));
            QFile tipFile(brushTipsDir + QStringLiteral("/csp_") + safeTip + QStringLiteral(".png"));
            if (tipFile.open(QIODevice::WriteOnly)) {
                tipFile.write(info.embeddedPng);
                tipFile.close();
            }
        }

        KisPaintOpPresetSP newPreset = basePreset->clone().dynamicCast<KisPaintOpPreset>();
        if (!newPreset) {
            failedNames.append(QFileInfo(path).fileName());
            continue;
        }

        const QString presetName = QStringLiteral("[CSP] ") + info.name;
        QString safeFile = info.name;
        safeFile.replace(QRegExp(QStringLiteral("[^a-zA-Z0-9_-]")), QStringLiteral("_"));
        newPreset->setName(presetName);
        newPreset->setFilename(QStringLiteral("csp_") + safeFile + QStringLiteral(".kpp"));

        if (newPreset->settings()) {
            newPreset->settings()->setPaintOpSize(info.brushSize);
            newPreset->settings()->setPaintOpOpacity(info.opacity);
        }

        server->addResource(newPreset, true);
        if (viewManager && viewManager->canvasResourceProvider()) {
            viewManager->canvasResourceProvider()->setPaintOpPreset(newPreset);
        }
        importedNames.append(presetName + QStringLiteral(" (") + QString::number(info.brushSize, 'f', 1) + QStringLiteral(" px)"));
    }

    QString msg;
    if (!importedNames.isEmpty()) {
        msg += QStringLiteral("Pinceles .sut importados correctamente en Marina Studio:\n• ")
               + importedNames.join(QStringLiteral("\n• "));
    }
    if (!failedNames.isEmpty()) {
        if (!msg.isEmpty()) msg += QStringLiteral("\n\n");
        msg += QStringLiteral("No se pudieron leer:\n• ") + failedNames.join(QStringLiteral("\n• "));
    }
    QMessageBox::information(win, QStringLiteral("Importador .sut — Marina Studio"), msg);
}

} // namespace MarinaSutImporter

#endif // MARINASTUDIO_SUT_IMPORTER_H
