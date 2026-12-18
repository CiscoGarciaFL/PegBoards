#include "TileSetModel.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>


namespace {

QString resolvedPath(const QDir &directory, const QString &path)
{
    if (path.isEmpty()) {
        return {};
    }
    return QFileInfo(directory.filePath(path)).absoluteFilePath();
}

}


TileSetModel::TileSetModel(QObject *parent)
    : QObject(parent)
{
}


bool TileSetModel::valid() const { return m_valid; }
QString TileSetModel::errorString() const { return m_errorString; }
QString TileSetModel::sourcePath() const { return m_sourcePath; }
QString TileSetModel::tileSetId() const { return m_tileSetId; }
QString TileSetModel::displayName() const { return m_displayName; }
QVariantList TileSetModel::sources() const { return m_sources; }
int TileSetModel::count() const { return m_tiles.size(); }
QVariantList TileSetModel::tiles() const { return m_tiles; }


bool TileSetModel::load(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        clear(path, QStringLiteral("Cannot open tile-set manifest: %1").arg(path));
        return false;
    }
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        clear(path, QStringLiteral("Invalid tile-set JSON: %1").arg(parseError.errorString()));
        return false;
    }
    const QJsonObject root = document.object();
    const QString id = root.value(QStringLiteral("tileset_id")).toString();
    const QString name = root.value(QStringLiteral("display_name")).toString();
    const QJsonArray sourceArray = root.value(QStringLiteral("sources")).toArray();
    static const QRegularExpression idPattern(
        QStringLiteral("^[a-z0-9]+(?:-[a-z0-9]+)*$"));
    if (root.value(QStringLiteral("format_version")).toInt() != 1
        || !idPattern.match(id).hasMatch()
        || name.isEmpty()
        || sourceArray.isEmpty()) {
        clear(path, QStringLiteral("Tile-set manifest header is invalid"));
        return false;
    }

    const QDir directory = QFileInfo(path).dir();
    QVariantList sources;
    QVariantList tiles;
    QHash<QString, QVariantMap> tilesById;
    QSet<QString> sourceIdentifiers;
    for (const QJsonValue &value : sourceArray) {
        const QJsonObject object = value.toObject();
        const QString sourceId = object.value(QStringLiteral("id")).toString();
        const QString sourceName = object.value(QStringLiteral("display_name")).toString();
        const int columns = object.value(QStringLiteral("columns")).toInt();
        const int rows = object.value(QStringLiteral("rows")).toInt();
        const QString previewPath = resolvedPath(
            directory, object.value(QStringLiteral("preview_path")).toString());
        const QString patternPath = resolvedPath(
            directory, object.value(QStringLiteral("pattern_path")).toString());
        const QString colorPath = resolvedPath(
            directory, object.value(QStringLiteral("color_path")).toString());
        if (!idPattern.match(sourceId).hasMatch()
            || sourceIdentifiers.contains(sourceId)
            || sourceName.isEmpty()
            || columns < 1 || columns > 32
            || rows < 1 || rows > 24) {
            clear(path, QStringLiteral("Tile-set contains an invalid or duplicate source"));
            return false;
        }
        if (!QFileInfo::exists(previewPath)
            || !QFileInfo::exists(patternPath)
            || !QFileInfo::exists(colorPath)) {
            clear(
                path,
                QStringLiteral("Source %1 is missing its preview or TIAI/TIAK file")
                    .arg(sourceId));
            return false;
        }
        sourceIdentifiers.insert(sourceId);
        const QString previewUrl = QUrl::fromLocalFile(previewPath).toString();
        sources.append(QVariantMap{
            {QStringLiteral("id"), sourceId},
            {QStringLiteral("displayName"), sourceName},
            {QStringLiteral("previewUrl"), previewUrl},
            {QStringLiteral("patternPath"), patternPath},
            {QStringLiteral("colorPath"), colorPath},
            {QStringLiteral("columns"), columns},
            {QStringLiteral("rows"), rows},
            {QStringLiteral("tileCount"), columns * rows},
        });
        for (int row = 0; row < rows; ++row) {
            for (int column = 0; column < columns; ++column) {
                const QString tileId = QStringLiteral("%1-r%2-c%3")
                    .arg(sourceId)
                    .arg(row, 2, 10, QLatin1Char('0'))
                    .arg(column, 2, 10, QLatin1Char('0'));
                const QVariantMap tile{
                    {QStringLiteral("id"), tileId},
                    {QStringLiteral("sourceId"), sourceId},
                    {QStringLiteral("sourceName"), sourceName},
                    {QStringLiteral("previewUrl"), previewUrl},
                    {QStringLiteral("column"), column},
                    {QStringLiteral("row"), row},
                };
                tiles.append(tile);
                tilesById.insert(tileId, tile);
            }
        }
    }

    m_valid = true;
    m_errorString.clear();
    m_sourcePath = QFileInfo(path).absoluteFilePath();
    m_tileSetId = id;
    m_displayName = name;
    m_sources = sources;
    m_tiles = tiles;
    m_tilesById = tilesById;
    emit changed();
    return true;
}


QVariantMap TileSetModel::sourceAt(int index) const
{
    return index >= 0 && index < m_sources.size()
        ? m_sources.at(index).toMap() : QVariantMap{};
}


QVariantMap TileSetModel::sourceById(const QString &id) const
{
    for (const QVariant &source : m_sources) {
        const QVariantMap object = source.toMap();
        if (object.value(QStringLiteral("id")).toString() == id) {
            return object;
        }
    }
    return {};
}


QVariantList TileSetModel::tilesForSource(const QString &sourceId) const
{
    QVariantList result;
    for (const QVariant &tile : m_tiles) {
        if (tile.toMap().value(QStringLiteral("sourceId")).toString() == sourceId) {
            result.append(tile);
        }
    }
    return result;
}


QVariantMap TileSetModel::tileAt(int index) const
{
    return index >= 0 && index < m_tiles.size()
        ? m_tiles.at(index).toMap() : QVariantMap{};
}


QVariantMap TileSetModel::tileById(const QString &id) const
{
    return m_tilesById.value(id);
}


void TileSetModel::clear(const QString &path, const QString &error)
{
    m_valid = false;
    m_errorString = error;
    m_sourcePath = path;
    m_tileSetId.clear();
    m_displayName.clear();
    m_sources.clear();
    m_tiles.clear();
    m_tilesById.clear();
    emit changed();
}
