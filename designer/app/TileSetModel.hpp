#pragma once

#include <QObject>
#include <QHash>
#include <QVariantList>
#include <QVariantMap>


class TileSetModel final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
    Q_PROPERTY(QString errorString READ errorString NOTIFY changed)
    Q_PROPERTY(QString sourcePath READ sourcePath NOTIFY changed)
    Q_PROPERTY(QString tileSetId READ tileSetId NOTIFY changed)
    Q_PROPERTY(QString displayName READ displayName NOTIFY changed)
    Q_PROPERTY(QVariantList sources READ sources NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(QVariantList tiles READ tiles NOTIFY changed)

public:
    explicit TileSetModel(QObject *parent = nullptr);

    bool valid() const;
    QString errorString() const;
    QString sourcePath() const;
    QString tileSetId() const;
    QString displayName() const;
    QVariantList sources() const;
    int count() const;
    QVariantList tiles() const;

    Q_INVOKABLE bool load(const QString &path);
    Q_INVOKABLE QVariantMap sourceAt(int index) const;
    Q_INVOKABLE QVariantMap sourceById(const QString &id) const;
    Q_INVOKABLE QVariantList tilesForSource(const QString &sourceId) const;
    Q_INVOKABLE QVariantMap tileAt(int index) const;
    Q_INVOKABLE QVariantMap tileById(const QString &id) const;

signals:
    void changed();

private:
    void clear(const QString &path, const QString &error);

    bool m_valid = false;
    QString m_errorString;
    QString m_sourcePath;
    QString m_tileSetId;
    QString m_displayName;
    QVariantList m_sources;
    QVariantList m_tiles;
    QHash<QString, QVariantMap> m_tilesById;
};
