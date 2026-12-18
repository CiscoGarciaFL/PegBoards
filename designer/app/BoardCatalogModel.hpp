#pragma once

#include <QAbstractListModel>
#include <QFutureWatcher>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUndoStack>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>


class BoardEditCommand;
class CatalogEditCommand;


class BoardCatalogModel final : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(QString sourcePath READ sourcePath NOTIFY sourcePathChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)
    Q_PROPERTY(bool valid READ valid NOTIFY validChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY canUndoChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY canRedoChanged)
    Q_PROPERTY(QString undoText READ undoText NOTIFY undoTextChanged)
    Q_PROPERTY(QString redoText READ redoText NOTIFY redoTextChanged)
    Q_PROPERTY(QVariantList issues READ issues NOTIFY issuesChanged)
    Q_PROPERTY(int issueCount READ issueCount NOTIFY issuesChanged)
    Q_PROPERTY(int errorCount READ errorCount NOTIFY issuesChanged)
    Q_PROPERTY(int warningCount READ warningCount NOTIFY issuesChanged)
    Q_PROPERTY(bool analysisRunning READ analysisRunning NOTIFY analysisRunningChanged)
    Q_PROPERTY(int analysisBoardIndex READ analysisBoardIndex NOTIFY analysisChanged)
    Q_PROPERTY(QVariantMap analysisResult READ analysisResult NOTIFY analysisChanged)
    Q_PROPERTY(QStringList usedSurfaceTileIds READ usedSurfaceTileIds NOTIFY usedSurfaceTileIdsChanged)
    Q_PROPERTY(QVariantList boardSummaries READ boardSummaries NOTIFY boardSummariesChanged)
    Q_PROPERTY(int projectWidth READ projectWidth NOTIFY projectGridChanged)
    Q_PROPERTY(int projectHeight READ projectHeight NOTIFY projectGridChanged)

public:
    enum Role {
        BoardIdRole = Qt::UserRole + 1,
        NumberRole,
        DescriptionRole,
        BackgroundIdRole,
        SurfaceIdRole,
        TileSetIdRole,
        SurfaceTilesRole,
        DifficultyRole,
        WidthRole,
        HeightRole,
        AxesRole,
        ParSecondsRole,
        BasePointsRole,
        TwoPlayerRole,
        RowsRole,
        HolesRole,
        PegsRole,
    };

    explicit BoardCatalogModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int count() const;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString sourcePath() const;
    QString errorString() const;
    bool valid() const;
    bool dirty() const;
    bool canUndo() const;
    bool canRedo() const;
    QString undoText() const;
    QString redoText() const;
    QVariantList issues() const;
    int issueCount() const;
    int errorCount() const;
    int warningCount() const;
    bool analysisRunning() const;
    int analysisBoardIndex() const;
    QVariantMap analysisResult() const;
    QStringList usedSurfaceTileIds() const;
    QVariantList boardSummaries() const;
    int projectWidth() const;
    int projectHeight() const;

    Q_INVOKABLE bool load(const QString &path);
    Q_INVOKABLE QVariantMap boardAt(int index) const;
    Q_INVOKABLE bool setCell(int boardIndex, int x, int y, const QString &state);
    Q_INVOKABLE bool setProjectCell(
        int boardIndex,
        int projectX,
        int projectY,
        const QString &state);
    Q_INVOKABLE bool setSurfaceTile(
        int boardIndex,
        int x,
        int y,
        const QString &tileSetId,
        const QString &tileId);
    Q_INVOKABLE bool setSurfaceTiles(
        int boardIndex,
        const QString &tileSetId,
        const QVariantList &placements);
    Q_INVOKABLE bool clearSurfaceTiles(int boardIndex);
    Q_INVOKABLE void beginSurfacePaintStroke();
    Q_INVOKABLE void endSurfacePaintStroke();
    Q_INVOKABLE int duplicateBoardNumber(int boardIndex);
    Q_INVOKABLE bool removeBoardNumber(int boardIndex);
    Q_INVOKABLE bool setBoardProperty(
        int boardIndex,
        const QString &property,
        const QVariant &value);
    Q_INVOKABLE bool setAxis(
        int boardIndex,
        const QString &axis,
        bool enabled);
    Q_INVOKABLE bool rotateBoard(int boardIndex, bool clockwise);
    Q_INVOKABLE bool mirrorBoard(int boardIndex, bool horizontally);
    Q_INVOKABLE bool cropBoard(int boardIndex);
    Q_INVOKABLE bool padBoard(int boardIndex, int amount);
    Q_INVOKABLE bool resizeBoard(int boardIndex, int width, int height);
    Q_INVOKABLE bool shiftBoard(int boardIndex, int dx, int dy);
    Q_INVOKABLE QVariantList legalMoves(int boardIndex) const;
    Q_INVOKABLE bool analyzeBoard(int boardIndex);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE bool save();
    Q_INVOKABLE bool saveAs(const QString &path);

signals:
    void countChanged();
    void sourcePathChanged();
    void errorStringChanged();
    void validChanged();
    void dirtyChanged();
    void canUndoChanged();
    void canRedoChanged();
    void undoTextChanged();
    void redoTextChanged();
    void boardChanged(int index);
    void catalogSaved(const QString &path);
    void issuesChanged();
    void analysisRunningChanged();
    void analysisChanged();
    void usedSurfaceTileIdsChanged();
    void boardSummariesChanged();
    void catalogStructureChanged();
    void projectGridChanged();

private:
    struct Board {
        QString id;
        int number = 0;
        QString description;
        QString backgroundId;
        QString surfaceId;
        QString tileSetId;
        QStringList surfaceTiles;
        QString difficulty;
        int width = 0;
        int height = 0;
        int originX = 0;
        int originY = 0;
        QStringList axes;
        int parSeconds = 0;
        int basePoints = 0;
        bool twoPlayer = false;
        QStringList rows;
        int holes = 0;
        int pegs = 0;

        bool operator==(const Board &other) const = default;
    };

    friend class BoardEditCommand;
    friend class CatalogEditCommand;

    void clearWithError(const QString &path, const QString &message);
    void applyBoard(int index, const Board &board);
    void applyCatalog(const QList<Board> &boards);
    bool pushEdit(int index, const Board &after, const QString &description);
    void setError(const QString &message);
    void rebuildIssues();
    void invalidateAnalysis();
    static QVariantList legalMovesForBoard(const Board &board);
    static QVariantMap analyzeSnapshot(
        const Board &board,
        int boardIndex,
        quint64 revision);
    static void remapAxes(Board *board, bool swapCardinal, bool swapDiagonal);
    static void recount(Board *board);
    static QVariantMap toVariantMap(const Board &board);

    QList<Board> m_boards;
    int m_projectWidth = 32;
    int m_projectHeight = 18;
    QString m_sourcePath;
    QString m_errorString;
    bool m_valid = false;
    QUndoStack m_undoStack;
    QVariantList m_issues;
    int m_errorCount = 0;
    int m_warningCount = 0;
    QFutureWatcher<QVariantMap> m_analysisWatcher;
    QVariantMap m_analysisResult;
    int m_analysisBoardIndex = -1;
    bool m_analysisRunning = false;
    bool m_surfacePaintStrokeActive = false;
    quint64 m_revision = 0;
};
