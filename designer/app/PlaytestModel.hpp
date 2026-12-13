#pragma once

#include "pegboards/runtime/pegboards_runtime.h"

#include <array>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariantList>


class BoardCatalogModel;


class PlaytestModel final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY stateChanged)
    Q_PROPERTY(QString boardId READ boardId NOTIFY stateChanged)
    Q_PROPERTY(int width READ width NOTIFY stateChanged)
    Q_PROPERTY(int height READ height NOTIFY stateChanged)
    Q_PROPERTY(QStringList rows READ rows NOTIFY stateChanged)
    Q_PROPERTY(int playerCount READ playerCount NOTIFY stateChanged)
    Q_PROPERTY(int currentPlayer READ currentPlayer NOTIFY stateChanged)
    Q_PROPERTY(int pegCount READ pegCount NOTIFY stateChanged)
    Q_PROPERTY(int initialPegCount READ initialPegCount NOTIFY stateChanged)
    Q_PROPERTY(int moveCount READ moveCount NOTIFY stateChanged)
    Q_PROPERTY(int playerOnePegCount READ playerOnePegCount NOTIFY stateChanged)
    Q_PROPERTY(int playerTwoPegCount READ playerTwoPegCount NOTIFY stateChanged)
    Q_PROPERTY(int playerOneMoveCount READ playerOneMoveCount NOTIFY stateChanged)
    Q_PROPERTY(int playerTwoMoveCount READ playerTwoMoveCount NOTIFY stateChanged)
    Q_PROPERTY(QString playerOneStatus READ playerOneStatus NOTIFY stateChanged)
    Q_PROPERTY(QString playerTwoStatus READ playerTwoStatus NOTIFY stateChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY clockChanged)
    Q_PROPERTY(int elapsedSeconds READ elapsedSeconds NOTIFY clockChanged)
    Q_PROPERTY(int playerOneElapsedSeconds READ playerOneElapsedSeconds NOTIFY clockChanged)
    Q_PROPERTY(int playerTwoElapsedSeconds READ playerTwoElapsedSeconds NOTIFY clockChanged)
    Q_PROPERTY(qulonglong score READ score NOTIFY clockChanged)
    Q_PROPERTY(qulonglong playerOneScore READ playerOneScore NOTIFY clockChanged)
    Q_PROPERTY(qulonglong playerTwoScore READ playerTwoScore NOTIFY clockChanged)
    Q_PROPERTY(int selectedX READ selectedX NOTIFY stateChanged)
    Q_PROPERTY(int selectedY READ selectedY NOTIFY stateChanged)
    Q_PROPERTY(QVariantList legalMoves READ legalMoves NOTIFY stateChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)

public:
    explicit PlaytestModel(BoardCatalogModel *catalog, QObject *parent = nullptr);

    bool active() const;
    QString boardId() const;
    int width() const;
    int height() const;
    QStringList rows() const;
    int playerCount() const;
    int currentPlayer() const;
    int pegCount() const;
    int initialPegCount() const;
    int moveCount() const;
    int playerOnePegCount() const;
    int playerTwoPegCount() const;
    int playerOneMoveCount() const;
    int playerTwoMoveCount() const;
    QString playerOneStatus() const;
    QString playerTwoStatus() const;
    QString status() const;
    bool paused() const;
    int elapsedSeconds() const;
    int playerOneElapsedSeconds() const;
    int playerTwoElapsedSeconds() const;
    qulonglong score() const;
    qulonglong playerOneScore() const;
    qulonglong playerTwoScore() const;
    int selectedX() const;
    int selectedY() const;
    QVariantList legalMoves() const;
    QString errorString() const;

    Q_INVOKABLE bool startBoard(int boardIndex, int players);
    Q_INVOKABLE void reset();
    Q_INVOKABLE bool selectCell(int x, int y);
    Q_INVOKABLE bool applyMove(int sourceX, int sourceY, int dx, int dy);
    Q_INVOKABLE bool selectHint();
    Q_INVOKABLE void cancelSelection();
    Q_INVOKABLE void togglePaused();
    Q_INVOKABLE void pause();

    void advanceTicks(unsigned int ticks);

signals:
    void stateChanged();
    void clockChanged();
    void errorStringChanged();

private:
    struct Move {
        int sourceX;
        int sourceY;
        int dx;
        int dy;
    };

    QList<Move> enumerateMoves(const PBState &state) const;
    QString stateStatus(const PBState &state) const;
    int elapsedSecondsForPlayer(int playerIndex) const;
    qulonglong scoreForPlayer(int playerIndex) const;
    void rebuildPresentation();
    void updateTimer();
    void setError(const QString &message);

    BoardCatalogModel *m_catalog;
    int m_boardIndex = -1;
    QString m_boardId;
    PBBoard m_board = {};
    std::array<unsigned char, PB_MAX_PLANE_BYTES> m_holes = {};
    std::array<unsigned char, PB_MAX_PLANE_BYTES> m_initialPegs = {};
    std::array<PBState, 2> m_states = {};
    std::array<int, 2> m_moveCounts = {0, 0};
    std::array<unsigned long, 2> m_elapsedTicks = {0ul, 0ul};
    QTimer m_clock;
    int m_playerCount = 1;
    int m_currentPlayer = 0;
    bool m_paused = false;
    int m_selectedX = -1;
    int m_selectedY = -1;
    QStringList m_rows;
    QVariantList m_legalMoves;
    QString m_status;
    QString m_errorString;
};
