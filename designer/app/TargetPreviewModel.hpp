#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>


class BoardCatalogModel;
class TargetProfileModel;


class TargetPreviewModel final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged)

public:
    explicit TargetPreviewModel(
        BoardCatalogModel *catalog,
        TargetProfileModel *profiles,
        const QString &targetRoot,
        QObject *parent = nullptr);

    QString errorString() const;

    Q_INVOKABLE QVariantMap renderBoard(
        int boardIndex,
        int profileIndex,
        bool twoPlayer);

signals:
    void errorStringChanged();

private:
    void setError(const QString &message);

    BoardCatalogModel *m_catalog;
    TargetProfileModel *m_profiles;
    QString m_targetRoot;
    QString m_errorString;
};
