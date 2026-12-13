#include "BoardCatalogModel.hpp"

#include "pegboards/runtime/pegboards_runtime.h"

#include <algorithm>
#include <array>
#include <functional>
#include <QByteArray>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QtConcurrentRun>
#include <QUndoCommand>


class BoardEditCommand final : public QUndoCommand
{
public:
    BoardEditCommand(
        BoardCatalogModel *model,
        int index,
        const BoardCatalogModel::Board &before,
        const BoardCatalogModel::Board &after,
        const QString &description)
        : m_model(model)
        , m_index(index)
        , m_before(before)
        , m_after(after)
    {
        setText(description);
    }

    void undo() override
    {
        m_model->applyBoard(m_index, m_before);
    }

    void redo() override
    {
        m_model->applyBoard(m_index, m_after);
    }

private:
    BoardCatalogModel *m_model;
    int m_index;
    BoardCatalogModel::Board m_before;
    BoardCatalogModel::Board m_after;
};


namespace {

struct RuntimeSnapshot {
    PBBoard board = {};
    std::array<unsigned char, PB_MAX_PLANE_BYTES> holes = {};
    std::array<unsigned char, PB_MAX_PLANE_BYTES> pegs = {};
};


struct RuntimeMove {
    int sourceX;
    int sourceY;
    int dx;
    int dy;
};


void setPlaneBit(
    std::array<unsigned char, PB_MAX_PLANE_BYTES> *plane,
    int index)
{
    (*plane)[static_cast<std::size_t>(index / 8)]
        |= static_cast<unsigned char>(0x80u >> (index & 7));
}


bool buildRuntimeSnapshot(
    int number,
    const QString &difficulty,
    int width,
    int height,
    const QStringList &axes,
    int parSeconds,
    int basePoints,
    bool twoPlayer,
    const QStringList &rows,
    RuntimeSnapshot *snapshot,
    QString *error)
{
    if (snapshot == nullptr || error == nullptr) {
        return false;
    }
    if (width < 1 || width > static_cast<int>(PB_MAX_WIDTH)
        || height < 1 || height > static_cast<int>(PB_MAX_HEIGHT)
        || rows.size() != height) {
        *error = QStringLiteral("Board dimensions cannot be analyzed");
        return false;
    }

    unsigned char directionMask = 0u;
    if (axes.contains(QStringLiteral("horizontal"))) {
        directionMask |= PB_AXIS_HORIZONTAL;
    }
    if (axes.contains(QStringLiteral("vertical"))) {
        directionMask |= PB_AXIS_VERTICAL;
    }
    if (axes.contains(QStringLiteral("diagonal_down"))) {
        directionMask |= PB_AXIS_DIAGONAL_DOWN;
    }
    if (axes.contains(QStringLiteral("diagonal_up"))) {
        directionMask |= PB_AXIS_DIAGONAL_UP;
    }
    if (directionMask == 0u) {
        *error = QStringLiteral("At least one movement axis is required for analysis");
        return false;
    }

    int holeCount = 0;
    int pegCount = 0;
    for (int y = 0; y < height; ++y) {
        if (rows.at(y).size() != width) {
            *error = QStringLiteral("Board rows are not rectangular");
            return false;
        }
        for (int x = 0; x < width; ++x) {
            const QChar cell = rows.at(y).at(x);
            const int index = y * width + x;
            if (cell != u' ') {
                setPlaneBit(&snapshot->holes, index);
                ++holeCount;
            }
            if (cell == u'O') {
                setPlaneBit(&snapshot->pegs, index);
                ++pegCount;
            }
        }
    }
    if (holeCount == 0 || pegCount < 2 || pegCount > holeCount) {
        *error = QStringLiteral("A board needs holes and at least two pegs for analysis");
        return false;
    }

    unsigned char difficultyValue = 0u;
    if (difficulty == QStringLiteral("novice")) {
        difficultyValue = 1u;
    } else if (difficulty == QStringLiteral("expert")) {
        difficultyValue = 2u;
    }

    snapshot->board.number = static_cast<unsigned char>(number);
    snapshot->board.difficulty = difficultyValue;
    snapshot->board.width = static_cast<unsigned char>(width);
    snapshot->board.height = static_cast<unsigned char>(height);
    snapshot->board.direction_mask = directionMask;
    snapshot->board.flags = twoPlayer ? PB_FLAG_TWO_PLAYER : 0u;
    snapshot->board.hole_count = static_cast<unsigned char>(holeCount);
    snapshot->board.initial_peg_count = static_cast<unsigned char>(pegCount);
    snapshot->board.par_seconds = static_cast<unsigned short>(parSeconds);
    snapshot->board.base_points = static_cast<unsigned short>(basePoints);
    snapshot->board.cell_count = static_cast<unsigned short>(width * height);
    snapshot->board.plane_bytes = static_cast<unsigned char>((width * height + 7) / 8);
    snapshot->board.hole_plane = snapshot->holes.data();
    snapshot->board.initial_peg_plane = snapshot->pegs.data();
    return true;
}


QList<RuntimeMove> enumerateMoves(const PBBoard *board, const PBState *state)
{
    static constexpr int directions[8][2] = {
        {-1, -1}, {0, -1}, {1, -1},
        {-1, 0},            {1, 0},
        {-1, 1},  {0, 1},  {1, 1},
    };
    QList<RuntimeMove> moves;
    for (int y = 0; y < static_cast<int>(board->height); ++y) {
        for (int x = 0; x < static_cast<int>(board->width); ++x) {
            for (const auto &direction : directions) {
                if (pb_move_is_legal(
                        board,
                        state,
                        x,
                        y,
                        direction[0],
                        direction[1])) {
                    moves.append({x, y, direction[0], direction[1]});
                }
            }
        }
    }
    return moves;
}

QString requiredString(const QJsonObject &object, const QString &name, QString *error)
{
    const QJsonValue value = object.value(name);
    if (!value.isString() || value.toString().isEmpty()) {
        *error = QStringLiteral("%1 must be a nonempty string").arg(name);
        return {};
    }
    return value.toString();
}


int requiredInteger(const QJsonObject &object, const QString &name, QString *error)
{
    const QJsonValue value = object.value(name);
    if (!value.isDouble() || value.toDouble() != value.toInt()) {
        *error = QStringLiteral("%1 must be an integer").arg(name);
        return 0;
    }
    return value.toInt();
}

} // namespace


BoardCatalogModel::BoardCatalogModel(QObject *parent)
    : QAbstractListModel(parent)
{
    connect(&m_undoStack, &QUndoStack::cleanChanged, this, &BoardCatalogModel::dirtyChanged);
    connect(&m_undoStack, &QUndoStack::canUndoChanged, this, &BoardCatalogModel::canUndoChanged);
    connect(&m_undoStack, &QUndoStack::canRedoChanged, this, &BoardCatalogModel::canRedoChanged);
    connect(&m_undoStack, &QUndoStack::undoTextChanged, this, &BoardCatalogModel::undoTextChanged);
    connect(&m_undoStack, &QUndoStack::redoTextChanged, this, &BoardCatalogModel::redoTextChanged);
    connect(&m_analysisWatcher, &QFutureWatcher<QVariantMap>::finished, this, [this]() {
        const QVariantMap completed = m_analysisWatcher.result();
        const quint64 completedRevision
            = completed.value(QStringLiteral("_revision")).toULongLong();
        const int completedIndex
            = completed.value(QStringLiteral("_boardIndex")).toInt();

        m_analysisRunning = false;
        emit analysisRunningChanged();
        if (completedRevision != m_revision
            || completedIndex < 0
            || completedIndex >= m_boards.size()) {
            return;
        }

        m_analysisResult = completed;
        m_analysisResult.remove(QStringLiteral("_revision"));
        m_analysisResult.remove(QStringLiteral("_boardIndex"));
        m_analysisBoardIndex = completedIndex;
        rebuildIssues();
        emit analysisChanged();
    });
}


int BoardCatalogModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_boards.size();
}


int BoardCatalogModel::count() const
{
    return m_boards.size();
}


QVariant BoardCatalogModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_boards.size()) {
        return {};
    }

    const Board &board = m_boards.at(index.row());
    switch (role) {
    case BoardIdRole:
        return board.id;
    case NumberRole:
        return board.number;
    case DifficultyRole:
        return board.difficulty;
    case WidthRole:
        return board.width;
    case HeightRole:
        return board.height;
    case AxesRole:
        return board.axes;
    case ParSecondsRole:
        return board.parSeconds;
    case BasePointsRole:
        return board.basePoints;
    case TwoPlayerRole:
        return board.twoPlayer;
    case RowsRole:
        return board.rows;
    case HolesRole:
        return board.holes;
    case PegsRole:
        return board.pegs;
    default:
        return {};
    }
}


QHash<int, QByteArray> BoardCatalogModel::roleNames() const
{
    return {
        {BoardIdRole, "boardId"},
        {NumberRole, "number"},
        {DifficultyRole, "difficulty"},
        {WidthRole, "boardWidth"},
        {HeightRole, "boardHeight"},
        {AxesRole, "axes"},
        {ParSecondsRole, "parSeconds"},
        {BasePointsRole, "basePoints"},
        {TwoPlayerRole, "twoPlayer"},
        {RowsRole, "rows"},
        {HolesRole, "holes"},
        {PegsRole, "pegs"},
    };
}


QString BoardCatalogModel::sourcePath() const
{
    return m_sourcePath;
}


QString BoardCatalogModel::errorString() const
{
    return m_errorString;
}


bool BoardCatalogModel::valid() const
{
    return m_valid;
}


bool BoardCatalogModel::dirty() const
{
    return !m_undoStack.isClean();
}


bool BoardCatalogModel::canUndo() const
{
    return m_undoStack.canUndo();
}


bool BoardCatalogModel::canRedo() const
{
    return m_undoStack.canRedo();
}


QString BoardCatalogModel::undoText() const
{
    return m_undoStack.undoText();
}


QString BoardCatalogModel::redoText() const
{
    return m_undoStack.redoText();
}


QVariantList BoardCatalogModel::issues() const
{
    return m_issues;
}


int BoardCatalogModel::issueCount() const
{
    return m_issues.size();
}


int BoardCatalogModel::errorCount() const
{
    return m_errorCount;
}


int BoardCatalogModel::warningCount() const
{
    return m_warningCount;
}


bool BoardCatalogModel::analysisRunning() const
{
    return m_analysisRunning;
}


int BoardCatalogModel::analysisBoardIndex() const
{
    return m_analysisBoardIndex;
}


QVariantMap BoardCatalogModel::analysisResult() const
{
    return m_analysisResult;
}


bool BoardCatalogModel::load(const QString &path)
{
    QFile source(path);
    if (!source.open(QIODevice::ReadOnly)) {
        clearWithError(path, QStringLiteral("Cannot open catalog: %1").arg(source.errorString()));
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(source.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        clearWithError(
            path,
            QStringLiteral("Catalog JSON is invalid: %1").arg(parseError.errorString()));
        return false;
    }

    const QJsonObject root = document.object();
    if (root.value(QStringLiteral("format_version")).toInt(-1) != 1) {
        clearWithError(path, QStringLiteral("Only board catalog format version 1 is supported"));
        return false;
    }
    const QJsonValue boardsValue = root.value(QStringLiteral("boards"));
    if (!boardsValue.isArray() || boardsValue.toArray().isEmpty()) {
        clearWithError(path, QStringLiteral("boards must be a nonempty array"));
        return false;
    }

    QList<Board> loaded;
    const QSet<QString> difficulties = {
        QStringLiteral("beginner"),
        QStringLiteral("novice"),
        QStringLiteral("expert"),
    };
    const QSet<QString> knownAxes = {
        QStringLiteral("horizontal"),
        QStringLiteral("vertical"),
        QStringLiteral("diagonal_down"),
        QStringLiteral("diagonal_up"),
    };

    const QJsonArray boardArray = boardsValue.toArray();
    for (qsizetype boardIndex = 0; boardIndex < boardArray.size(); ++boardIndex) {
        if (!boardArray.at(boardIndex).isObject()) {
            clearWithError(path, QStringLiteral("Board %1 must be an object").arg(boardIndex));
            return false;
        }
        const QJsonObject object = boardArray.at(boardIndex).toObject();
        QString error;
        Board board;
        board.id = requiredString(object, QStringLiteral("id"), &error);
        board.number = requiredInteger(object, QStringLiteral("number"), &error);
        board.difficulty = requiredString(object, QStringLiteral("difficulty"), &error);
        board.parSeconds = requiredInteger(object, QStringLiteral("par_seconds"), &error);
        board.basePoints = requiredInteger(object, QStringLiteral("base_points"), &error);
        if (!error.isEmpty()) {
            clearWithError(path, QStringLiteral("Board %1: %2").arg(boardIndex).arg(error));
            return false;
        }
        if (!difficulties.contains(board.difficulty)) {
            clearWithError(path, QStringLiteral("%1 has an unknown difficulty").arg(board.id));
            return false;
        }
        if (!object.value(QStringLiteral("two_player")).isBool()) {
            clearWithError(path, QStringLiteral("%1 two_player must be boolean").arg(board.id));
            return false;
        }
        board.twoPlayer = object.value(QStringLiteral("two_player")).toBool();

        const QJsonValue axesValue = object.value(QStringLiteral("axes"));
        if (!axesValue.isArray() || axesValue.toArray().isEmpty()) {
            clearWithError(path, QStringLiteral("%1 axes must be a nonempty array").arg(board.id));
            return false;
        }
        for (const QJsonValue axisValue : axesValue.toArray()) {
            const QString axis = axisValue.toString();
            if (!knownAxes.contains(axis) || board.axes.contains(axis)) {
                clearWithError(path, QStringLiteral("%1 has an invalid or duplicate axis").arg(board.id));
                return false;
            }
            board.axes.append(axis);
        }

        const QJsonValue rowsValue = object.value(QStringLiteral("rows"));
        if (!rowsValue.isArray() || rowsValue.toArray().isEmpty()
            || rowsValue.toArray().size() > 15) {
            clearWithError(path, QStringLiteral("%1 rows must contain 1 to 15 entries").arg(board.id));
            return false;
        }
        for (const QJsonValue rowValue : rowsValue.toArray()) {
            if (!rowValue.isString()) {
                clearWithError(path, QStringLiteral("%1 contains a non-string row").arg(board.id));
                return false;
            }
            const QString row = rowValue.toString();
            if (board.width == 0) {
                board.width = row.size();
            }
            if (row.isEmpty() || row.size() != board.width || row.size() > 15) {
                clearWithError(path, QStringLiteral("%1 rows must be rectangular and at most 15 wide").arg(board.id));
                return false;
            }
            for (const QChar cell : row) {
                if (cell != u' ' && cell != u'O' && cell != u'.') {
                    clearWithError(path, QStringLiteral("%1 contains an invalid cell").arg(board.id));
                    return false;
                }
                if (cell != u' ') {
                    ++board.holes;
                }
                if (cell == u'O') {
                    ++board.pegs;
                }
            }
            board.rows.append(row);
        }
        board.height = board.rows.size();
        loaded.append(board);
    }

    beginResetModel();
    m_boards = loaded;
    endResetModel();
    m_sourcePath = path;
    m_errorString.clear();
    m_valid = true;
    m_undoStack.clear();
    m_undoStack.setClean();
    ++m_revision;
    invalidateAnalysis();
    rebuildIssues();
    emit countChanged();
    emit sourcePathChanged();
    emit errorStringChanged();
    emit validChanged();
    return true;
}


QVariantMap BoardCatalogModel::boardAt(int index) const
{
    if (index < 0 || index >= m_boards.size()) {
        return {};
    }
    return toVariantMap(m_boards.at(index));
}


bool BoardCatalogModel::setCell(
    int boardIndex,
    int x,
    int y,
    const QString &state)
{
    if (boardIndex < 0 || boardIndex >= m_boards.size()) {
        setError(QStringLiteral("Board index is outside the catalog"));
        return false;
    }
    const Board &before = m_boards.at(boardIndex);
    if (x < 0 || x >= before.width || y < 0 || y >= before.height) {
        setError(QStringLiteral("Cell coordinate is outside the board grid"));
        return false;
    }

    QChar value;
    QString description;
    if (state == QStringLiteral("peg")) {
        value = u'O';
        description = QStringLiteral("Paint occupied peg");
    } else if (state == QStringLiteral("hole")) {
        value = u'.';
        description = QStringLiteral("Paint empty hole");
    } else if (state == QStringLiteral("outside")) {
        value = u' ';
        description = QStringLiteral("Paint outside cell");
    } else {
        setError(QStringLiteral("Unknown cell paint state: %1").arg(state));
        return false;
    }

    Board after = before;
    QString row = after.rows.at(y);
    if (row.at(x) == value) {
        return true;
    }
    row[x] = value;
    after.rows[y] = row;
    recount(&after);
    return pushEdit(boardIndex, after, description);
}


bool BoardCatalogModel::setBoardProperty(
    int boardIndex,
    const QString &property,
    const QVariant &value)
{
    if (boardIndex < 0 || boardIndex >= m_boards.size()) {
        setError(QStringLiteral("Board index is outside the catalog"));
        return false;
    }

    const Board &before = m_boards.at(boardIndex);
    Board after = before;
    QString description;
    if (property == QStringLiteral("id")) {
        const QString identifier = value.toString().trimmed().toUpper();
        if (identifier.isEmpty()) {
            setError(QStringLiteral("Board ID cannot be empty"));
            return false;
        }
        for (int index = 0; index < m_boards.size(); ++index) {
            if (index != boardIndex && m_boards.at(index).id == identifier) {
                setError(QStringLiteral("Board ID %1 already exists").arg(identifier));
                return false;
            }
        }
        after.id = identifier;
        description = QStringLiteral("Change board ID");
    } else if (property == QStringLiteral("number")) {
        const int number = value.toInt();
        if (number < 1 || number > 255) {
            setError(QStringLiteral("Board number must be between 1 and 255"));
            return false;
        }
        after.number = number;
        description = QStringLiteral("Change board number");
    } else if (property == QStringLiteral("difficulty")) {
        const QString difficulty = value.toString().toLower();
        if (difficulty != QStringLiteral("beginner")
            && difficulty != QStringLiteral("novice")
            && difficulty != QStringLiteral("expert")) {
            setError(QStringLiteral("Unknown board difficulty"));
            return false;
        }
        after.difficulty = difficulty;
        description = QStringLiteral("Change difficulty");
    } else if (property == QStringLiteral("par_seconds")) {
        const int seconds = value.toInt();
        if (seconds < 1 || seconds > 65535) {
            setError(QStringLiteral("Par time must be between 1 and 65535 seconds"));
            return false;
        }
        after.parSeconds = seconds;
        description = QStringLiteral("Change par time");
    } else if (property == QStringLiteral("base_points")) {
        const int points = value.toInt();
        if (points < 1 || points > 65535) {
            setError(QStringLiteral("Base points must be between 1 and 65535"));
            return false;
        }
        after.basePoints = points;
        description = QStringLiteral("Change base points");
    } else if (property == QStringLiteral("two_player")) {
        after.twoPlayer = value.toBool();
        description = QStringLiteral("Change two-player approval");
    } else {
        setError(QStringLiteral("Unknown editable property: %1").arg(property));
        return false;
    }
    return pushEdit(boardIndex, after, description);
}


bool BoardCatalogModel::setAxis(
    int boardIndex,
    const QString &axis,
    bool enabled)
{
    if (boardIndex < 0 || boardIndex >= m_boards.size()) {
        setError(QStringLiteral("Board index is outside the catalog"));
        return false;
    }
    const QStringList knownAxes = {
        QStringLiteral("horizontal"),
        QStringLiteral("vertical"),
        QStringLiteral("diagonal_down"),
        QStringLiteral("diagonal_up"),
    };
    if (!knownAxes.contains(axis)) {
        setError(QStringLiteral("Unknown movement axis: %1").arg(axis));
        return false;
    }

    const Board &before = m_boards.at(boardIndex);
    Board after = before;
    if (enabled && !after.axes.contains(axis)) {
        after.axes.append(axis);
    } else if (!enabled && after.axes.contains(axis)) {
        if (after.axes.size() == 1) {
            setError(QStringLiteral("A board must keep at least one movement axis"));
            return false;
        }
        after.axes.removeAll(axis);
    } else {
        return true;
    }

    QStringList ordered;
    for (const QString &known : knownAxes) {
        if (after.axes.contains(known)) {
            ordered.append(known);
        }
    }
    after.axes = ordered;
    return pushEdit(boardIndex, after, QStringLiteral("Change movement axes"));
}


bool BoardCatalogModel::rotateBoard(int boardIndex, bool clockwise)
{
    if (boardIndex < 0 || boardIndex >= m_boards.size()) {
        setError(QStringLiteral("Board index is outside the catalog"));
        return false;
    }

    const Board &before = m_boards.at(boardIndex);
    Board after = before;
    after.width = before.height;
    after.height = before.width;
    after.rows = QStringList(after.height, QString(after.width, u' '));

    for (int y = 0; y < before.height; ++y) {
        for (int x = 0; x < before.width; ++x) {
            const int transformedX = clockwise ? before.height - 1 - y : y;
            const int transformedY = clockwise ? x : before.width - 1 - x;
            after.rows[transformedY][transformedX] = before.rows.at(y).at(x);
        }
    }
    remapAxes(&after, true, true);
    recount(&after);
    return pushEdit(
        boardIndex,
        after,
        clockwise ? QStringLiteral("Rotate board clockwise")
                  : QStringLiteral("Rotate board counterclockwise"));
}


bool BoardCatalogModel::mirrorBoard(int boardIndex, bool horizontally)
{
    if (boardIndex < 0 || boardIndex >= m_boards.size()) {
        setError(QStringLiteral("Board index is outside the catalog"));
        return false;
    }

    const Board &before = m_boards.at(boardIndex);
    Board after = before;
    after.rows = QStringList(before.height, QString(before.width, u' '));
    for (int y = 0; y < before.height; ++y) {
        for (int x = 0; x < before.width; ++x) {
            const int transformedX = horizontally ? before.width - 1 - x : x;
            const int transformedY = horizontally ? y : before.height - 1 - y;
            after.rows[transformedY][transformedX] = before.rows.at(y).at(x);
        }
    }
    remapAxes(&after, false, true);
    recount(&after);
    return pushEdit(
        boardIndex,
        after,
        horizontally ? QStringLiteral("Mirror board horizontally")
                     : QStringLiteral("Mirror board vertically"));
}


bool BoardCatalogModel::cropBoard(int boardIndex)
{
    if (boardIndex < 0 || boardIndex >= m_boards.size()) {
        setError(QStringLiteral("Board index is outside the catalog"));
        return false;
    }

    const Board &before = m_boards.at(boardIndex);
    int left = before.width;
    int right = -1;
    int top = before.height;
    int bottom = -1;
    for (int y = 0; y < before.height; ++y) {
        for (int x = 0; x < before.width; ++x) {
            if (before.rows.at(y).at(x) != u' ') {
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
    }
    if (right < left || bottom < top) {
        setError(QStringLiteral("Cannot crop a board with no holes"));
        return false;
    }

    Board after = before;
    after.width = right - left + 1;
    after.height = bottom - top + 1;
    after.rows.clear();
    for (int y = top; y <= bottom; ++y) {
        after.rows.append(before.rows.at(y).sliced(left, after.width));
    }
    recount(&after);
    return pushEdit(boardIndex, after, QStringLiteral("Crop board to content"));
}


bool BoardCatalogModel::padBoard(int boardIndex, int amount)
{
    if (boardIndex < 0 || boardIndex >= m_boards.size()) {
        setError(QStringLiteral("Board index is outside the catalog"));
        return false;
    }
    if (amount < 1) {
        setError(QStringLiteral("Padding amount must be at least one cell"));
        return false;
    }

    const Board &before = m_boards.at(boardIndex);
    const int newWidth = before.width + amount * 2;
    const int newHeight = before.height + amount * 2;
    if (newWidth > 15 || newHeight > 15) {
        setError(QStringLiteral("Padding would exceed the 15 by 15 board limit"));
        return false;
    }

    Board after = before;
    after.width = newWidth;
    after.height = newHeight;
    after.rows = QStringList(newHeight, QString(newWidth, u' '));
    for (int y = 0; y < before.height; ++y) {
        for (int x = 0; x < before.width; ++x) {
            after.rows[y + amount][x + amount] = before.rows.at(y).at(x);
        }
    }
    recount(&after);
    return pushEdit(boardIndex, after, QStringLiteral("Pad board"));
}


bool BoardCatalogModel::resizeBoard(int boardIndex, int width, int height)
{
    if (boardIndex < 0 || boardIndex >= m_boards.size()) {
        setError(QStringLiteral("Board index is outside the catalog"));
        return false;
    }
    if (width < 1 || width > 15 || height < 1 || height > 15) {
        setError(QStringLiteral("Board dimensions must be between 1 and 15"));
        return false;
    }

    const Board &before = m_boards.at(boardIndex);
    Board after = before;
    after.width = width;
    after.height = height;
    after.rows = QStringList(height, QString(width, u' '));

    const int sourceX = std::max(0, (before.width - width) / 2);
    const int sourceY = std::max(0, (before.height - height) / 2);
    const int destinationX = std::max(0, (width - before.width) / 2);
    const int destinationY = std::max(0, (height - before.height) / 2);
    const int copyWidth = std::min(before.width, width);
    const int copyHeight = std::min(before.height, height);
    for (int y = 0; y < copyHeight; ++y) {
        for (int x = 0; x < copyWidth; ++x) {
            after.rows[y + destinationY][x + destinationX]
                = before.rows.at(y + sourceY).at(x + sourceX);
        }
    }
    recount(&after);
    return pushEdit(boardIndex, after, QStringLiteral("Resize board"));
}


bool BoardCatalogModel::shiftBoard(int boardIndex, int dx, int dy)
{
    if (boardIndex < 0 || boardIndex >= m_boards.size()) {
        setError(QStringLiteral("Board index is outside the catalog"));
        return false;
    }
    if (dx == 0 && dy == 0) {
        return true;
    }

    const Board &before = m_boards.at(boardIndex);
    Board after = before;
    after.rows = QStringList(before.height, QString(before.width, u' '));
    for (int y = 0; y < before.height; ++y) {
        for (int x = 0; x < before.width; ++x) {
            const int destinationX = x + dx;
            const int destinationY = y + dy;
            if (destinationX >= 0 && destinationX < before.width
                && destinationY >= 0 && destinationY < before.height) {
                after.rows[destinationY][destinationX] = before.rows.at(y).at(x);
            }
        }
    }
    recount(&after);
    return pushEdit(boardIndex, after, QStringLiteral("Move board content"));
}


QVariantList BoardCatalogModel::legalMoves(int boardIndex) const
{
    if (boardIndex < 0 || boardIndex >= m_boards.size()) {
        return {};
    }
    return legalMovesForBoard(m_boards.at(boardIndex));
}


bool BoardCatalogModel::analyzeBoard(int boardIndex)
{
    if (boardIndex < 0 || boardIndex >= m_boards.size()) {
        setError(QStringLiteral("Board index is outside the catalog"));
        return false;
    }
    if (m_analysisRunning) {
        setError(QStringLiteral("Board analysis is already running"));
        return false;
    }

    const Board snapshot = m_boards.at(boardIndex);
    const quint64 revision = m_revision;
    m_analysisRunning = true;
    m_analysisBoardIndex = boardIndex;
    m_analysisResult = {
        {QStringLiteral("boardId"), snapshot.id},
        {QStringLiteral("status"), QStringLiteral("running")},
    };
    setError({});
    rebuildIssues();
    emit analysisChanged();
    emit analysisRunningChanged();

    m_analysisWatcher.setFuture(QtConcurrent::run(
        [snapshot, boardIndex, revision]() {
            return BoardCatalogModel::analyzeSnapshot(snapshot, boardIndex, revision);
        }));
    return true;
}


void BoardCatalogModel::undo()
{
    m_undoStack.undo();
}


void BoardCatalogModel::redo()
{
    m_undoStack.redo();
}


bool BoardCatalogModel::save()
{
    return saveAs(m_sourcePath);
}


bool BoardCatalogModel::saveAs(const QString &path)
{
    if (path.isEmpty()) {
        setError(QStringLiteral("No catalog path is available for saving"));
        return false;
    }

    QJsonArray boards;
    for (const Board &board : m_boards) {
        QJsonArray axes;
        for (const QString &axis : board.axes) {
            axes.append(axis);
        }
        QJsonArray rows;
        for (const QString &row : board.rows) {
            rows.append(row);
        }
        QJsonObject object;
        object.insert(QStringLiteral("id"), board.id);
        object.insert(QStringLiteral("number"), board.number);
        object.insert(QStringLiteral("difficulty"), board.difficulty);
        object.insert(QStringLiteral("axes"), axes);
        object.insert(QStringLiteral("par_seconds"), board.parSeconds);
        object.insert(QStringLiteral("base_points"), board.basePoints);
        object.insert(QStringLiteral("two_player"), board.twoPlayer);
        object.insert(QStringLiteral("rows"), rows);
        boards.append(object);
    }
    QJsonObject root;
    root.insert(QStringLiteral("format_version"), 1);
    root.insert(QStringLiteral("boards"), boards);

    QSaveFile destination(path);
    if (!destination.open(QIODevice::WriteOnly)) {
        setError(QStringLiteral("Cannot save catalog: %1").arg(destination.errorString()));
        return false;
    }
    const QByteArray encoded = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (destination.write(encoded) != encoded.size() || !destination.commit()) {
        setError(QStringLiteral("Cannot commit catalog: %1").arg(destination.errorString()));
        return false;
    }

    const bool pathChanged = m_sourcePath != path;
    m_sourcePath = path;
    setError({});
    m_undoStack.setClean();
    if (pathChanged) {
        emit sourcePathChanged();
    }
    emit catalogSaved(path);
    return true;
}


void BoardCatalogModel::clearWithError(const QString &path, const QString &message)
{
    beginResetModel();
    m_boards.clear();
    endResetModel();
    m_sourcePath = path;
    m_errorString = message;
    m_valid = false;
    m_undoStack.clear();
    ++m_revision;
    invalidateAnalysis();
    rebuildIssues();
    emit countChanged();
    emit sourcePathChanged();
    emit errorStringChanged();
    emit validChanged();
}


void BoardCatalogModel::applyBoard(int index, const Board &board)
{
    if (index < 0 || index >= m_boards.size()) {
        return;
    }
    m_boards[index] = board;
    ++m_revision;
    invalidateAnalysis();
    rebuildIssues();
    const QModelIndex changed = this->index(index, 0);
    emit dataChanged(changed, changed);
    emit boardChanged(index);
}


bool BoardCatalogModel::pushEdit(
    int index,
    const Board &after,
    const QString &description)
{
    if (index < 0 || index >= m_boards.size() || m_boards.at(index) == after) {
        return index >= 0 && index < m_boards.size();
    }
    setError({});
    m_undoStack.push(new BoardEditCommand(this, index, m_boards.at(index), after, description));
    return true;
}


void BoardCatalogModel::setError(const QString &message)
{
    if (m_errorString == message) {
        return;
    }
    m_errorString = message;
    emit errorStringChanged();
}


void BoardCatalogModel::rebuildIssues()
{
    QVariantList issues;
    int errorCount = 0;
    int warningCount = 0;

    const auto addIssue = [&](const QString &severity,
                              const QString &code,
                              const Board &board,
                              const QString &message,
                              const QString &field) {
        issues.append(QVariantMap{
            {QStringLiteral("severity"), severity},
            {QStringLiteral("code"), code},
            {QStringLiteral("boardId"), board.id},
            {QStringLiteral("message"), message},
            {QStringLiteral("field"), field},
        });
        if (severity == QStringLiteral("error")) {
            ++errorCount;
        } else {
            ++warningCount;
        }
    };

    QHash<QString, int> identifierCounts;
    for (const Board &board : m_boards) {
        ++identifierCounts[board.id];
    }

    const QRegularExpression idPattern(QStringLiteral("^[BNE][0-9]{2}$"));
    const QHash<QString, QChar> expectedPrefixes = {
        {QStringLiteral("beginner"), u'B'},
        {QStringLiteral("novice"), u'N'},
        {QStringLiteral("expert"), u'E'},
    };

    for (const Board &board : m_boards) {
        if (!idPattern.match(board.id).hasMatch()) {
            addIssue(
                QStringLiteral("error"),
                QStringLiteral("id_format"),
                board,
                QStringLiteral("Board ID must use B, N, or E followed by two digits."),
                QStringLiteral("id"));
        } else {
            const QChar expectedPrefix = expectedPrefixes.value(board.difficulty);
            if (!expectedPrefix.isNull() && board.id.front() != expectedPrefix) {
                addIssue(
                    QStringLiteral("error"),
                    QStringLiteral("id_difficulty"),
                    board,
                    QStringLiteral("Board ID prefix does not match its difficulty."),
                    QStringLiteral("id"));
            }
            if (board.id.sliced(1).toInt() != board.number) {
                addIssue(
                    QStringLiteral("error"),
                    QStringLiteral("id_number"),
                    board,
                    QStringLiteral("Board ID number does not match the number field."),
                    QStringLiteral("number"));
            }
        }
        if (identifierCounts.value(board.id) > 1) {
            addIssue(
                QStringLiteral("error"),
                QStringLiteral("duplicate_id"),
                board,
                QStringLiteral("Board ID is duplicated in this catalog."),
                QStringLiteral("id"));
        }
        if (board.parSeconds < 1 || board.parSeconds > 65535) {
            addIssue(
                QStringLiteral("error"),
                QStringLiteral("par_range"),
                board,
                QStringLiteral("Par time must be between 1 and 65535 seconds."),
                QStringLiteral("par_seconds"));
        }
        if (board.basePoints < 1 || board.basePoints > 65535) {
            addIssue(
                QStringLiteral("error"),
                QStringLiteral("points_range"),
                board,
                QStringLiteral("Base points must be between 1 and 65535."),
                QStringLiteral("base_points"));
        }
        if (board.holes == 0 || board.pegs < 2 || board.pegs > board.holes) {
            addIssue(
                QStringLiteral("error"),
                QStringLiteral("peg_counts"),
                board,
                QStringLiteral("A board needs at least two pegs contained by its holes."),
                QStringLiteral("rows"));
        }

        if (legalMovesForBoard(board).isEmpty()) {
            addIssue(
                QStringLiteral("error"),
                QStringLiteral("no_legal_opening"),
                board,
                QStringLiteral("The starting position has no legal opening move."),
                QStringLiteral("rows"));
        }

        const int renderedWidth = board.width * 2 - 1;
        const int renderedHeight = board.height * 2 - 1;
        if (renderedWidth > 32 || renderedHeight > 24) {
            addIssue(
                QStringLiteral("warning"),
                QStringLiteral("ti_screen_bounds"),
                board,
                QStringLiteral("Doubled logical bounds exceed the TI 32x24 screen."),
                QStringLiteral("rows"));
        }
    }

    if (m_analysisBoardIndex >= 0 && m_analysisBoardIndex < m_boards.size()) {
        const QString status = m_analysisResult.value(QStringLiteral("status")).toString();
        const Board &board = m_boards.at(m_analysisBoardIndex);
        if (status == QStringLiteral("unsolved")) {
            addIssue(
                QStringLiteral("error"),
                QStringLiteral("no_one_peg_solution"),
                board,
                QStringLiteral("The shared gameplay core found no one-peg solution."),
                QStringLiteral("rows"));
        } else if (status == QStringLiteral("bounded")) {
            addIssue(
                QStringLiteral("warning"),
                QStringLiteral("solver_state_limit"),
                board,
                QStringLiteral("Solver analysis reached its state limit before proving a result."),
                QStringLiteral("rows"));
        }
    }

    m_issues = issues;
    m_errorCount = errorCount;
    m_warningCount = warningCount;
    emit issuesChanged();
}


void BoardCatalogModel::invalidateAnalysis()
{
    if (m_analysisBoardIndex == -1 && m_analysisResult.isEmpty()) {
        return;
    }
    m_analysisBoardIndex = -1;
    m_analysisResult.clear();
    emit analysisChanged();
}


QVariantList BoardCatalogModel::legalMovesForBoard(const Board &board)
{
    RuntimeSnapshot runtime;
    QString error;
    if (!buildRuntimeSnapshot(
            board.number,
            board.difficulty,
            board.width,
            board.height,
            board.axes,
            board.parSeconds,
            board.basePoints,
            board.twoPlayer,
            board.rows,
            &runtime,
            &error)) {
        return {};
    }

    PBState state;
    pb_state_init(&state, &runtime.board);
    QVariantList result;
    for (const RuntimeMove &move : enumerateMoves(&runtime.board, &state)) {
        result.append(QVariantMap{
            {QStringLiteral("sourceX"), move.sourceX},
            {QStringLiteral("sourceY"), move.sourceY},
            {QStringLiteral("overX"), move.sourceX + move.dx},
            {QStringLiteral("overY"), move.sourceY + move.dy},
            {QStringLiteral("destinationX"), move.sourceX + 2 * move.dx},
            {QStringLiteral("destinationY"), move.sourceY + 2 * move.dy},
        });
    }
    return result;
}


QVariantMap BoardCatalogModel::analyzeSnapshot(
    const Board &board,
    int boardIndex,
    quint64 revision)
{
    QVariantMap result = {
        {QStringLiteral("_revision"), QVariant::fromValue(revision)},
        {QStringLiteral("_boardIndex"), boardIndex},
        {QStringLiteral("boardId"), board.id},
    };

    RuntimeSnapshot runtime;
    QString error;
    if (!buildRuntimeSnapshot(
            board.number,
            board.difficulty,
            board.width,
            board.height,
            board.axes,
            board.parSeconds,
            board.basePoints,
            board.twoPlayer,
            board.rows,
            &runtime,
            &error)) {
        result.insert(QStringLiteral("status"), QStringLiteral("invalid"));
        result.insert(QStringLiteral("complete"), true);
        result.insert(QStringLiteral("solvable"), false);
        result.insert(QStringLiteral("error"), error);
        return result;
    }

    PBState initialState;
    pb_state_init(&initialState, &runtime.board);
    const QList<RuntimeMove> openings = enumerateMoves(&runtime.board, &initialState);

    static constexpr quint64 stateLimit = 500000u;
    quint64 exploredStates = 0u;
    quint64 rejectedStates = 0u;
    quint64 branchingTotal = 0u;
    quint64 branchingSamples = 0u;
    int peakBranching = 0;
    int longestForcedRun = 0;
    bool limitReached = false;
    QSet<QByteArray> rejected;
    QList<RuntimeMove> route;

    std::function<bool(const PBState &, int)> solve;
    solve = [&](const PBState &state, int forcedRun) -> bool {
        if (pb_state_is_solved(&state)) {
            return true;
        }
        if (exploredStates >= stateLimit) {
            limitReached = true;
            return false;
        }

        const QByteArray key(
            reinterpret_cast<const char *>(state.pegs),
            runtime.board.plane_bytes);
        if (rejected.contains(key)) {
            return false;
        }

        ++exploredStates;
        const QList<RuntimeMove> moves = enumerateMoves(&runtime.board, &state);
        const int branching = moves.size();
        peakBranching = std::max(peakBranching, branching);
        branchingTotal += static_cast<quint64>(branching);
        ++branchingSamples;
        const int nextForcedRun = branching == 1 ? forcedRun + 1 : 0;
        longestForcedRun = std::max(longestForcedRun, nextForcedRun);

        for (const RuntimeMove &move : moves) {
            PBState next = state;
            if (pb_apply_move(
                    &runtime.board,
                    &next,
                    move.sourceX,
                    move.sourceY,
                    move.dx,
                    move.dy) != PB_RESULT_OK) {
                continue;
            }
            route.append(move);
            if (solve(next, nextForcedRun)) {
                return true;
            }
            route.removeLast();
            if (limitReached) {
                return false;
            }
        }

        rejected.insert(key);
        ++rejectedStates;
        return false;
    };

    const bool solved = solve(initialState, 0);
    QVariantList solutionRoute;
    if (solved) {
        for (const RuntimeMove &move : route) {
            solutionRoute.append(QVariantMap{
                {QStringLiteral("sourceX"), move.sourceX},
                {QStringLiteral("sourceY"), move.sourceY},
                {QStringLiteral("overX"), move.sourceX + move.dx},
                {QStringLiteral("overY"), move.sourceY + move.dy},
                {QStringLiteral("destinationX"), move.sourceX + 2 * move.dx},
                {QStringLiteral("destinationY"), move.sourceY + 2 * move.dy},
            });
        }
    }

    result.insert(
        QStringLiteral("status"),
        limitReached ? QStringLiteral("bounded")
                     : solved ? QStringLiteral("solved") : QStringLiteral("unsolved"));
    result.insert(QStringLiteral("complete"), !limitReached);
    result.insert(QStringLiteral("solvable"), solved);
    result.insert(QStringLiteral("openingMoves"), openings.size());
    result.insert(QStringLiteral("solutionMoves"), solved ? route.size() : -1);
    result.insert(
        QStringLiteral("exploredStates"),
        QVariant::fromValue(exploredStates));
    result.insert(
        QStringLiteral("rejectedStates"),
        QVariant::fromValue(rejectedStates));
    result.insert(QStringLiteral("peakBranching"), peakBranching);
    result.insert(
        QStringLiteral("averageBranching"),
        branchingSamples == 0u
            ? 0.0
            : static_cast<double>(branchingTotal) / static_cast<double>(branchingSamples));
    result.insert(QStringLiteral("longestForcedRun"), longestForcedRun);
    result.insert(QStringLiteral("stateLimit"), QVariant::fromValue(stateLimit));
    result.insert(QStringLiteral("solutionRoute"), solutionRoute);
    return result;
}


void BoardCatalogModel::remapAxes(
    Board *board,
    bool swapCardinal,
    bool swapDiagonal)
{
    QStringList remapped;
    for (const QString &axis : board->axes) {
        QString transformed = axis;
        if (swapCardinal && axis == QStringLiteral("horizontal")) {
            transformed = QStringLiteral("vertical");
        } else if (swapCardinal && axis == QStringLiteral("vertical")) {
            transformed = QStringLiteral("horizontal");
        } else if (swapDiagonal && axis == QStringLiteral("diagonal_down")) {
            transformed = QStringLiteral("diagonal_up");
        } else if (swapDiagonal && axis == QStringLiteral("diagonal_up")) {
            transformed = QStringLiteral("diagonal_down");
        }
        if (!remapped.contains(transformed)) {
            remapped.append(transformed);
        }
    }

    const QStringList canonicalOrder = {
        QStringLiteral("horizontal"),
        QStringLiteral("vertical"),
        QStringLiteral("diagonal_down"),
        QStringLiteral("diagonal_up"),
    };
    board->axes.clear();
    for (const QString &axis : canonicalOrder) {
        if (remapped.contains(axis)) {
            board->axes.append(axis);
        }
    }
}


void BoardCatalogModel::recount(Board *board)
{
    board->holes = 0;
    board->pegs = 0;
    for (const QString &row : board->rows) {
        for (const QChar cell : row) {
            if (cell != u' ') {
                ++board->holes;
            }
            if (cell == u'O') {
                ++board->pegs;
            }
        }
    }
}


QVariantMap BoardCatalogModel::toVariantMap(const Board &board)
{
    return {
        {QStringLiteral("id"), board.id},
        {QStringLiteral("number"), board.number},
        {QStringLiteral("difficulty"), board.difficulty},
        {QStringLiteral("width"), board.width},
        {QStringLiteral("height"), board.height},
        {QStringLiteral("axes"), board.axes},
        {QStringLiteral("parSeconds"), board.parSeconds},
        {QStringLiteral("basePoints"), board.basePoints},
        {QStringLiteral("twoPlayer"), board.twoPlayer},
        {QStringLiteral("rows"), board.rows},
        {QStringLiteral("holes"), board.holes},
        {QStringLiteral("pegs"), board.pegs},
    };
}
