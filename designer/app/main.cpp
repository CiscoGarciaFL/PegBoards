#include "BoardCatalogModel.hpp"
#include "PlaytestModel.hpp"
#include "TargetProfileModel.hpp"
#include "TargetPreviewModel.hpp"
#include "TileSetModel.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>


int main(int argc, char *argv[])
{
    QGuiApplication application(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("Peg Boards Designer"));
    QGuiApplication::setOrganizationName(QStringLiteral("Back Trek Technologies"));
    QQuickStyle::setStyle(QStringLiteral("Fusion"));

    const QString catalogPath = application.arguments().size() > 1
        ? application.arguments().at(1)
        : QString::fromUtf8(PEGBOARDS_DEFAULT_CATALOG_PATH);
    BoardCatalogModel boardCatalog;
    boardCatalog.load(catalogPath);
    PlaytestModel playtest(&boardCatalog);
    TargetProfileModel targetProfiles;
    targetProfiles.loadFromRoot(QString::fromUtf8(PEGBOARDS_DISPLAY_PROFILE_ROOT));
    TargetPreviewModel targetPreview(
        &boardCatalog,
        &targetProfiles,
        QString::fromUtf8(PEGBOARDS_DISPLAY_PROFILE_ROOT));
    TileSetModel tileSet;
    tileSet.load(QString::fromUtf8(PEGBOARDS_DEFAULT_TILESET_PATH));

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(
        QStringLiteral("boardCatalog"),
        &boardCatalog);
    engine.rootContext()->setContextProperty(
        QStringLiteral("targetProfiles"),
        &targetProfiles);
    engine.rootContext()->setContextProperty(
        QStringLiteral("playtest"),
        &playtest);
    engine.rootContext()->setContextProperty(
        QStringLiteral("targetPreview"),
        &targetPreview);
    engine.rootContext()->setContextProperty(
        QStringLiteral("tileSet"),
        &tileSet);
    engine.loadFromModule(QStringLiteral("PegBoards.Designer"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    return application.exec();
}
