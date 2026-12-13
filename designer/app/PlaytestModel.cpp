#include "PlaytestModel.hpp"

#include "BoardCatalogModel.hpp"

#include <QVariantMap>


namespace {

void setBit(
    std::array<unsigned char, PB_MAX_PLANE_BYTES> *plane,
    int index)
{
    (*plane)[static_cast<std::size_t>(index / 8)]
        |= static_cast<unsigned char>(0x80u >> (index & 7));
}

} // namespace


PlaytestModel::PlaytestModel(BoardCatalogModel *catalog, QObject *parent)
    : QObject(parent)
    , m_catalog(catalog)
{
    m_clock.setInterval(100);
    m_clock.setTimerType(Qt::PreciseTimer);
    connect(&m_clock, &QTimer::timeout, this, [this]() {
        advanceTicks(1u);
    });
}


bool PlaytestModel::active() const
{
    return m_boardIndex >= 0;
}


QString PlaytestModel::boardId() const
{
    return m_boardId;
}


int PlaytestModel::width() const
{
    return m_board.width;
}


int PlaytestModel::height() const
{
    return m_board.height;
}


QStringList PlaytestModel::rows() const
{
    return m_rows;
}


int PlaytestModel::playerCount() const
{
    return m_playerCount;
}


int PlaytestModel::currentPlayer() const
{
    return m_currentPlayer + 1;
}


int PlaytestModel::pegCount() const
{
    return m_states[static_cast<std::size_t>(m_currentPlayer)].peg_count;
}


int PlaytestModel::initialPegCount() const
{
    return m_board.initial_peg_count;
}


int PlaytestModel::moveCount() const
{
    return m_moveCounts[static_cast<std::size_t>(m_currentPlayer)];
}


int PlaytestModel::playerOnePegCount() const
{
    return m_states[0].peg_count;
}


int PlaytestModel::playerTwoPegCount() const
{
    return m_states[1].peg_count;
}


int PlaytestModel::playerOneMoveCount() const
{
    return m_moveCounts[0];
}


int PlaytestModel::playerTwoMoveCount() const
{
    return m_moveCounts[1];
}


QString PlaytestModel::playerOneStatus() const
{
    return active() ? stateStatus(m_states[0]) : QString();
}


QString PlaytestModel::playerTwoStatus() const
{
    return active() && m_playerCount == 2 ? stateStatus(m_states[1]) : QString();
}


QString PlaytestModel::status() const
{
    return m_status;
}


bool PlaytestModel::paused() const
{
    return m_paused;
}


int PlaytestModel::elapsedSeconds() const
{
    return elapsedSecondsForPlayer(m_currentPlayer);
}


int PlaytestModel::playerOneElapsedSeconds() const
{
    return elapsedSecondsForPlayer(0);
}


int PlaytestModel::playerTwoElapsedSeconds() const
{
    return elapsedSecondsForPlayer(1);
}


qulonglong PlaytestModel::score() const
{
    return scoreForPlayer(m_currentPlayer);
}


qulonglong PlaytestModel::playerOneScore() const
{
    return scoreForPlayer(0);
}


qulonglong PlaytestModel::playerTwoScore() const
{
    return scoreForPlayer(1);
}


int PlaytestModel::selectedX() const
{
    return m_selectedX;
}


int PlaytestModel::selectedY() const
{
    return m_selectedY;
}


QVariantList PlaytestModel::legalMoves() const
{
    return m_legalMoves;
}


QString PlaytestModel::errorString() const
{
    return m_errorString;
}


bool PlaytestModel::startBoard(int boardIndex, int players)
{
    if (m_catalog == nullptr || players < 1 || players > 2) {
        setError(QStringLiteral("Playtest requires one or two players"));
        return false;
    }
    const QVariantMap board = m_catalog->boardAt(boardIndex);
    if (board.isEmpty()) {
        setError(QStringLiteral("Board index is outside the catalog"));
        return false;
    }
    if (players == 2 && !board.value(QStringLiteral("twoPlayer")).toBool()) {
        setError(QStringLiteral("This board is not approved for two-player play"));
        return false;
    }

    const int boardWidth = board.value(QStringLiteral("width")).toInt();
    const int boardHeight = board.value(QStringLiteral("height")).toInt();
    const QStringList sourceRows = board.value(QStringLiteral("rows")).toStringList();
    const QStringList axes = board.value(QStringLiteral("axes")).toStringList();
    if (boardWidth < 1 || boardWidth > static_cast<int>(PB_MAX_WIDTH)
        || boardHeight < 1 || boardHeight > static_cast<int>(PB_MAX_HEIGHT)
        || sourceRows.size() != boardHeight) {
        setError(QStringLiteral("Board geometry cannot be playtested"));
        return false;
    }

    m_holes.fill(0u);
    m_initialPegs.fill(0u);
    int holeCount = 0;
    int pegCount = 0;
    for (int y = 0; y < boardHeight; ++y) {
        if (sourceRows.at(y).size() != boardWidth) {
            setError(QStringLiteral("Board rows are not rectangular"));
            return false;
        }
        for (int x = 0; x < boardWidth; ++x) {
            const QChar cell = sourceRows.at(y).at(x);
            const int index = y * boardWidth + x;
            if (cell != u' ') {
                setBit(&m_holes, index);
                ++holeCount;
            }
            if (cell == u'O') {
                setBit(&m_initialPegs, index);
                ++pegCount;
            }
        }
    }
    if (holeCount == 0 || pegCount < 2 || pegCount > holeCount) {
        setError(QStringLiteral("Board needs holes and at least two pegs for playtest"));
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
        setError(QStringLiteral("Board needs a movement axis for playtest"));
        return false;
    }

    m_board = {};
    m_board.number = static_cast<unsigned char>(board.value(QStringLiteral("number")).toInt());
    m_board.width = static_cast<unsigned char>(boardWidth);
    m_board.height = static_cast<unsigned char>(boardHeight);
    m_board.direction_mask = directionMask;
    m_board.flags = board.value(QStringLiteral("twoPlayer")).toBool()
        ? PB_FLAG_TWO_PLAYER : 0u;
    m_board.hole_count = static_cast<unsigned char>(holeCount);
    m_board.initial_peg_count = static_cast<unsigned char>(pegCount);
    m_board.par_seconds
        = static_cast<unsigned short>(board.value(QStringLiteral("parSeconds")).toInt());
    m_board.base_points
        = static_cast<unsigned short>(board.value(QStringLiteral("basePoints")).toInt());
    m_board.cell_count = static_cast<unsigned short>(boardWidth * boardHeight);
    m_board.plane_bytes = static_cast<unsigned char>((boardWidth * boardHeight + 7) / 8);
    m_board.hole_plane = m_holes.data();
    m_board.initial_peg_plane = m_initialPegs.data();

    m_boardIndex = boardIndex;
    m_boardId = board.value(QStringLiteral("id")).toString();
    m_playerCount = players;
    m_currentPlayer = 0;
    m_moveCounts = {0, 0};
    m_elapsedTicks = {0ul, 0ul};
    m_paused = false;
    pb_state_init(&m_states[0], &m_board);
    pb_state_init(&m_states[1], &m_board);
    m_selectedX = -1;
    m_selectedY = -1;
    setError({});
    rebuildPresentation();
    return true;
}


void PlaytestModel::reset()
{
    if (!active()) {
        return;
    }
    pb_state_init(&m_states[0], &m_board);
    pb_state_init(&m_states[1], &m_board);
    m_moveCounts = {0, 0};
    m_elapsedTicks = {0ul, 0ul};
    m_currentPlayer = 0;
    m_paused = false;
    m_selectedX = -1;
    m_selectedY = -1;
    setError({});
    rebuildPresentation();
}


bool PlaytestModel::selectCell(int x, int y)
{
    if (m_paused) {
        setError(QStringLiteral("Resume the playtest before making a move"));
        return false;
    }
    if (!active() || m_status == QStringLiteral("solved")
        || m_status == QStringLiteral("stuck")
        || m_status == QStringLiteral("round_complete")) {
        setError(QStringLiteral("Start or reset a playable board first"));
        return false;
    }
    const PBState &state = m_states[static_cast<std::size_t>(m_currentPlayer)];
    const QList<Move> moves = enumerateMoves(state);
    const auto canSelectSource = [&](int sourceX, int sourceY) {
        for (const Move &move : moves) {
            if (move.sourceX == sourceX && move.sourceY == sourceY) {
                return true;
            }
        }
        return false;
    };

    if (m_selectedX < 0) {
        if (!canSelectSource(x, y)) {
            setError(QStringLiteral("Choose a peg that has a legal jump"));
            return false;
        }
        m_selectedX = x;
        m_selectedY = y;
        setError({});
        emit stateChanged();
        return true;
    }
    if (x == m_selectedX && y == m_selectedY) {
        cancelSelection();
        return true;
    }

    const int deltaX = x - m_selectedX;
    const int deltaY = y - m_selectedY;
    if (deltaX % 2 == 0 && deltaY % 2 == 0) {
        const int dx = deltaX / 2;
        const int dy = deltaY / 2;
        if (applyMove(m_selectedX, m_selectedY, dx, dy)) {
            return true;
        }
    }
    if (canSelectSource(x, y)) {
        m_selectedX = x;
        m_selectedY = y;
        setError({});
        emit stateChanged();
        return true;
    }
    setError(QStringLiteral("That destination is not a legal jump"));
    return false;
}


bool PlaytestModel::applyMove(int sourceX, int sourceY, int dx, int dy)
{
    if (m_paused) {
        setError(QStringLiteral("Resume the playtest before making a move"));
        return false;
    }
    if (!active() || m_status == QStringLiteral("round_complete")) {
        setError(QStringLiteral("No active playtest move is available"));
        return false;
    }
    PBState &state = m_states[static_cast<std::size_t>(m_currentPlayer)];
    if (pb_apply_move(&m_board, &state, sourceX, sourceY, dx, dy)
        != PB_RESULT_OK) {
        setError(QStringLiteral("The shared gameplay core rejected that jump"));
        return false;
    }

    ++m_moveCounts[static_cast<std::size_t>(m_currentPlayer)];
    m_selectedX = -1;
    m_selectedY = -1;
    setError({});

    if (m_playerCount == 2) {
        const int otherPlayer = 1 - m_currentPlayer;
        if (stateStatus(m_states[static_cast<std::size_t>(otherPlayer)])
            == QStringLiteral("playing")) {
            m_currentPlayer = otherPlayer;
        }
    }
    rebuildPresentation();
    return true;
}


bool PlaytestModel::selectHint()
{
    if (m_paused) {
        setError(QStringLiteral("Resume the playtest before selecting a hint"));
        return false;
    }
    if (m_legalMoves.isEmpty()) {
        setError(QStringLiteral("No legal move is available"));
        return false;
    }
    const QVariantMap move = m_legalMoves.first().toMap();
    m_selectedX = move.value(QStringLiteral("sourceX")).toInt();
    m_selectedY = move.value(QStringLiteral("sourceY")).toInt();
    setError({});
    emit stateChanged();
    return true;
}


void PlaytestModel::cancelSelection()
{
    m_selectedX = -1;
    m_selectedY = -1;
    setError({});
    emit stateChanged();
}


void PlaytestModel::togglePaused()
{
    if (!active() || m_status != QStringLiteral("playing")) {
        return;
    }
    m_paused = !m_paused;
    updateTimer();
    emit clockChanged();
}


void PlaytestModel::pause()
{
    if (!active() || m_paused || m_status != QStringLiteral("playing")) {
        return;
    }
    m_paused = true;
    updateTimer();
    emit clockChanged();
}


void PlaytestModel::advanceTicks(unsigned int ticks)
{
    if (ticks == 0u || !active() || m_paused
        || m_status != QStringLiteral("playing")) {
        return;
    }
    m_elapsedTicks[static_cast<std::size_t>(m_currentPlayer)] += ticks;
    emit clockChanged();
}


QList<PlaytestModel::Move> PlaytestModel::enumerateMoves(const PBState &state) const
{
    static constexpr int directions[8][2] = {
        {-1, -1}, {0, -1}, {1, -1},
        {-1, 0},            {1, 0},
        {-1, 1},  {0, 1},  {1, 1},
    };
    QList<Move> moves;
    for (int y = 0; y < static_cast<int>(m_board.height); ++y) {
        for (int x = 0; x < static_cast<int>(m_board.width); ++x) {
            for (const auto &direction : directions) {
                if (pb_move_is_legal(
                        &m_board,
                        &state,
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


QString PlaytestModel::stateStatus(const PBState &state) const
{
    if (pb_state_is_solved(&state)) {
        return QStringLiteral("solved");
    }
    if (pb_state_is_stuck(&m_board, &state)) {
        return QStringLiteral("stuck");
    }
    return QStringLiteral("playing");
}


int PlaytestModel::elapsedSecondsForPlayer(int playerIndex) const
{
    static constexpr unsigned long ticksPerSecond = 10ul;
    const unsigned long ticks
        = m_elapsedTicks[static_cast<std::size_t>(playerIndex)];
    return static_cast<int>(
        ticks / ticksPerSecond + (ticks % ticksPerSecond != 0ul ? 1ul : 0ul));
}


qulonglong PlaytestModel::scoreForPlayer(int playerIndex) const
{
    if (!active() || playerIndex < 0 || playerIndex >= m_playerCount
        || stateStatus(m_states[static_cast<std::size_t>(playerIndex)])
            == QStringLiteral("stuck")) {
        return 0u;
    }
    return static_cast<qulonglong>(pb_calculate_score(
        &m_board,
        static_cast<unsigned long>(elapsedSecondsForPlayer(playerIndex))));
}


void PlaytestModel::rebuildPresentation()
{
    const PBState &state = m_states[static_cast<std::size_t>(m_currentPlayer)];
    m_rows.clear();
    for (int y = 0; y < static_cast<int>(m_board.height); ++y) {
        QString row(m_board.width, u' ');
        for (int x = 0; x < static_cast<int>(m_board.width); ++x) {
            if (pb_board_has_hole(&m_board, x, y)) {
                row[x] = pb_state_has_peg(&m_board, &state, x, y) ? u'O' : u'.';
            }
        }
        m_rows.append(row);
    }

    m_legalMoves.clear();
    for (const Move &move : enumerateMoves(state)) {
        m_legalMoves.append(QVariantMap{
            {QStringLiteral("sourceX"), move.sourceX},
            {QStringLiteral("sourceY"), move.sourceY},
            {QStringLiteral("overX"), move.sourceX + move.dx},
            {QStringLiteral("overY"), move.sourceY + move.dy},
            {QStringLiteral("destinationX"), move.sourceX + 2 * move.dx},
            {QStringLiteral("destinationY"), move.sourceY + 2 * move.dy},
        });
    }

    const QString currentStatus = stateStatus(state);
    if (m_playerCount == 1) {
        m_status = currentStatus;
    } else {
        const QString firstStatus = stateStatus(m_states[0]);
        const QString secondStatus = stateStatus(m_states[1]);
        m_status = firstStatus != QStringLiteral("playing")
                && secondStatus != QStringLiteral("playing")
            ? QStringLiteral("round_complete")
            : QStringLiteral("playing");
    }
    updateTimer();
    emit stateChanged();
    emit clockChanged();
}


void PlaytestModel::updateTimer()
{
    const bool shouldRun = active() && !m_paused
        && m_status == QStringLiteral("playing");
    if (shouldRun && !m_clock.isActive()) {
        m_clock.start();
    } else if (!shouldRun && m_clock.isActive()) {
        m_clock.stop();
    }
}


void PlaytestModel::setError(const QString &message)
{
    if (m_errorString == message) {
        return;
    }
    m_errorString = message;
    emit errorStringChanged();
}
