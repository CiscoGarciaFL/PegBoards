#include "TargetProfileModel.hpp"

#include <algorithm>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>


namespace {

bool readPair(
    const QJsonObject &object,
    const QString &name,
    int *first,
    int *second,
    QString *error)
{
    const QJsonArray values = object.value(name).toArray();
    if (values.size() != 2 || values.at(0).toInt() < 1 || values.at(1).toInt() < 1) {
        *error = QStringLiteral("%1 must contain two positive integers").arg(name);
        return false;
    }
    *first = values.at(0).toInt();
    *second = values.at(1).toInt();
    return true;
}


bool readRectangle(const QJsonValue &value, QRect *rectangle)
{
    const QJsonArray values = value.toArray();
    if (values.size() != 4) {
        return false;
    }
    const int x = values.at(0).toInt(-1);
    const int y = values.at(1).toInt(-1);
    const int width = values.at(2).toInt(-1);
    const int height = values.at(3).toInt(-1);
    if (x < 0 || y < 0 || width < 1 || height < 1) {
        return false;
    }
    *rectangle = QRect(x, y, width, height);
    return true;
}

} // namespace


TargetProfileModel::TargetProfileModel(QObject *parent)
    : QAbstractListModel(parent)
{
}


int TargetProfileModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_profiles.size();
}


int TargetProfileModel::count() const
{
    return m_profiles.size();
}


QVariant TargetProfileModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_profiles.size()) {
        return {};
    }
    const Profile &profile = m_profiles.at(index.row());
    switch (role) {
    case ProfileIdRole:
        return profile.profileId;
    case TargetIdRole:
        return profile.targetId;
    case ModeIdRole:
        return profile.modeId;
    case DisplayNameRole:
        return profile.displayName;
    case StatusRole:
        return profile.status;
    case CellWidthRole:
        return profile.cellWidth;
    case CellHeightRole:
        return profile.cellHeight;
    case ScreenColumnsRole:
        return profile.screenColumns;
    case ScreenRowsRole:
        return profile.screenRows;
    case AssetFormatsRole:
        return profile.assetFormats;
    case CompilerStrategyRole:
        return profile.compilerStrategy;
    default:
        return {};
    }
}


QHash<int, QByteArray> TargetProfileModel::roleNames() const
{
    return {
        {ProfileIdRole, "profileId"},
        {TargetIdRole, "targetId"},
        {ModeIdRole, "modeId"},
        {DisplayNameRole, "displayName"},
        {StatusRole, "status"},
        {CellWidthRole, "cellWidth"},
        {CellHeightRole, "cellHeight"},
        {ScreenColumnsRole, "screenColumns"},
        {ScreenRowsRole, "screenRows"},
        {AssetFormatsRole, "assetFormats"},
        {CompilerStrategyRole, "compilerStrategy"},
    };
}


bool TargetProfileModel::valid() const
{
    return m_valid;
}


QString TargetProfileModel::errorString() const
{
    return m_errorString;
}


bool TargetProfileModel::loadFromRoot(const QString &rootPath)
{
    QList<Profile> loaded;
    const QFileInfoList targets = QDir(rootPath).entryInfoList(
        QDir::Dirs | QDir::NoDotAndDotDot,
        QDir::Name);
    for (const QFileInfo &target : targets) {
        const QDir profileDirectory(target.filePath() + QStringLiteral("/display_profiles"));
        const QFileInfoList files = profileDirectory.entryInfoList(
            {QStringLiteral("*.json")},
            QDir::Files,
            QDir::Name);
        for (const QFileInfo &fileInfo : files) {
            QFile file(fileInfo.filePath());
            if (!file.open(QIODevice::ReadOnly)) {
                clearWithError(
                    QStringLiteral("Cannot open display profile %1").arg(fileInfo.filePath()));
                return false;
            }
            QJsonParseError parseError;
            const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
            if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
                clearWithError(
                    QStringLiteral("Invalid display profile %1: %2")
                        .arg(fileInfo.filePath(), parseError.errorString()));
                return false;
            }

            const QJsonObject object = document.object();
            Profile profile;
            profile.profileId = object.value(QStringLiteral("profile_id")).toString();
            profile.targetId = object.value(QStringLiteral("target_id")).toString();
            profile.modeId = object.value(QStringLiteral("mode_id")).toString();
            profile.displayName = object.value(QStringLiteral("display_name")).toString();
            profile.status = object.value(QStringLiteral("status")).toString();
            profile.boardMargin = object.value(QStringLiteral("board_margin_cells")).toInt(-1);
            profile.compilerStrategy
                = object.value(QStringLiteral("compiler_strategy_id")).toString();
            profile.sourcePath = fileInfo.filePath();
            QString error;
            if (object.value(QStringLiteral("format_version")).toInt(-1) != 1
                || profile.profileId.isEmpty()
                || profile.targetId.isEmpty()
                || profile.modeId.isEmpty()
                || profile.displayName.isEmpty()
                || profile.status.isEmpty()
                || profile.boardMargin < 0
                || profile.compilerStrategy.isEmpty()
                || !readPair(
                    object,
                    QStringLiteral("cell_pixels"),
                    &profile.cellWidth,
                    &profile.cellHeight,
                    &error)
                || !readPair(
                    object,
                    QStringLiteral("screen_cells"),
                    &profile.screenColumns,
                    &profile.screenRows,
                    &error)
                || !readPair(
                    object,
                    QStringLiteral("logical_spacing"),
                    &profile.spacingX,
                    &profile.spacingY,
                    &error)) {
                clearWithError(
                    QStringLiteral("Invalid display profile %1: %2")
                        .arg(fileInfo.filePath(), error));
                return false;
            }

            const QJsonObject layouts = object.value(QStringLiteral("hud_layouts")).toObject();
            const auto readLayouts = [&](const QString &name, QList<Placement> *destination) {
                const QJsonArray entries = layouts.value(name).toArray();
                for (const QJsonValue &entryValue : entries) {
                    const QJsonObject entry = entryValue.toObject();
                    Placement placement;
                    placement.name = entry.value(QStringLiteral("placement")).toString();
                    if (placement.name.isEmpty()
                        || !readRectangle(entry.value(QStringLiteral("reserved")), &placement.reserved)
                        || !readRectangle(entry.value(QStringLiteral("board_area")), &placement.boardArea)
                        || !QRect(0, 0, profile.screenColumns, profile.screenRows)
                            .contains(placement.reserved)
                        || !QRect(0, 0, profile.screenColumns, profile.screenRows)
                            .contains(placement.boardArea)) {
                        return false;
                    }
                    destination->append(placement);
                }
                return !destination->isEmpty();
            };
            if (!readLayouts(QStringLiteral("one_player"), &profile.onePlayerLayouts)
                || !readLayouts(QStringLiteral("two_player"), &profile.twoPlayerLayouts)) {
                clearWithError(
                    QStringLiteral("Invalid HUD layouts in %1").arg(fileInfo.filePath()));
                return false;
            }

            for (const QJsonValue &format
                 : object.value(QStringLiteral("accepted_asset_formats")).toArray()) {
                if (!format.isString() || format.toString().isEmpty()) {
                    clearWithError(
                        QStringLiteral("Invalid asset format in %1").arg(fileInfo.filePath()));
                    return false;
                }
                profile.assetFormats.append(format.toString());
            }
            if (profile.assetFormats.isEmpty()) {
                clearWithError(
                    QStringLiteral("Display profile has no asset formats: %1")
                        .arg(fileInfo.filePath()));
                return false;
            }
            profile.capacityLimits
                = object.value(QStringLiteral("capacity_limits")).toObject().toVariantMap();
            if (profile.capacityLimits.isEmpty()) {
                clearWithError(
                    QStringLiteral("Display profile has no capacity limits: %1")
                        .arg(fileInfo.filePath()));
                return false;
            }
            if (std::any_of(
                    loaded.cbegin(),
                    loaded.cend(),
                    [&](const Profile &existing) {
                        return existing.profileId == profile.profileId;
                    })) {
                clearWithError(
                    QStringLiteral("Duplicate display profile ID: %1").arg(profile.profileId));
                return false;
            }
            loaded.append(profile);
        }
    }
    if (loaded.isEmpty()) {
        clearWithError(QStringLiteral("No target display profiles were found under %1").arg(rootPath));
        return false;
    }
    std::sort(
        loaded.begin(),
        loaded.end(),
        [](const Profile &left, const Profile &right) {
            if (left.status != right.status) {
                return left.status == QStringLiteral("supported");
            }
            return left.displayName < right.displayName;
        });

    beginResetModel();
    m_profiles = loaded;
    endResetModel();
    m_valid = true;
    m_errorString.clear();
    emit countChanged();
    emit validChanged();
    emit errorStringChanged();
    return true;
}


QVariantMap TargetProfileModel::profileAt(int index) const
{
    if (index < 0 || index >= m_profiles.size()) {
        return {};
    }
    return toVariantMap(m_profiles.at(index));
}


QVariantMap TargetProfileModel::fitReport(
    int profileIndex,
    int logicalWidth,
    int logicalHeight,
    bool twoPlayer) const
{
    if (profileIndex < 0 || profileIndex >= m_profiles.size()
        || logicalWidth < 1 || logicalHeight < 1) {
        return {};
    }
    const Profile &profile = m_profiles.at(profileIndex);
    const int renderedWidth = 1 + (logicalWidth - 1) * profile.spacingX;
    const int renderedHeight = 1 + (logicalHeight - 1) * profile.spacingY;
    const int requiredWidth = renderedWidth + 2 * profile.boardMargin;
    const int requiredHeight = renderedHeight + 2 * profile.boardMargin;
    const QList<Placement> &layouts
        = twoPlayer ? profile.twoPlayerLayouts : profile.onePlayerLayouts;

    const Placement *best = nullptr;
    int widestArea = 0;
    int tallestArea = 0;
    for (const Placement &placement : layouts) {
        widestArea = std::max(widestArea, placement.boardArea.width());
        tallestArea = std::max(tallestArea, placement.boardArea.height());
        if (requiredWidth <= placement.boardArea.width()
            && requiredHeight <= placement.boardArea.height()) {
            if (best == nullptr) {
                best = &placement;
            }
        }
    }

    QVariantMap result = {
        {QStringLiteral("profileId"), profile.profileId},
        {QStringLiteral("displayName"), profile.displayName},
        {QStringLiteral("status"), profile.status},
        {QStringLiteral("twoPlayer"), twoPlayer},
        {QStringLiteral("fits"), best != nullptr},
        {QStringLiteral("logicalWidth"), logicalWidth},
        {QStringLiteral("logicalHeight"), logicalHeight},
        {QStringLiteral("renderedWidth"), renderedWidth},
        {QStringLiteral("renderedHeight"), renderedHeight},
        {QStringLiteral("requiredWidth"), requiredWidth},
        {QStringLiteral("requiredHeight"), requiredHeight},
        {QStringLiteral("widestArea"), widestArea},
        {QStringLiteral("tallestArea"), tallestArea},
        {QStringLiteral("screenColumns"), profile.screenColumns},
        {QStringLiteral("screenRows"), profile.screenRows},
        {QStringLiteral("assetFormats"), profile.assetFormats},
        {QStringLiteral("compilerStrategy"), profile.compilerStrategy},
    };
    if (best != nullptr) {
        result.insert(QStringLiteral("placement"), best->name);
        result.insert(QStringLiteral("availableWidth"), best->boardArea.width());
        result.insert(QStringLiteral("availableHeight"), best->boardArea.height());
        result.insert(QStringLiteral("originX"), best->boardArea.x());
        result.insert(QStringLiteral("originY"), best->boardArea.y());
    }
    return result;
}


void TargetProfileModel::clearWithError(const QString &message)
{
    beginResetModel();
    m_profiles.clear();
    endResetModel();
    m_valid = false;
    m_errorString = message;
    emit countChanged();
    emit validChanged();
    emit errorStringChanged();
}


QVariantMap TargetProfileModel::toVariantMap(const Profile &profile)
{
    return {
        {QStringLiteral("profileId"), profile.profileId},
        {QStringLiteral("targetId"), profile.targetId},
        {QStringLiteral("modeId"), profile.modeId},
        {QStringLiteral("displayName"), profile.displayName},
        {QStringLiteral("status"), profile.status},
        {QStringLiteral("cellWidth"), profile.cellWidth},
        {QStringLiteral("cellHeight"), profile.cellHeight},
        {QStringLiteral("screenColumns"), profile.screenColumns},
        {QStringLiteral("screenRows"), profile.screenRows},
        {QStringLiteral("spacingX"), profile.spacingX},
        {QStringLiteral("spacingY"), profile.spacingY},
        {QStringLiteral("boardMargin"), profile.boardMargin},
        {QStringLiteral("capacityLimits"), profile.capacityLimits},
        {QStringLiteral("assetFormats"), profile.assetFormats},
        {QStringLiteral("compilerStrategy"), profile.compilerStrategy},
        {QStringLiteral("sourcePath"), profile.sourcePath},
    };
}
