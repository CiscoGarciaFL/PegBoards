#include "BoardCatalogModel.hpp"
#include "PlaytestModel.hpp"
#include "TargetProfileModel.hpp"
#include "TargetPreviewModel.hpp"
#include "TileSetModel.hpp"

#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QTest>


class BoardCatalogModelTests final : public QObject
{
    Q_OBJECT

private slots:
    void loadsCanonicalCatalog();
    void reportsMissingCatalog();
    void reportsStructuredIssues();
    void paintsSharedSurfaceTilesAndSaves();
    void editsHoleGeometryOnTheProjectGrid();
    void managesWholeBoardNumbersWithUndoRedo();
    void loadsBoardArtSourceProject();
    void transformsGridWithUndoRedo();
    void analyzesWithSharedGameplayCore();
    void loadsTargetProfilesAndCalculatesFit();
    void rendersNativeTargetPreviewFromAlignedTiles();
    void playtestsWithSharedGameplayCore();
    void editsUndoesRedoesAndSaves();
};


void BoardCatalogModelTests::loadsCanonicalCatalog()
{
    BoardCatalogModel model;
    QVERIFY(model.load(QString::fromUtf8(PEGBOARDS_TEST_CATALOG_PATH)));
    QVERIFY(model.valid());
    QCOMPARE(model.rowCount(), 9);
    QCOMPARE(model.errorString(), QString());
    QCOMPARE(model.issueCount(), 0);
    QCOMPARE(model.errorCount(), 0);
    QCOMPARE(model.warningCount(), 0);

    const QVariantMap beginner = model.boardAt(0);
    QCOMPARE(beginner.value(QStringLiteral("id")).toString(), QStringLiteral("B01"));
    QCOMPARE(beginner.value(QStringLiteral("width")).toInt(), 4);
    QCOMPARE(beginner.value(QStringLiteral("height")).toInt(), 3);
    QCOMPARE(beginner.value(QStringLiteral("holes")).toInt(), 12);
    QCOMPARE(beginner.value(QStringLiteral("pegs")).toInt(), 11);
    QCOMPARE(beginner.value(QStringLiteral("basePoints")).toInt(), 1000);
    QCOMPARE(
        beginner.value(QStringLiteral("description")).toString(),
        QStringLiteral("CORAL CROSSING"));
    QCOMPARE(
        beginner.value(QStringLiteral("backgroundId")).toString(),
        QStringLiteral("underwater-01-coral-reef"));
    QCOMPARE(
        beginner.value(QStringLiteral("surfaceId")).toString(),
        QStringLiteral("square"));

    const QVariantMap novice = model.boardAt(4);
    QCOMPARE(
        novice.value(QStringLiteral("axes")).toStringList(),
        QStringList({QStringLiteral("diagonal_down"), QStringLiteral("diagonal_up")}));
}


void BoardCatalogModelTests::reportsMissingCatalog()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    BoardCatalogModel model;
    QVERIFY(!model.load(temporary.filePath(QStringLiteral("missing.json"))));
    QVERIFY(!model.valid());
    QCOMPARE(model.rowCount(), 0);
    QVERIFY(!model.errorString().isEmpty());
}


void BoardCatalogModelTests::reportsStructuredIssues()
{
    BoardCatalogModel model;
    QVERIFY(model.load(QString::fromUtf8(PEGBOARDS_TEST_CATALOG_PATH)));

    QVERIFY(model.setBoardProperty(0, QStringLiteral("id"), QStringLiteral("N50")));
    QVERIFY(model.issueCount() >= 2);
    QVERIFY(model.errorCount() >= 2);

    QStringList codes;
    for (const QVariant &issue : model.issues()) {
        codes.append(issue.toMap().value(QStringLiteral("code")).toString());
    }
    QVERIFY(codes.contains(QStringLiteral("id_difficulty")));
    QVERIFY(codes.contains(QStringLiteral("id_number")));

    model.undo();
    QCOMPARE(model.issueCount(), 0);

    QVERIFY(model.setCell(0, 3, 0, QStringLiteral("peg")));
    codes.clear();
    for (const QVariant &issue : model.issues()) {
        codes.append(issue.toMap().value(QStringLiteral("code")).toString());
    }
    QVERIFY(codes.contains(QStringLiteral("no_legal_opening")));

    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString draftPath = temporary.filePath(QStringLiteral("draft.json"));
    QVERIFY(model.saveAs(draftPath));

    BoardCatalogModel reopenedDraft;
    QVERIFY(reopenedDraft.load(draftPath));
    codes.clear();
    for (const QVariant &issue : reopenedDraft.issues()) {
        codes.append(issue.toMap().value(QStringLiteral("code")).toString());
    }
    QVERIFY(codes.contains(QStringLiteral("no_legal_opening")));

    model.undo();
    QCOMPARE(model.issueCount(), 0);
}


void BoardCatalogModelTests::paintsSharedSurfaceTilesAndSaves()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    BoardCatalogModel model;
    QVERIFY(model.load(QString::fromUtf8(PEGBOARDS_TEST_CATALOG_PATH)));
    QVERIFY(model.setSurfaceTile(
        0,
        2,
        3,
        QStringLiteral("ti99-board-sources-v1"),
        QStringLiteral("square-r03-c02")));
    QCOMPARE(model.undoText(), QStringLiteral("Paint board surface tile"));
    QCOMPARE(
        model.usedSurfaceTileIds(),
        QStringList({QStringLiteral("square-r03-c02")}));

    for (const int variantIndex : {0, 3, 6}) {
        const QVariantMap board = model.boardAt(variantIndex);
        QCOMPARE(
            board.value(QStringLiteral("tileSetId")).toString(),
            QStringLiteral("ti99-board-sources-v1"));
        QCOMPARE(board.value(QStringLiteral("surfaceWidth")).toInt(), 9);
        QCOMPARE(board.value(QStringLiteral("surfaceHeight")).toInt(), 7);
        const QStringList tiles = board.value(QStringLiteral("surfaceTiles")).toStringList();
        QCOMPARE(tiles.size(), 63);
        QCOMPARE(tiles.at(3 * 9 + 2), QStringLiteral("square-r03-c02"));
    }
    QCOMPARE(model.issueCount(), 0);

    model.undo();
    QVERIFY(model.usedSurfaceTileIds().isEmpty());
    for (const int variantIndex : {0, 3, 6}) {
        QVERIFY(model.boardAt(variantIndex)
                    .value(QStringLiteral("surfaceTiles")).toStringList().isEmpty());
    }
    model.redo();
    QCOMPARE(
        model.usedSurfaceTileIds(),
        QStringList({QStringLiteral("square-r03-c02")}));

    QVERIFY(model.setSurfaceTiles(
        0,
        QStringLiteral("ti99-board-sources-v1"),
        QVariantList{
            QVariantMap{
                {QStringLiteral("x"), 3},
                {QStringLiteral("y"), 3},
                {QStringLiteral("tileId"), QStringLiteral("cross-r04-c05")},
            },
            QVariantMap{
                {QStringLiteral("x"), 4},
                {QStringLiteral("y"), 3},
                {QStringLiteral("tileId"), QStringLiteral("cross-r04-c06")},
            },
        }));
    QCOMPARE(model.undoText(), QStringLiteral("Stamp board surface tiles"));
    QCOMPARE(
        model.usedSurfaceTileIds(),
        QStringList({QStringLiteral("cross-r04-c05"),
                     QStringLiteral("cross-r04-c06"),
                     QStringLiteral("square-r03-c02")}));
    model.undo();
    QCOMPARE(
        model.usedSurfaceTileIds(),
        QStringList({QStringLiteral("square-r03-c02")}));

    const QString savedPath = temporary.filePath(QStringLiteral("painted-boards.json"));
    QVERIFY(model.saveAs(savedPath));
    BoardCatalogModel reopened;
    QVERIFY(reopened.load(savedPath));
    QCOMPARE(
        reopened.boardAt(3).value(QStringLiteral("surfaceTiles")).toStringList().at(29),
        QStringLiteral("square-r03-c02"));
    QVERIFY(reopened.clearSurfaceTiles(3));
    for (const int variantIndex : {0, 3, 6}) {
        QVERIFY(reopened.boardAt(variantIndex)
                    .value(QStringLiteral("surfaceTiles")).toStringList().isEmpty());
    }
}


void BoardCatalogModelTests::managesWholeBoardNumbersWithUndoRedo()
{
    BoardCatalogModel model;
    QVERIFY(model.load(QString::fromUtf8(PEGBOARDS_TEST_CATALOG_PATH)));
    QCOMPARE(model.boardSummaries().size(), 3);

    const int duplicatedIndex = model.duplicateBoardNumber(0);
    QVERIFY(duplicatedIndex >= 0);
    QCOMPARE(model.rowCount(), 12);
    QCOMPARE(model.boardSummaries().size(), 4);
    QCOMPARE(model.boardAt(duplicatedIndex).value(QStringLiteral("id")).toString(),
             QStringLiteral("B04"));
    QCOMPARE(model.issueCount(), 0);
    QCOMPARE(model.undoText(), QStringLiteral("Duplicate board 01 as 04"));

    model.undo();
    QCOMPARE(model.rowCount(), 9);
    QCOMPARE(model.boardSummaries().size(), 3);
    model.redo();
    QCOMPARE(model.rowCount(), 12);
    QCOMPARE(model.boardSummaries().size(), 4);

    QVERIFY(model.removeBoardNumber(duplicatedIndex));
    QCOMPARE(model.rowCount(), 9);
    QCOMPARE(model.boardSummaries().size(), 3);
    QCOMPARE(model.undoText(), QStringLiteral("Remove board 04"));
    model.undo();
    QCOMPARE(model.rowCount(), 12);
    QCOMPARE(model.boardSummaries().size(), 4);
}


void BoardCatalogModelTests::editsHoleGeometryOnTheProjectGrid()
{
    BoardCatalogModel model;
    QVERIFY(model.load(QString::fromUtf8(PEGBOARDS_TEST_CATALOG_PATH)));
    QCOMPARE(model.projectWidth(), 32);
    QCOMPARE(model.projectHeight(), 18);
    QCOMPARE(model.boardAt(0).value(QStringLiteral("originX")).toInt(), 14);
    QCOMPARE(model.boardAt(0).value(QStringLiteral("originY")).toInt(), 7);

    QVERIFY(model.setProjectCell(0, 13, 7, QStringLiteral("peg")));
    QCOMPARE(model.undoText(), QStringLiteral("Add board hole"));
    for (const int variantIndex : {0, 3, 6}) {
        const QVariantMap board = model.boardAt(variantIndex);
        QCOMPARE(board.value(QStringLiteral("originX")).toInt(), 13);
        QCOMPARE(board.value(QStringLiteral("width")).toInt(), 5);
        QCOMPARE(board.value(QStringLiteral("rows")).toStringList().first().front(), u'O');
    }

    model.undo();
    for (const int variantIndex : {0, 3, 6}) {
        const QVariantMap board = model.boardAt(variantIndex);
        QCOMPARE(board.value(QStringLiteral("originX")).toInt(), 14);
        QCOMPARE(board.value(QStringLiteral("width")).toInt(), 4);
    }
    model.redo();
    QVERIFY(model.setProjectCell(3, 13, 7, QStringLiteral("outside")));
    for (const int variantIndex : {0, 3, 6}) {
        QCOMPARE(model.boardAt(variantIndex).value(QStringLiteral("originX")).toInt(), 14);
    }
}


void BoardCatalogModelTests::loadsBoardArtSourceProject()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());

    const QString previewPath = temporary.filePath(QStringLiteral("master.png"));
    QImage preview(16, 8, QImage::Format_ARGB32);
    preview.fill(Qt::blue);
    QVERIFY(preview.save(previewPath));
    for (const QString &name : {QStringLiteral("master.TIAI"), QStringLiteral("master.TIAK")}) {
        QFile asset(temporary.filePath(name));
        QVERIFY(asset.open(QIODevice::WriteOnly));
        QCOMPARE(asset.write("test", 4), 4);
    }

    const QJsonObject manifest{
        {QStringLiteral("format_version"), 1},
        {QStringLiteral("tileset_id"), QStringLiteral("wood-v1")},
        {QStringLiteral("display_name"), QStringLiteral("Wood test set")},
        {QStringLiteral("sources"), QJsonArray{
            QJsonObject{
                {QStringLiteral("id"), QStringLiteral("square")},
                {QStringLiteral("display_name"), QStringLiteral("Square source")},
                {QStringLiteral("preview_path"), QStringLiteral("master.png")},
                {QStringLiteral("pattern_path"), QStringLiteral("master.TIAI")},
                {QStringLiteral("color_path"), QStringLiteral("master.TIAK")},
                {QStringLiteral("columns"), 2},
                {QStringLiteral("rows"), 1},
            },
        }},
    };
    const QString manifestPath = temporary.filePath(QStringLiteral("master.json"));
    QFile manifestFile(manifestPath);
    QVERIFY(manifestFile.open(QIODevice::WriteOnly));
    const QByteArray encoded = QJsonDocument(manifest).toJson();
    QCOMPARE(manifestFile.write(encoded), encoded.size());
    manifestFile.close();

    TileSetModel tileSet;
    QVERIFY(tileSet.load(manifestPath));
    QVERIFY(tileSet.valid());
    QCOMPARE(tileSet.tileSetId(), QStringLiteral("wood-v1"));
    QCOMPARE(tileSet.count(), 2);
    QCOMPARE(tileSet.sources().size(), 1);
    QCOMPARE(tileSet.tilesForSource(QStringLiteral("square")).size(), 2);
    QCOMPARE(
        tileSet.tileById(QStringLiteral("square-r00-c01"))
            .value(QStringLiteral("column")).toInt(),
        1);
}


void BoardCatalogModelTests::transformsGridWithUndoRedo()
{
    BoardCatalogModel model;
    QVERIFY(model.load(QString::fromUtf8(PEGBOARDS_TEST_CATALOG_PATH)));
    const QStringList originalRows = model.boardAt(0).value(QStringLiteral("rows")).toStringList();

    QVERIFY(model.rotateBoard(0, true));
    QVariantMap board = model.boardAt(0);
    QCOMPARE(board.value(QStringLiteral("width")).toInt(), 3);
    QCOMPARE(board.value(QStringLiteral("height")).toInt(), 4);
    QCOMPARE(
        board.value(QStringLiteral("rows")).toStringList(),
        QStringList({QStringLiteral("OOO"),
                     QStringLiteral("OOO"),
                     QStringLiteral("OOO"),
                     QStringLiteral("OO.")}));
    QCOMPARE(model.undoText(), QStringLiteral("Rotate board clockwise"));
    model.undo();
    QCOMPARE(model.boardAt(0).value(QStringLiteral("rows")).toStringList(), originalRows);

    QVERIFY(model.mirrorBoard(0, true));
    QCOMPARE(
        model.boardAt(0).value(QStringLiteral("rows")).toStringList().first(),
        QStringLiteral(".OOO"));
    model.undo();

    QVERIFY(model.padBoard(0, 1));
    board = model.boardAt(0);
    QCOMPARE(board.value(QStringLiteral("width")).toInt(), 6);
    QCOMPARE(board.value(QStringLiteral("height")).toInt(), 5);
    QVERIFY(model.cropBoard(0));
    board = model.boardAt(0);
    QCOMPARE(board.value(QStringLiteral("width")).toInt(), 4);
    QCOMPARE(board.value(QStringLiteral("height")).toInt(), 3);
    QCOMPARE(board.value(QStringLiteral("rows")).toStringList(), originalRows);
    model.undo();
    QCOMPARE(model.boardAt(0).value(QStringLiteral("width")).toInt(), 6);
    model.undo();

    QVERIFY(model.resizeBoard(0, 6, 5));
    QCOMPARE(model.boardAt(0).value(QStringLiteral("width")).toInt(), 6);
    QCOMPARE(model.boardAt(0).value(QStringLiteral("height")).toInt(), 5);
    model.undo();

    QVERIFY(model.shiftBoard(0, 1, 0));
    QCOMPARE(
        model.boardAt(0).value(QStringLiteral("rows")).toStringList().first(),
        QStringLiteral(" OOO"));
    model.undo();
    QVERIFY(!model.dirty());

    QVERIFY(model.rotateBoard(2, true));
    QStringList axes = model.boardAt(2).value(QStringLiteral("axes")).toStringList();
    QVERIFY(axes.contains(QStringLiteral("diagonal_up")));
    QVERIFY(!axes.contains(QStringLiteral("diagonal_down")));
    model.undo();

    QVERIFY(model.mirrorBoard(2, false));
    axes = model.boardAt(2).value(QStringLiteral("axes")).toStringList();
    QVERIFY(axes.contains(QStringLiteral("diagonal_up")));
    QVERIFY(!axes.contains(QStringLiteral("diagonal_down")));
    model.undo();
    QVERIFY(!model.dirty());
}


void BoardCatalogModelTests::analyzesWithSharedGameplayCore()
{
    BoardCatalogModel model;
    QVERIFY(model.load(QString::fromUtf8(PEGBOARDS_TEST_CATALOG_PATH)));

    const QVariantList openings = model.legalMoves(0);
    QCOMPARE(openings.size(), 2);
    const QVariantMap firstOpening = openings.first().toMap();
    QCOMPARE(firstOpening.value(QStringLiteral("sourceX")).toInt(), 1);
    QCOMPARE(firstOpening.value(QStringLiteral("sourceY")).toInt(), 0);
    QCOMPARE(firstOpening.value(QStringLiteral("destinationX")).toInt(), 3);
    QCOMPARE(firstOpening.value(QStringLiteral("destinationY")).toInt(), 0);

    QVERIFY(model.analyzeBoard(0));
    QTRY_VERIFY_WITH_TIMEOUT(!model.analysisRunning(), 5000);
    QCOMPARE(model.analysisBoardIndex(), 0);
    const QVariantMap solved = model.analysisResult();
    QCOMPARE(solved.value(QStringLiteral("status")).toString(), QStringLiteral("solved"));
    QVERIFY(solved.value(QStringLiteral("complete")).toBool());
    QVERIFY(solved.value(QStringLiteral("solvable")).toBool());
    QCOMPARE(solved.value(QStringLiteral("openingMoves")).toInt(), 2);
    QCOMPARE(solved.value(QStringLiteral("solutionMoves")).toInt(), 10);
    QCOMPARE(solved.value(QStringLiteral("solutionRoute")).toList().size(), 10);
    QVERIFY(solved.value(QStringLiteral("exploredStates")).toULongLong() > 0u);

    for (int boardIndex = 1; boardIndex < model.count(); ++boardIndex) {
        QVERIFY(model.analyzeBoard(boardIndex));
        QTRY_VERIFY_WITH_TIMEOUT(!model.analysisRunning(), 10000);
        QCOMPARE(model.analysisBoardIndex(), boardIndex);
        QCOMPARE(
            model.analysisResult().value(QStringLiteral("status")).toString(),
            QStringLiteral("solved"));
        QVERIFY(model.analysisResult().value(QStringLiteral("solvable")).toBool());
    }

    QVERIFY(model.setCell(0, 3, 0, QStringLiteral("peg")));
    QCOMPARE(model.analysisBoardIndex(), -1);
    QVERIFY(model.analysisResult().isEmpty());
    QCOMPARE(model.legalMoves(0).size(), 0);

    QVERIFY(model.analyzeBoard(0));
    QTRY_VERIFY_WITH_TIMEOUT(!model.analysisRunning(), 5000);
    const QVariantMap unsolved = model.analysisResult();
    QCOMPARE(unsolved.value(QStringLiteral("status")).toString(), QStringLiteral("unsolved"));
    QVERIFY(unsolved.value(QStringLiteral("complete")).toBool());
    QVERIFY(!unsolved.value(QStringLiteral("solvable")).toBool());
    QCOMPARE(unsolved.value(QStringLiteral("openingMoves")).toInt(), 0);
    QStringList issueCodes;
    for (const QVariant &issue : model.issues()) {
        issueCodes.append(issue.toMap().value(QStringLiteral("code")).toString());
    }
    QVERIFY(issueCodes.contains(QStringLiteral("no_one_peg_solution")));
}


void BoardCatalogModelTests::loadsTargetProfilesAndCalculatesFit()
{
    TargetProfileModel profiles;
    QVERIFY(profiles.loadFromRoot(QString::fromUtf8(PEGBOARDS_TEST_PROFILE_ROOT)));
    QVERIFY(profiles.valid());
    QCOMPARE(profiles.count(), 2);
    QCOMPARE(profiles.errorString(), QString());

    int tiIndex = -1;
    int appleIndex = -1;
    for (int index = 0; index < profiles.count(); ++index) {
        const QVariantMap profile = profiles.profileAt(index);
        if (profile.value(QStringLiteral("profileId")).toString()
            == QStringLiteral("ti994a.graphics2")) {
            tiIndex = index;
        } else if (profile.value(QStringLiteral("profileId")).toString()
                   == QStringLiteral("apple2e.text40")) {
            appleIndex = index;
        }
    }
    QVERIFY(tiIndex >= 0);
    QVERIFY(appleIndex >= 0);

    const QVariantMap tiProfile = profiles.profileAt(tiIndex);
    QCOMPARE(tiProfile.value(QStringLiteral("screenColumns")).toInt(), 32);
    QCOMPARE(tiProfile.value(QStringLiteral("screenRows")).toInt(), 24);
    QCOMPARE(tiProfile.value(QStringLiteral("spacingX")).toInt(), 2);
    QVERIFY(
        tiProfile.value(QStringLiteral("assetFormats")).toStringList().contains(
            QStringLiteral("TIAI")));

    const QVariantMap onePlayer = profiles.fitReport(tiIndex, 4, 3, false);
    QVERIFY(onePlayer.value(QStringLiteral("fits")).toBool());
    QCOMPARE(onePlayer.value(QStringLiteral("placement")).toString(), QStringLiteral("top"));
    QCOMPARE(onePlayer.value(QStringLiteral("renderedWidth")).toInt(), 7);
    QCOMPARE(onePlayer.value(QStringLiteral("renderedHeight")).toInt(), 5);
    QCOMPARE(onePlayer.value(QStringLiteral("requiredWidth")).toInt(), 9);
    QCOMPARE(onePlayer.value(QStringLiteral("requiredHeight")).toInt(), 7);

    const QVariantMap twoPlayer = profiles.fitReport(tiIndex, 6, 6, true);
    QVERIFY(twoPlayer.value(QStringLiteral("fits")).toBool());
    QCOMPARE(twoPlayer.value(QStringLiteral("placement")).toString(), QStringLiteral("top"));

    const QVariantMap tooLarge = profiles.fitReport(tiIndex, 15, 15, true);
    QVERIFY(!tooLarge.value(QStringLiteral("fits")).toBool());
    QCOMPARE(tooLarge.value(QStringLiteral("requiredWidth")).toInt(), 31);
    QCOMPARE(tooLarge.value(QStringLiteral("requiredHeight")).toInt(), 31);

    const QVariantMap appleFit = profiles.fitReport(appleIndex, 6, 6, true);
    QVERIFY(appleFit.value(QStringLiteral("fits")).toBool());
    QCOMPARE(
        appleFit.value(QStringLiteral("status")).toString(),
        QStringLiteral("provisional"));
}


void BoardCatalogModelTests::rendersNativeTargetPreviewFromAlignedTiles()
{
    BoardCatalogModel catalog;
    QVERIFY(catalog.load(QString::fromUtf8(PEGBOARDS_TEST_CATALOG_PATH)));
    TargetProfileModel profiles;
    QVERIFY(profiles.loadFromRoot(QString::fromUtf8(PEGBOARDS_TEST_PROFILE_ROOT)));
    TargetPreviewModel preview(
        &catalog,
        &profiles,
        QString::fromUtf8(PEGBOARDS_TEST_PROFILE_ROOT));

    int tiIndex = -1;
    int appleIndex = -1;
    for (int index = 0; index < profiles.count(); ++index) {
        const QString profileId = profiles.profileAt(index)
            .value(QStringLiteral("profileId")).toString();
        if (profileId == QStringLiteral("ti994a.graphics2")) {
            tiIndex = index;
        } else if (profileId == QStringLiteral("apple2e.text40")) {
            appleIndex = index;
        }
    }
    QVERIFY(tiIndex >= 0);
    QVERIFY(appleIndex >= 0);

    const QVariantMap square = preview.renderBoard(0, tiIndex, false);
    QVERIFY(square.value(QStringLiteral("valid")).toBool());
    QCOMPARE(
        square.value(QStringLiteral("surfaceRole")).toString(),
        QStringLiteral("native_template_texture"));
    QCOMPARE(
        square.value(QStringLiteral("referenceSurfaceRole")).toString(),
        QStringLiteral("square"));
    QCOMPARE(square.value(QStringLiteral("referenceColumns")).toInt(), 22);
    QCOMPARE(square.value(QStringLiteral("referenceRows")).toInt(), 22);
    QCOMPARE(square.value(QStringLiteral("surfaceColumns")).toInt(), 9);
    QCOMPARE(square.value(QStringLiteral("surfaceRows")).toInt(), 7);
    QCOMPARE(square.value(QStringLiteral("surfaceOriginX")).toInt(), 11);
    QCOMPARE(square.value(QStringLiteral("surfaceOriginY")).toInt(), 10);
    QCOMPARE(square.value(QStringLiteral("occupiedTiles")).toInt(), 11);
    QCOMPARE(square.value(QStringLiteral("emptyTiles")).toInt(), 1);
    QCOMPARE(square.value(QStringLiteral("semanticCells")).toList().size(), 12);
    QCOMPARE(square.value(QStringLiteral("sourceFiles")).toList().size(), 4);
    QCOMPARE(
        square.value(QStringLiteral("backgroundId")).toString(),
        QStringLiteral("underwater-01-coral-reef"));
    QVERIFY(square.value(QStringLiteral("surfaceTiles")).toInt() > 12);
    QVERIFY(square.value(QStringLiteral("uniqueSurfacePatterns")).toInt() >= 3);
    QVERIFY(square.value(QStringLiteral("edge90Patterns")).toInt() >= 1);
    QVERIFY(square.value(QStringLiteral("edge45Patterns")).toInt() >= 1);

    const QString dataUrl = square.value(QStringLiteral("imageDataUrl")).toString();
    QVERIFY(dataUrl.startsWith(QStringLiteral("data:image/png;base64,")));
    const QByteArray png = QByteArray::fromBase64(
        dataUrl.sliced(QStringLiteral("data:image/png;base64,").size()).toLatin1());
    const QImage image = QImage::fromData(png, "PNG");
    QCOMPARE(image.size(), QSize(256, 192));
    const auto glyphHasPixels = [&](int column) {
        for (int y = 0; y < 8; ++y) {
            for (int x = 0; x < 8; ++x) {
                if (image.pixelColor(column * 8 + x, 23 * 8 + y) != Qt::black) {
                    return true;
                }
            }
        }
        return false;
    };
    QVERIFY(glyphHasPixels(22)); // L in CORAL CROSSING
    QVERIFY(glyphHasPixels(30)); // N in CORAL CROSSING

    const QVariantMap triangle = preview.renderBoard(2, tiIndex, true);
    QVERIFY(triangle.value(QStringLiteral("valid")).toBool());
    QCOMPARE(
        triangle.value(QStringLiteral("referenceSurfaceRole")).toString(),
        QStringLiteral("triangle"));
    QCOMPARE(triangle.value(QStringLiteral("referenceColumns")).toInt(), 29);
    QCOMPARE(triangle.value(QStringLiteral("referenceRows")).toInt(), 22);
    QCOMPARE(triangle.value(QStringLiteral("surfaceColumns")).toInt(), 13);
    QCOMPARE(triangle.value(QStringLiteral("surfaceRows")).toInt(), 13);
    QCOMPARE(triangle.value(QStringLiteral("surfaceOriginX")).toInt(), 9);
    QCOMPARE(triangle.value(QStringLiteral("surfaceOriginY")).toInt(), 7);
    QCOMPARE(triangle.value(QStringLiteral("semanticCells")).toList().size(), 21);
    QVERIFY(triangle.value(QStringLiteral("edge45Patterns")).toInt() >= 1);

    QVERIFY(preview.renderBoard(0, appleIndex, false).isEmpty());
    QVERIFY(preview.errorString().contains(QStringLiteral("does not yet")));
}


void BoardCatalogModelTests::playtestsWithSharedGameplayCore()
{
    BoardCatalogModel catalog;
    QVERIFY(catalog.load(QString::fromUtf8(PEGBOARDS_TEST_CATALOG_PATH)));
    PlaytestModel playtest(&catalog);

    QVERIFY(playtest.startBoard(0, 1));
    QVERIFY(playtest.active());
    QCOMPARE(playtest.boardId(), QStringLiteral("B01"));
    QCOMPARE(playtest.pegCount(), 11);
    QCOMPARE(playtest.initialPegCount(), 11);
    QCOMPARE(playtest.legalMoves().size(), 2);
    QCOMPARE(playtest.status(), QStringLiteral("playing"));
    QCOMPARE(playtest.elapsedSeconds(), 0);
    QCOMPARE(playtest.score(), 2000ull);
    playtest.advanceTicks(450u);
    QCOMPARE(playtest.elapsedSeconds(), 45);
    QCOMPARE(playtest.score(), 2000ull);
    playtest.advanceTicks(450u);
    QCOMPARE(playtest.elapsedSeconds(), 90);
    QCOMPARE(playtest.score(), 1000ull);
    playtest.togglePaused();
    QVERIFY(playtest.paused());
    playtest.advanceTicks(100u);
    QCOMPARE(playtest.elapsedSeconds(), 90);
    QVERIFY(!playtest.selectCell(1, 0));
    playtest.togglePaused();
    QVERIFY(!playtest.paused());

    QVERIFY(playtest.selectCell(1, 0));
    QCOMPARE(playtest.selectedX(), 1);
    QCOMPARE(playtest.selectedY(), 0);
    QVERIFY(playtest.selectCell(3, 0));
    QCOMPARE(playtest.pegCount(), 10);
    QCOMPARE(playtest.moveCount(), 1);
    QCOMPARE(playtest.rows().at(0), QStringLiteral("O..O"));
    QVERIFY(!playtest.applyMove(1, 0, 1, 1));
    QCOMPARE(playtest.pegCount(), 10);

    playtest.reset();
    QCOMPARE(playtest.pegCount(), 11);
    QCOMPARE(playtest.moveCount(), 0);
    QCOMPARE(playtest.elapsedSeconds(), 0);
    QCOMPARE(playtest.score(), 2000ull);

    playtest.pause();
    QVERIFY(catalog.analyzeBoard(0));
    QTRY_VERIFY_WITH_TIMEOUT(!catalog.analysisRunning(), 5000);
    const QVariantList route
        = catalog.analysisResult().value(QStringLiteral("solutionRoute")).toList();
    QCOMPARE(route.size(), 10);
    playtest.reset();
    for (const QVariant &stepValue : route) {
        const QVariantMap step = stepValue.toMap();
        const int sourceX = step.value(QStringLiteral("sourceX")).toInt();
        const int sourceY = step.value(QStringLiteral("sourceY")).toInt();
        const int destinationX = step.value(QStringLiteral("destinationX")).toInt();
        const int destinationY = step.value(QStringLiteral("destinationY")).toInt();
        QVERIFY(playtest.applyMove(
            sourceX,
            sourceY,
            (destinationX - sourceX) / 2,
            (destinationY - sourceY) / 2));
    }
    QCOMPARE(playtest.status(), QStringLiteral("solved"));
    QCOMPARE(playtest.pegCount(), 1);
    QCOMPARE(playtest.moveCount(), 10);

    QVERIFY(playtest.startBoard(0, 2));
    QCOMPARE(playtest.currentPlayer(), 1);
    playtest.advanceTicks(10u);
    QCOMPARE(playtest.playerOneElapsedSeconds(), 1);
    QCOMPARE(playtest.playerTwoElapsedSeconds(), 0);
    QVERIFY(playtest.applyMove(1, 0, 1, 0));
    QCOMPARE(playtest.currentPlayer(), 2);
    QCOMPARE(playtest.playerOnePegCount(), 10);
    QCOMPARE(playtest.playerTwoPegCount(), 11);
    playtest.advanceTicks(20u);
    QCOMPARE(playtest.playerOneElapsedSeconds(), 1);
    QCOMPARE(playtest.playerTwoElapsedSeconds(), 2);
    QVERIFY(playtest.applyMove(1, 0, 1, 0));
    QCOMPARE(playtest.currentPlayer(), 1);
    QCOMPARE(playtest.playerTwoPegCount(), 10);
    QCOMPARE(playtest.playerOneMoveCount(), 1);
    QCOMPARE(playtest.playerTwoMoveCount(), 1);

    QVERIFY(catalog.setBoardProperty(0, QStringLiteral("two_player"), false));
    QVERIFY(!playtest.startBoard(0, 2));
    QVERIFY(!playtest.errorString().isEmpty());
}


void BoardCatalogModelTests::editsUndoesRedoesAndSaves()
{
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString catalogPath = temporary.filePath(QStringLiteral("boards.json"));
    QVERIFY(QFile::copy(QString::fromUtf8(PEGBOARDS_TEST_CATALOG_PATH), catalogPath));

    BoardCatalogModel model;
    QVERIFY(model.load(catalogPath));
    QVERIFY(!model.dirty());
    QVERIFY(!model.canUndo());

    QVERIFY(model.setCell(0, 0, 0, QStringLiteral("hole")));
    QCOMPARE(model.boardAt(0).value(QStringLiteral("pegs")).toInt(), 10);
    QVERIFY(model.dirty());
    QVERIFY(model.canUndo());
    QCOMPARE(model.undoText(), QStringLiteral("Paint empty hole"));

    model.undo();
    QCOMPARE(model.boardAt(0).value(QStringLiteral("pegs")).toInt(), 11);
    QVERIFY(!model.dirty());
    QVERIFY(model.canRedo());

    model.redo();
    QCOMPARE(model.boardAt(0).value(QStringLiteral("pegs")).toInt(), 10);
    QVERIFY(model.setBoardProperty(0, QStringLiteral("base_points"), 1200));
    QCOMPARE(model.boardAt(0).value(QStringLiteral("basePoints")).toInt(), 1200);
    QVERIFY(model.setAxis(0, QStringLiteral("diagonal_down"), true));
    QVERIFY(model.dirty());

    QVERIFY(model.save());
    QVERIFY(!model.dirty());

    const QString copyPath = temporary.filePath(QStringLiteral("boards-copy.json"));
    QVERIFY(model.saveAs(copyPath));
    QCOMPARE(model.sourcePath(), copyPath);
    QVERIFY(QFile::exists(copyPath));

    BoardCatalogModel reloaded;
    QVERIFY(reloaded.load(copyPath));
    QCOMPARE(reloaded.boardAt(0).value(QStringLiteral("pegs")).toInt(), 10);
    QCOMPARE(reloaded.boardAt(0).value(QStringLiteral("basePoints")).toInt(), 1200);
    QVERIFY(
        reloaded.boardAt(0).value(QStringLiteral("axes")).toStringList().contains(
            QStringLiteral("diagonal_down")));
}


QTEST_MAIN(BoardCatalogModelTests)

#include "test_board_catalog_model.moc"
