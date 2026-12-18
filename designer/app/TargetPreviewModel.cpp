#include "TargetPreviewModel.hpp"

#include "BoardCatalogModel.hpp"
#include "TargetProfileModel.hpp"

#include <algorithm>
#include <array>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QVariantList>
#include <QVector>


namespace {

using Glyph = std::array<unsigned char, 7>;


const QHash<QChar, Glyph> &font()
{
    static const QHash<QChar, Glyph> glyphs = {
        {u' ', {0, 0, 0, 0, 0, 0, 0}},
        {u'/', {0x04, 0x08, 0x08, 0x10, 0x20, 0x20, 0x40}},
        {u':', {0, 0x10, 0x10, 0, 0x10, 0x10, 0}},
        {u'>', {0x40, 0x20, 0x10, 0x08, 0x10, 0x20, 0x40}},
        {u'0', {0x38, 0x44, 0x4C, 0x54, 0x64, 0x44, 0x38}},
        {u'1', {0x10, 0x30, 0x10, 0x10, 0x10, 0x10, 0x38}},
        {u'2', {0x38, 0x44, 0x04, 0x08, 0x10, 0x20, 0x7C}},
        {u'3', {0x7C, 0x08, 0x10, 0x08, 0x04, 0x44, 0x38}},
        {u'4', {0x08, 0x18, 0x28, 0x48, 0x7C, 0x08, 0x08}},
        {u'5', {0x7C, 0x40, 0x78, 0x04, 0x04, 0x44, 0x38}},
        {u'6', {0x18, 0x20, 0x40, 0x78, 0x44, 0x44, 0x38}},
        {u'7', {0x7C, 0x04, 0x08, 0x10, 0x20, 0x20, 0x20}},
        {u'8', {0x38, 0x44, 0x44, 0x38, 0x44, 0x44, 0x38}},
        {u'9', {0x38, 0x44, 0x44, 0x3C, 0x04, 0x08, 0x30}},
        {u'A', {0x38, 0x44, 0x44, 0x7C, 0x44, 0x44, 0x44}},
        {u'B', {0x78, 0x44, 0x44, 0x78, 0x44, 0x44, 0x78}},
        {u'C', {0x38, 0x44, 0x40, 0x40, 0x40, 0x44, 0x38}},
        {u'D', {0x70, 0x48, 0x44, 0x44, 0x44, 0x48, 0x70}},
        {u'E', {0x7C, 0x40, 0x40, 0x78, 0x40, 0x40, 0x7C}},
        {u'G', {0x38, 0x44, 0x40, 0x5C, 0x44, 0x44, 0x3C}},
        {u'I', {0x38, 0x10, 0x10, 0x10, 0x10, 0x10, 0x38}},
        {u'L', {0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x7C}},
        {u'M', {0x44, 0x6C, 0x54, 0x54, 0x44, 0x44, 0x44}},
        {u'N', {0x44, 0x64, 0x64, 0x54, 0x4C, 0x4C, 0x44}},
        {u'O', {0x38, 0x44, 0x44, 0x44, 0x44, 0x44, 0x38}},
        {u'P', {0x78, 0x44, 0x44, 0x78, 0x40, 0x40, 0x40}},
        {u'R', {0x78, 0x44, 0x44, 0x78, 0x50, 0x48, 0x44}},
        {u'S', {0x38, 0x44, 0x40, 0x38, 0x04, 0x44, 0x38}},
        {u'T', {0x7C, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10}},
        {u'U', {0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x38}},
    };
    return glyphs;
}


QColor paletteColor(int index)
{
    static const std::array<QColor, 16> palette = {
        QColor(0x00, 0x00, 0x00), QColor(0x00, 0x00, 0x00),
        QColor(0x21, 0xC8, 0x42), QColor(0x5E, 0xDC, 0x78),
        QColor(0x54, 0x55, 0xED), QColor(0x7D, 0x76, 0xFC),
        QColor(0xD4, 0x52, 0x4D), QColor(0x42, 0xEB, 0xF5),
        QColor(0xFC, 0x55, 0x54), QColor(0xFF, 0x79, 0x78),
        QColor(0xD4, 0xC1, 0x54), QColor(0xE6, 0xCE, 0x80),
        QColor(0x21, 0xB0, 0x3B), QColor(0xC9, 0x5B, 0xBA),
        QColor(0xCC, 0xCC, 0xCC), QColor(0xFF, 0xFF, 0xFF),
    };
    return palette.at(static_cast<std::size_t>(index));
}


void drawText(
    QImage *image,
    const QString &text,
    int row,
    int screenColumns,
    int cellWidth,
    int cellHeight,
    const QColor &color)
{
    const int firstColumn = std::max(
        0,
        (screenColumns - static_cast<int>(text.size())) / 2);
    for (int characterIndex = 0; characterIndex < text.size(); ++characterIndex) {
        const auto glyph = font().constFind(text.at(characterIndex));
        if (glyph == font().cend()) {
            continue;
        }
        for (int y = 0; y < 7 && y + 1 < cellHeight; ++y) {
            for (int x = 0; x < 8 && x < cellWidth; ++x) {
                if (glyph.value().at(static_cast<std::size_t>(y))
                    & static_cast<unsigned char>(0x80u >> x)) {
                    image->setPixelColor(
                        (firstColumn + characterIndex) * cellWidth + x,
                        row * cellHeight + y + 1,
                        color);
                }
            }
        }
    }
}


bool readRole(
    const QJsonObject &roles,
    const QString &name,
    std::array<unsigned char, 8> *pattern,
    int *foreground)
{
    const QJsonObject role = roles.value(name).toObject();
    const QJsonArray values = role.value(QStringLiteral("pattern")).toArray();
    const int color = role.value(QStringLiteral("foreground")).toInt(-1);
    if (values.size() != 8 || color < 0 || color > 15) {
        return false;
    }
    for (int index = 0; index < 8; ++index) {
        const int value = values.at(index).toInt(-1);
        if (value < 0 || value > 255) {
            return false;
        }
        pattern->at(static_cast<std::size_t>(index))
            = static_cast<unsigned char>(value);
    }
    *foreground = color;
    return true;
}


void drawPattern(
    QImage *image,
    int cellX,
    int cellY,
    int cellWidth,
    int cellHeight,
    const std::array<unsigned char, 8> &pattern,
    const QColor &color)
{
    for (int y = 0; y < 8 && y < cellHeight; ++y) {
        for (int x = 0; x < 8 && x < cellWidth; ++x) {
            if (pattern.at(static_cast<std::size_t>(y))
                & static_cast<unsigned char>(0x80u >> x)) {
                image->setPixelColor(
                    cellX * cellWidth + x,
                    cellY * cellHeight + y,
                    color);
            }
        }
    }
}


QString sha256(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    return QString::fromLatin1(
        QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256).toHex());
}


bool isTriangle(const QStringList &rows)
{
    for (int y = 0; y < rows.size(); ++y) {
        const QString row = rows.at(y);
        for (int x = 0; x < row.size(); ++x) {
            if ((x <= y) != (row.at(x) != u' ')) {
                return false;
            }
        }
    }
    return !rows.isEmpty();
}


bool surfaceAt(
    const QVector<bool> &surface,
    int width,
    int height,
    int x,
    int y)
{
    return x >= 0 && x < width && y >= 0 && y < height
        && surface.at(y * width + x);
}


struct SurfaceTile {
    std::array<unsigned char, 8> pattern;
    QString role;
    bool edge90 = false;
    bool edge45 = false;
};


SurfaceTile makeSurfaceTile(
    const QVector<bool> &surface,
    int width,
    int height,
    int x,
    int y)
{
    const bool north = surfaceAt(surface, width, height, x, y - 1);
    const bool east = surfaceAt(surface, width, height, x + 1, y);
    const bool south = surfaceAt(surface, width, height, x, y + 1);
    const bool west = surfaceAt(surface, width, height, x - 1, y);
    const bool northEast = surfaceAt(surface, width, height, x + 1, y - 1);
    const bool southEast = surfaceAt(surface, width, height, x + 1, y + 1);
    const bool southWest = surfaceAt(surface, width, height, x - 1, y + 1);
    const bool northWest = surfaceAt(surface, width, height, x - 1, y - 1);

    SurfaceTile tile;
    tile.pattern.fill(0xFFu);
    tile.edge90 = !north || !east || !south || !west;
    tile.edge45 = (!north && !west && !northWest)
        || (!north && !east && !northEast)
        || (!south && !west && !southWest)
        || (!south && !east && !southEast);

    if (!north) {
        tile.pattern[0] = 0u;
    }
    if (!south) {
        tile.pattern[7] = 0u;
    }
    if (!west) {
        for (unsigned char &row : tile.pattern) {
            row &= 0x7Fu;
        }
    }
    if (!east) {
        for (unsigned char &row : tile.pattern) {
            row &= 0xFEu;
        }
    }
    if (!north && !west && !northWest) {
        tile.pattern[0] &= 0x0Fu;
        tile.pattern[1] &= 0x1Fu;
        tile.pattern[2] &= 0x3Fu;
        tile.pattern[3] &= 0x7Fu;
    }
    if (!north && !east && !northEast) {
        tile.pattern[0] &= 0xF0u;
        tile.pattern[1] &= 0xF8u;
        tile.pattern[2] &= 0xFCu;
        tile.pattern[3] &= 0xFEu;
    }
    if (!south && !west && !southWest) {
        tile.pattern[7] &= 0x0Fu;
        tile.pattern[6] &= 0x1Fu;
        tile.pattern[5] &= 0x3Fu;
        tile.pattern[4] &= 0x7Fu;
    }
    if (!south && !east && !southEast) {
        tile.pattern[7] &= 0xF0u;
        tile.pattern[6] &= 0xF8u;
        tile.pattern[5] &= 0xFCu;
        tile.pattern[4] &= 0xFEu;
    }
    if (tile.edge45) {
        tile.role = QStringLiteral("edge_45_placeholder");
    } else if (tile.edge90) {
        tile.role = QStringLiteral("edge_90_placeholder");
    } else if (!northEast || !southEast || !southWest || !northWest) {
        tile.role = QStringLiteral("inside_corner_placeholder");
    } else {
        tile.role = QStringLiteral("fill_placeholder");
    }
    return tile;
}


QByteArray patternKey(const std::array<unsigned char, 8> &pattern)
{
    return QByteArray(
        reinterpret_cast<const char *>(pattern.data()),
        static_cast<qsizetype>(pattern.size()));
}

} // namespace


TargetPreviewModel::TargetPreviewModel(
    BoardCatalogModel *catalog,
    TargetProfileModel *profiles,
    const QString &targetRoot,
    QObject *parent)
    : QObject(parent)
    , m_catalog(catalog)
    , m_profiles(profiles)
    , m_targetRoot(targetRoot)
{
}


QString TargetPreviewModel::errorString() const
{
    return m_errorString;
}


QVariantMap TargetPreviewModel::renderBoard(
    int boardIndex,
    int profileIndex,
    bool twoPlayer)
{
    setError({});
    if (m_catalog == nullptr || m_profiles == nullptr) {
        setError(QStringLiteral("Target preview models are unavailable"));
        return {};
    }
    const QVariantMap board = m_catalog->boardAt(boardIndex);
    const QVariantMap profile = m_profiles->profileAt(profileIndex);
    if (board.isEmpty() || profile.isEmpty()) {
        setError(QStringLiteral("Select a board and target profile first"));
        return {};
    }
    if (profile.value(QStringLiteral("targetId")).toString()
            != QStringLiteral("ti994a")
        || profile.value(QStringLiteral("modeId")).toString()
            != QStringLiteral("graphics2")) {
        setError(QStringLiteral("This target does not yet have a native preview skin"));
        return {};
    }
    const QVariantMap fit = m_profiles->fitReport(
        profileIndex,
        board.value(QStringLiteral("width")).toInt(),
        board.value(QStringLiteral("height")).toInt(),
        twoPlayer);
    if (!fit.value(QStringLiteral("fits")).toBool()) {
        setError(QStringLiteral("The board does not fit this target profile"));
        return {};
    }

    const QString manifestPath = QDir(m_targetRoot).filePath(
        QStringLiteral("ti994a/skins/classic.json"));
    QFile manifestFile(manifestPath);
    if (!manifestFile.open(QIODevice::ReadOnly)) {
        setError(QStringLiteral("Cannot open TI board-skin manifest: %1").arg(manifestPath));
        return {};
    }
    const QJsonDocument document = QJsonDocument::fromJson(manifestFile.readAll());
    const QJsonObject manifest = document.object();
    if (manifest.value(QStringLiteral("format_version")).toInt() != 1
        || manifest.value(QStringLiteral("target_id")).toString()
            != QStringLiteral("ti994a")) {
        setError(QStringLiteral("The TI board-skin manifest is invalid"));
        return {};
    }

    const QStringList rows = board.value(QStringLiteral("rows")).toStringList();
    QString surfaceName = board.value(QStringLiteral("surfaceId")).toString();
    if (surfaceName.isEmpty()) {
        surfaceName = isTriangle(rows)
            ? QStringLiteral("triangle") : QStringLiteral("square");
    }
    const QJsonObject surface = manifest.value(QStringLiteral("surfaces"))
        .toObject().value(surfaceName).toObject();
    const QJsonArray tileSize = surface.value(QStringLiteral("tile_size")).toArray();
    if (tileSize.size() != 2) {
        setError(QStringLiteral("The native surface is missing its tile dimensions"));
        return {};
    }

    const QDir manifestDirectory = QFileInfo(manifestPath).dir();
    const std::array<QString, 3> pathKeys = {
        QStringLiteral("pattern_path"),
        QStringLiteral("color_path"),
        QStringLiteral("preview_path"),
    };
    const std::array<QString, 3> hashKeys = {
        QStringLiteral("pattern_sha256"),
        QStringLiteral("color_sha256"),
        QStringLiteral("preview_sha256"),
    };
    const std::array<QString, 3> formats = {
        QStringLiteral("TIAI"), QStringLiteral("TIAK"), QStringLiteral("PNG"),
    };
    QVariantList sourceFiles;
    QStringList nativeWarnings;
    QString previewPath;
    for (std::size_t index = 0; index < pathKeys.size(); ++index) {
        const QString relativePath = surface.value(pathKeys.at(index)).toString();
        const QString expectedHash = surface.value(hashKeys.at(index)).toString();
        const QString absolutePath = QFileInfo(
            manifestDirectory.filePath(relativePath)).absoluteFilePath();
        const QString actualHash = sha256(absolutePath);
        if (relativePath.isEmpty() || actualHash.isEmpty()) {
            setError(QStringLiteral("Native skin source is missing: %1")
                .arg(absolutePath));
            return {};
        }
        const bool matchesManifest = expectedHash.isEmpty()
            || actualHash.compare(expectedHash, Qt::CaseInsensitive) == 0;
        if (!matchesManifest) {
            nativeWarnings.append(
                QStringLiteral("Reference art changed since the skin manifest: %1")
                    .arg(QFileInfo(absolutePath).fileName()));
        }
        sourceFiles.append(QVariantMap{
            {QStringLiteral("format"), formats.at(index)},
            {QStringLiteral("path"), absolutePath},
            {QStringLiteral("sha256"), actualHash},
            {QStringLiteral("matchesManifest"), matchesManifest},
        });
        if (formats.at(index) == QStringLiteral("PNG")) {
            previewPath = absolutePath;
        }
    }

    const int cellWidth = profile.value(QStringLiteral("cellWidth")).toInt();
    const int cellHeight = profile.value(QStringLiteral("cellHeight")).toInt();
    const int screenColumns = profile.value(QStringLiteral("screenColumns")).toInt();
    const int screenRows = profile.value(QStringLiteral("screenRows")).toInt();
    const int referenceColumns = tileSize.at(0).toInt();
    const int referenceRows = tileSize.at(1).toInt();
    QImage surfaceImage(previewPath);
    if (cellWidth != 8 || cellHeight != 8
        || surfaceImage.size() != QSize(referenceColumns * 8, referenceRows * 8)) {
        setError(QStringLiteral("Native preview dimensions do not match its 8x8 tile grid"));
        return {};
    }

    const int logicalWidth = board.value(QStringLiteral("width")).toInt();
    const int logicalHeight = board.value(QStringLiteral("height")).toInt();
    const int spacingX = profile.value(QStringLiteral("spacingX")).toInt();
    const int spacingY = profile.value(QStringLiteral("spacingY")).toInt();
    const int margin = profile.value(QStringLiteral("boardMargin")).toInt();
    const int renderedWidth = 1 + (logicalWidth - 1) * spacingX;
    const int renderedHeight = 1 + (logicalHeight - 1) * spacingY;
    const int surfaceColumns = renderedWidth + 2 * margin;
    const int surfaceRows = renderedHeight + 2 * margin;
    const int hudRows = 3;
    if (surfaceColumns > screenColumns || surfaceRows > screenRows - hudRows) {
        setError(QStringLiteral(
            "The placeholder native renderer currently requires a top HUD layout"));
        return {};
    }
    const int surfaceCellX = (screenColumns - surfaceColumns) / 2;
    const int surfaceCellY = hudRows + (screenRows - hudRows - surfaceRows) / 2;
    QVector<bool> surfaceCells(surfaceColumns * surfaceRows, false);
    for (int y = 0; y < logicalHeight; ++y) {
        for (int x = 0; x < logicalWidth; ++x) {
            if (rows.at(y).at(x) == u' ') {
                continue;
            }
            const int centerX = margin + x * spacingX;
            const int centerY = margin + y * spacingY;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    const int fillX = centerX + dx;
                    const int fillY = centerY + dy;
                    if (fillX >= 0 && fillX < surfaceColumns
                        && fillY >= 0 && fillY < surfaceRows) {
                        surfaceCells[fillY * surfaceColumns + fillX] = true;
                    }
                }
            }
        }
    }

    QImage image(
        screenColumns * cellWidth,
        screenRows * cellHeight,
        QImage::Format_RGB32);
    image.fill(paletteColor(1));
    const QString backgroundId
        = board.value(QStringLiteral("backgroundId")).toString();
    const QString backgroundPath = QFileInfo(
        QDir(m_targetRoot).filePath(
            QStringLiteral("../assets/source/backgrounds/underwater/previews/adaptive16/%1-256x144-adaptive16.png")
                .arg(backgroundId))).absoluteFilePath();
    const QImage backgroundImage(backgroundPath);
    if (backgroundImage.size() != QSize(256, 144)) {
        setError(QStringLiteral("Background preview is missing or is not 256x144: %1")
            .arg(backgroundPath));
        return {};
    }
    for (int y = 0; y < backgroundImage.height(); ++y) {
        for (int x = 0; x < backgroundImage.width(); ++x) {
            image.setPixelColor(x, (3 * cellHeight) + y, backgroundImage.pixelColor(x, y));
        }
    }
    sourceFiles.append(QVariantMap{
        {QStringLiteral("format"), QStringLiteral("PNG background preview")},
        {QStringLiteral("path"), backgroundPath},
        {QStringLiteral("sha256"), sha256(backgroundPath)},
        {QStringLiteral("matchesManifest"), true},
    });
    // Match the cartridge's compact two-row status window: a 27-cell gray
    // face at columns 2-28, with a checkerboard shadow down the left and
    // across screen row 2. The background begins immediately below it.
    for (int y = 0; y < 2 * cellHeight; ++y) {
        for (int x = 2 * cellWidth; x < 29 * cellWidth; ++x) {
            image.setPixelColor(x, y, paletteColor(14));
        }
    }
    const auto drawShadowCell = [&](int cellX, int cellY) {
        for (int y = 0; y < cellHeight; ++y) {
            for (int x = 0; x < cellWidth; ++x) {
                image.setPixelColor(
                    cellX * cellWidth + x,
                    cellY * cellHeight + y,
                    ((x + y) & 1) ? paletteColor(14) : paletteColor(1));
            }
        }
    };
    drawShadowCell(1, 1);
    for (int x = 1; x < 28; ++x) {
        drawShadowCell(x, 2);
    }
    const QJsonObject dynamicSurface
        = manifest.value(QStringLiteral("dynamic_surface")).toObject();
    const int fillColor = dynamicSurface.value(QStringLiteral("fill_foreground")).toInt(-1);
    if (fillColor < 0 || fillColor > 15) {
        setError(QStringLiteral("The placeholder surface color is invalid"));
        return {};
    }
    QSet<QByteArray> surfacePatterns;
    QSet<QByteArray> edge90Patterns;
    QSet<QByteArray> edge45Patterns;
    QVariantList semanticSurfaceCells;
    int surfaceTileCount = 0;
    const int sourceTileX0 = std::max(
        0, (referenceColumns - surfaceColumns) / 2);
    const int sourceTileY0 = std::max(
        0, (referenceRows - surfaceRows) / 2);
    for (int y = 0; y < surfaceRows; ++y) {
        for (int x = 0; x < surfaceColumns; ++x) {
            if (!surfaceAt(surfaceCells, surfaceColumns, surfaceRows, x, y)) {
                continue;
            }
            const SurfaceTile tile = makeSurfaceTile(
                surfaceCells, surfaceColumns, surfaceRows, x, y);
            const QByteArray key = patternKey(tile.pattern);
            surfacePatterns.insert(key);
            if (tile.edge45) {
                edge45Patterns.insert(key);
            } else if (tile.edge90) {
                edge90Patterns.insert(key);
            }
            const int sourceTileX = std::min(
                referenceColumns - 1, sourceTileX0 + x);
            const int sourceTileY = std::min(
                referenceRows - 1, sourceTileY0 + y);
            for (int pixelY = 0; pixelY < cellHeight; ++pixelY) {
                for (int pixelX = 0; pixelX < cellWidth; ++pixelX) {
                    image.setPixelColor(
                        (surfaceCellX + x) * cellWidth + pixelX,
                        (surfaceCellY + y) * cellHeight + pixelY,
                        surfaceImage.pixelColor(
                            sourceTileX * cellWidth + pixelX,
                            sourceTileY * cellHeight + pixelY));
                }
            }
            semanticSurfaceCells.append(QVariantMap{
                {QStringLiteral("x"), x},
                {QStringLiteral("y"), y},
                {QStringLiteral("targetX"), surfaceCellX + x},
                {QStringLiteral("targetY"), surfaceCellY + y},
                {QStringLiteral("role"), tile.role},
            });
            ++surfaceTileCount;
        }
    }

    const int pegs = board.value(QStringLiteral("pegs")).toInt();
    if (twoPlayer) {
        drawText(
            &image,
            QStringLiteral("BOARD %1    TIME 00:00")
                .arg(board.value(QStringLiteral("number")).toInt(), 2, 10, u'0'),
            0, screenColumns, cellWidth, cellHeight, paletteColor(15));
        const QString playerLine = QStringLiteral("PEGS %1/%1  SCORE %2")
            .arg(pegs, 2, 10, u'0')
            .arg(0, 6, 10, u'0');
        drawText(
            &image,
            playerLine,
            1, screenColumns, cellWidth, cellHeight, paletteColor(1));
    } else {
        drawText(
            &image,
            QStringLiteral("BOARD %1   TIME 00:00")
                .arg(board.value(QStringLiteral("id")).toString()),
            0, screenColumns, cellWidth, cellHeight, paletteColor(1));
        drawText(
            &image,
            QStringLiteral("PEGS %1/%1  SCORE %2")
                .arg(pegs, 2, 10, u'0')
                .arg(0, 6, 10, u'0'),
            1, screenColumns, cellWidth, cellHeight, paletteColor(1));
    }

    std::array<unsigned char, 8> pegPattern = {};
    std::array<unsigned char, 8> holePattern = {};
    int pegColor = 0;
    int holeColor = 0;
    const QJsonObject roles = manifest.value(QStringLiteral("roles")).toObject();
    if (!readRole(roles, QStringLiteral("occupied_peg"), &pegPattern, &pegColor)
        || !readRole(roles, QStringLiteral("empty_hole"), &holePattern, &holeColor)) {
        setError(QStringLiteral("The TI board skin has invalid peg or hole roles"));
        return {};
    }

    const int boardCellX = surfaceCellX + margin;
    const int boardCellY = surfaceCellY + margin;
    QVariantList semanticCells;
    int occupiedCount = 0;
    int emptyCount = 0;
    for (int y = 0; y < logicalHeight; ++y) {
        for (int x = 0; x < logicalWidth; ++x) {
            const QChar cell = rows.at(y).at(x);
            if (cell == u' ') {
                continue;
            }
            const bool occupied = cell == u'O';
            const int targetX = boardCellX + x * spacingX;
            const int targetY = boardCellY + y * spacingY;
            drawPattern(
                &image,
                targetX,
                targetY,
                cellWidth,
                cellHeight,
                occupied ? pegPattern : holePattern,
                paletteColor(occupied ? pegColor : holeColor));
            semanticCells.append(QVariantMap{
                {QStringLiteral("logicalX"), x},
                {QStringLiteral("logicalY"), y},
                {QStringLiteral("targetX"), targetX},
                {QStringLiteral("targetY"), targetY},
                {QStringLiteral("role"), occupied
                    ? QStringLiteral("occupied_peg")
                    : QStringLiteral("empty_hole")},
            });
            occupied ? ++occupiedCount : ++emptyCount;
        }
    }

    const QString description = board.value(QStringLiteral("description")).toString();
    drawText(
        &image,
        QString(std::max(0, 32 - static_cast<int>(description.size())), u' ')
            + description,
        23,
        screenColumns,
        cellWidth,
        cellHeight,
        paletteColor(15));

    QByteArray pngBytes;
    QBuffer buffer(&pngBytes);
    buffer.open(QIODevice::WriteOnly);
    if (!image.save(&buffer, "PNG")) {
        setError(QStringLiteral("Could not encode the native target preview"));
        return {};
    }
    return {
        {QStringLiteral("valid"), true},
        {QStringLiteral("imageDataUrl"), QStringLiteral("data:image/png;base64,")
            + QString::fromLatin1(pngBytes.toBase64())},
        {QStringLiteral("profileId"), profile.value(QStringLiteral("profileId"))},
        {QStringLiteral("skinId"), manifest.value(QStringLiteral("skin_id")).toString()},
        {QStringLiteral("skinName"), manifest.value(QStringLiteral("display_name")).toString()},
        {QStringLiteral("skinStatus"), manifest.value(QStringLiteral("status")).toString()},
        {QStringLiteral("surfaceRole"), QStringLiteral("native_template_texture")},
        {QStringLiteral("referenceSurfaceRole"), surfaceName},
        {QStringLiteral("referenceColumns"), referenceColumns},
        {QStringLiteral("referenceRows"), referenceRows},
        {QStringLiteral("surfaceColumns"), surfaceColumns},
        {QStringLiteral("surfaceRows"), surfaceRows},
        {QStringLiteral("surfaceOriginX"), surfaceCellX},
        {QStringLiteral("surfaceOriginY"), surfaceCellY},
        {QStringLiteral("screenWidth"), image.width()},
        {QStringLiteral("screenHeight"), image.height()},
        {QStringLiteral("boardOriginX"), boardCellX},
        {QStringLiteral("boardOriginY"), boardCellY},
        {QStringLiteral("occupiedTiles"), occupiedCount},
        {QStringLiteral("emptyTiles"), emptyCount},
        {QStringLiteral("surfaceTiles"), surfaceTileCount},
        {QStringLiteral("uniqueSurfacePatterns"), surfacePatterns.size()},
        {QStringLiteral("edge90Patterns"), edge90Patterns.size()},
        {QStringLiteral("edge45Patterns"), edge45Patterns.size()},
        {QStringLiteral("semanticSurfaceCells"), semanticSurfaceCells},
        {QStringLiteral("semanticCells"), semanticCells},
        {QStringLiteral("sourceFiles"), sourceFiles},
        {QStringLiteral("nativeWarnings"), nativeWarnings},
        {QStringLiteral("twoPlayer"), twoPlayer},
        {QStringLiteral("backgroundId"), backgroundId},
        {QStringLiteral("backgroundPath"), backgroundPath},
        {QStringLiteral("artifactSummary"),
            QStringLiteral("%1 native-textured surface tiles from the %2 template; %3 mask patterns")
                .arg(surfaceTileCount)
                .arg(surfaceName)
                .arg(surfacePatterns.size())},
    };
}


void TargetPreviewModel::setError(const QString &message)
{
    if (m_errorString == message) {
        return;
    }
    m_errorString = message;
    emit errorStringChanged();
}
