#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVariantMap>


class TargetProfileModel final : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool valid READ valid NOTIFY validChanged)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)

public:
    enum Role {
        ProfileIdRole = Qt::UserRole + 1,
        TargetIdRole,
        ModeIdRole,
        DisplayNameRole,
        StatusRole,
        CellWidthRole,
        CellHeightRole,
        ScreenColumnsRole,
        ScreenRowsRole,
        AssetFormatsRole,
        CompilerStrategyRole,
    };

    explicit TargetProfileModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int count() const;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool valid() const;
    QString errorString() const;

    bool loadFromRoot(const QString &rootPath);
    Q_INVOKABLE QVariantMap profileAt(int index) const;
    Q_INVOKABLE QVariantMap fitReport(
        int profileIndex,
        int logicalWidth,
        int logicalHeight,
        bool twoPlayer) const;

signals:
    void countChanged();
    void validChanged();
    void errorStringChanged();

private:
    struct Placement {
        QString name;
        QRect reserved;
        QRect boardArea;
    };

    struct Profile {
        QString profileId;
        QString targetId;
        QString modeId;
        QString displayName;
        QString status;
        int cellWidth = 0;
        int cellHeight = 0;
        int screenColumns = 0;
        int screenRows = 0;
        int spacingX = 0;
        int spacingY = 0;
        int boardMargin = 0;
        QList<Placement> onePlayerLayouts;
        QList<Placement> twoPlayerLayouts;
        QVariantMap capacityLimits;
        QStringList assetFormats;
        QString compilerStrategy;
        QString sourcePath;
    };

    void clearWithError(const QString &message);
    static QVariantMap toVariantMap(const Profile &profile);

    QList<Profile> m_profiles;
    bool m_valid = false;
    QString m_errorString;
};
