pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

ApplicationWindow {
    id: window
    width: 1280
    height: 800
    minimumWidth: 980
    minimumHeight: 640
    visible: true
    title: (currentBoard.id
            ? qsTr("Peg Boards Designer — %1").arg(currentBoard.id)
            : qsTr("Peg Boards Designer")) + (boardCatalog.dirty ? " *" : "")
    color: "#17191d"

    property var currentBoard: ({})
    property int pegCount: 0
    property string currentTool: "peg"
    property string designMode: "holes"
    property var selectedSurfaceTileIds: []
    property int tileSelectionAnchorIndex: -1
    property string selectedTileSourceId: ""
    property int paintHoverX: -1
    property int paintHoverY: -1
    property bool tilePaintEditView: true
    property bool tilePaintShowPegs: true
    property var legalOpeningMoves: []
    property bool showLegalMoves: true
    property var boardAnalysis: ({})
    property bool targetTwoPlayer: false
    property var targetProfile: ({})
    property var targetFit: ({})
    property var targetPreviewReport: ({})
    property int playtestPlayers: 1
    property bool issuesExpanded: true
    property string workspaceMode: "design"
    property bool navigatorCollapsed: false
    property bool inspectorCollapsed: false
    property bool targetDetailsCollapsed: false
    property real navigatorWidth: 230
    property real inspectorWidth: 280
    property real targetDetailsHeight: 190
    property bool allowClose: false
    property string pendingAction: ""
    property string statusMessage: boardCatalog.valid
        ? qsTr("Select a board to begin editing.")
        : boardCatalog.errorString

    onLegalOpeningMovesChanged: {
        if (moveOverlay)
            moveOverlay.requestPaint()
    }
    onShowLegalMovesChanged: {
        if (moveOverlay)
            moveOverlay.requestPaint()
    }

    function titleCase(value) {
        if (!value)
            return ""
        return value.charAt(0).toUpperCase() + value.slice(1)
    }

    function formatTime(seconds) {
        const minutes = Math.floor(seconds / 60)
        const remainder = seconds % 60
        return String(minutes).padStart(2, "0") + ":" + String(remainder).padStart(2, "0")
    }

    function parseTime(value) {
        const parts = value.split(":")
        if (parts.length !== 2)
            return 0
        const minutes = Number(parts[0])
        const seconds = Number(parts[1])
        if (!Number.isInteger(minutes) || !Number.isInteger(seconds)
                || minutes < 0 || seconds < 0 || seconds > 59)
            return 0
        return minutes * 60 + seconds
    }

    function hasAxis(axis) {
        return currentBoard.axes && currentBoard.axes.indexOf(axis) >= 0
    }

    function selectSourceTile(tileId, tileIndex, modifiers) {
        const control = (modifiers & Qt.ControlModifier) !== 0
        const shift = (modifiers & Qt.ShiftModifier) !== 0
        const sourceTiles = tileSet.tilesForSource(selectedTileSourceId)
        if (shift && tileSelectionAnchorIndex >= 0 && sourceTiles.length > 0) {
            const first = Math.min(tileSelectionAnchorIndex, tileIndex)
            const last = Math.max(tileSelectionAnchorIndex, tileIndex)
            const next = control ? selectedSurfaceTileIds.slice() : []
            for (let index = first; index <= last; ++index) {
                const id = sourceTiles[index].id
                if (next.indexOf(id) < 0)
                    next.push(id)
            }
            selectedSurfaceTileIds = next
            return
        }
        if (control) {
            const next = selectedSurfaceTileIds.slice()
            const existing = next.indexOf(tileId)
            if (existing >= 0)
                next.splice(existing, 1)
            else
                next.push(tileId)
            selectedSurfaceTileIds = next
            tileSelectionAnchorIndex = tileIndex
            return
        }
        selectedSurfaceTileIds = [tileId]
        tileSelectionAnchorIndex = tileIndex
    }

    function selectedTileStamp() {
        if (selectedSurfaceTileIds.length === 0)
            return []
        const tiles = []
        let minimumColumn = 1000
        let minimumRow = 1000
        for (const tileId of selectedSurfaceTileIds) {
            const tile = tileSet.tileById(tileId)
            if (!tile.id)
                continue
            tiles.push(tile)
            minimumColumn = Math.min(minimumColumn, tile.column)
            minimumRow = Math.min(minimumRow, tile.row)
        }
        const stamp = []
        for (const tile of tiles) {
            stamp.push({
                tileId: tile.id,
                dx: tile.column - minimumColumn,
                dy: tile.row - minimumRow
            })
        }
        return stamp
    }

    function stampTileAtOffset(dx, dy) {
        const stamp = selectedTileStamp()
        for (const tile of stamp) {
            if (tile.dx === dx && tile.dy === dy)
                return tile.tileId
        }
        return ""
    }

    function isEditableSurfaceCell(surfaceX, surfaceY) {
        if (!currentBoard.rows)
            return false
        for (let logicalY = 0; logicalY < currentBoard.rows.length; ++logicalY) {
            const row = currentBoard.rows[logicalY]
            for (let logicalX = 0; logicalX < row.length; ++logicalX) {
                if (row.charAt(logicalX) === " ")
                    continue
                if (Math.abs(surfaceX - (1 + logicalX * 2)) <= 1
                        && Math.abs(surfaceY - (1 + logicalY * 2)) <= 1)
                    return true
            }
        }
        return false
    }

    function canPlaceSurfaceStamp(surfaceX, surfaceY) {
        const stamp = selectedTileStamp()
        if (stamp.length === 0)
            return isEditableSurfaceCell(surfaceX, surfaceY)
        for (const tile of stamp) {
            const targetX = surfaceX + tile.dx
            const targetY = surfaceY + tile.dy
            if (targetX < 0 || targetY < 0
                    || targetX >= (currentBoard.surfaceWidth || 0)
                    || targetY >= (currentBoard.surfaceHeight || 0)
                    || !isEditableSurfaceCell(targetX, targetY))
                return false
        }
        return true
    }

    function placeSurfaceStamp(surfaceX, surfaceY) {
        if (!canPlaceSurfaceStamp(surfaceX, surfaceY)) {
            statusMessage = qsTr("The complete tile selection must fit inside the editable board surface.")
            return false
        }
        const stamp = selectedTileStamp()
        const placements = []
        if (stamp.length === 0) {
            placements.push({x: surfaceX, y: surfaceY, tileId: ""})
        } else {
            for (const tile of stamp) {
                placements.push({
                    x: surfaceX + tile.dx,
                    y: surfaceY + tile.dy,
                    tileId: tile.tileId
                })
            }
        }
        if (!boardCatalog.setSurfaceTiles(
                catalogList.currentIndex, tileSet.tileSetId, placements)) {
            statusMessage = boardCatalog.errorString
            return false
        }
        return true
    }

    function updateTargetFit() {
        if (!currentBoard.id || !targetProfiles.valid || targetCombo.currentIndex < 0) {
            targetProfile = ({})
            targetFit = ({})
            targetPreviewReport = ({})
            return
        }
        targetProfile = targetProfiles.profileAt(targetCombo.currentIndex)
        targetFit = targetProfiles.fitReport(
            targetCombo.currentIndex,
            currentBoard.width,
            currentBoard.height,
            targetTwoPlayer)
        targetPreviewReport = targetPreview.renderBoard(
            catalogList.currentIndex,
            targetCombo.currentIndex,
            targetTwoPlayer)
    }

    function openPlaytest() {
        if (!playtest.startBoard(catalogList.currentIndex, playtestPlayers)) {
            statusMessage = playtest.errorString
            return
        }
        workspaceMode = "playtest"
    }

    function isPlaytestDestination(x, y) {
        for (const move of playtest.legalMoves) {
            if (move.sourceX === playtest.selectedX
                    && move.sourceY === playtest.selectedY
                    && move.destinationX === x
                    && move.destinationY === y)
                return true
        }
        return false
    }

    function selectBoard(index) {
        const board = boardCatalog.boardAt(index)
        if (!board.id)
            return

        currentBoard = board
        pegCount = board.pegs
        legalOpeningMoves = boardCatalog.legalMoves(index)
        boardAnalysis = boardCatalog.analysisBoardIndex === index
                        ? boardCatalog.analysisResult : ({})
        updateTargetFit()
        boardCells.clear()
        for (let y = 0; y < boardCatalog.projectHeight; ++y) {
            for (let x = 0; x < boardCatalog.projectWidth; ++x) {
                const localX = x - (board.originX || 0)
                const localY = y - (board.originY || 0)
                const value = localX >= 0 && localY >= 0
                        && localX < board.width && localY < board.height
                        ? board.rows[localY].charAt(localX) : " "
                boardCells.append({
                    active: value !== " ",
                    occupied: value === "O"
                })
            }
        }
        statusMessage = qsTr("%1 loaded from the canonical board catalog.").arg(board.id)
    }

    function performAction(action) {
        pendingAction = ""
        if (action === "open") {
            openCatalogDialog.open()
        } else if (action === "exit") {
            allowClose = true
            close()
        }
    }

    function requestAction(action) {
        if (boardCatalog.dirty) {
            pendingAction = action
            unsavedDialog.open()
        } else {
            performAction(action)
        }
    }

    function resetSelection() {
        catalogList.currentIndex = boardCatalog.count > 0 ? 0 : -1
        if (catalogList.currentIndex >= 0) {
            selectBoard(catalogList.currentIndex)
        } else {
            currentBoard = ({})
            pegCount = 0
            boardCells.clear()
        }
    }

    function openSelectedInDesign() {
        if (catalogList.currentIndex < 0)
            return
        workspaceMode = "design"
        selectBoard(catalogList.currentIndex)
    }

    onWorkspaceModeChanged: {
        if (workspaceMode !== "playtest")
            playtest.pause()
    }

    function duplicateSelectedBoardNumber() {
        const newIndex = boardCatalog.duplicateBoardNumber(catalogList.currentIndex)
        if (newIndex < 0) {
            statusMessage = boardCatalog.errorString
            return
        }
        catalogList.currentIndex = newIndex
        selectBoard(newIndex)
        statusMessage = qsTr("Duplicated the complete board number as %1.")
                        .arg(currentBoard.number)
    }

    function removeSelectedBoardNumber() {
        const number = currentBoard.number
        if (!boardCatalog.removeBoardNumber(catalogList.currentIndex)) {
            statusMessage = boardCatalog.errorString
            return
        }
        statusMessage = qsTr("Removed board %1 and all of its variants. Undo is available.")
                        .arg(number)
    }

    onClosing: function(closeEvent) {
        if (!allowClose && boardCatalog.dirty) {
            closeEvent.accepted = false
            pendingAction = "exit"
            unsavedDialog.open()
        }
    }

    Component.onCompleted: {
        if (tileSet.valid && tileSet.sources.length > 0) {
            selectedTileSourceId = tileSet.sourceAt(0).id
            selectedSurfaceTileIds = [tileSet.tileAt(0).id]
            tileSelectionAnchorIndex = 0
        }
        if (boardCatalog.valid && boardCatalog.count > 0)
            selectBoard(0)
    }

    Connections {
        target: boardCatalog

        function onBoardChanged(index) {
            if (index === catalogList.currentIndex) {
                window.selectBoard(index)
                window.statusMessage = qsTr("Board updated. Save the catalog to keep this change.")
            }
        }

        function onCatalogSaved(path) {
            window.statusMessage = qsTr("Catalog saved atomically to %1").arg(path)
        }

        function onCatalogStructureChanged() {
            window.resetSelection()
        }

        function onAnalysisChanged() {
            window.boardAnalysis = boardCatalog.analysisBoardIndex === catalogList.currentIndex
                                   ? boardCatalog.analysisResult : ({})
            if (window.boardAnalysis.status === "solved") {
                window.statusMessage = qsTr("%1 is solvable in %2 moves.")
                                       .arg(window.boardAnalysis.boardId)
                                       .arg(window.boardAnalysis.solutionMoves)
            } else if (window.boardAnalysis.status === "unsolved") {
                window.statusMessage = qsTr("No one-peg solution was found for %1.")
                                       .arg(window.boardAnalysis.boardId)
            } else if (window.boardAnalysis.status === "bounded") {
                window.statusMessage = qsTr("Analysis reached its state limit.")
            }
        }
    }

    FileDialog {
        id: openCatalogDialog
        title: qsTr("Open board catalog")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Board catalogs (*.json)"), qsTr("All files (*)")]
        onAccepted: {
            const path = selectedFile.toLocalFile()
            if (boardCatalog.load(path)) {
                window.resetSelection()
            } else {
                window.resetSelection()
                window.statusMessage = boardCatalog.errorString
            }
        }
    }

    FileDialog {
        id: saveCatalogDialog
        title: qsTr("Save board catalog as")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "json"
        nameFilters: [qsTr("Board catalogs (*.json)"), qsTr("All files (*)")]
        onAccepted: {
            if (!boardCatalog.saveAs(selectedFile.toLocalFile()))
                window.statusMessage = boardCatalog.errorString
        }
    }

    FileDialog {
        id: openTileSetDialog
        title: qsTr("Open board-art source project")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Tile-set manifests (*.json)"), qsTr("All files (*)")]
        onAccepted: {
            if (tileSet.load(selectedFile.toLocalFile())) {
                window.selectedTileSourceId = tileSet.sources.length > 0
                        ? tileSet.sourceAt(0).id : ""
                const sourceTiles = tileSet.tilesForSource(window.selectedTileSourceId)
                window.selectedSurfaceTileIds = sourceTiles.length > 0
                        ? [sourceTiles[0].id] : []
                window.tileSelectionAnchorIndex = sourceTiles.length > 0 ? 0 : -1
                window.statusMessage = qsTr("Loaded %1 (%2 coordinate-addressed tiles).")
                                       .arg(tileSet.displayName).arg(tileSet.count)
            } else {
                window.statusMessage = tileSet.errorString
            }
        }
    }

    Component {
        id: tiPainterWorkspace

        Item {
            Component.onDestruction: {
                boardCatalog.endSurfacePaintStroke()
                window.paintHoverX = -1
                window.paintHoverY = -1
            }

            ColumnLayout {
            anchors.fill: parent
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: tileSet.valid
                          ? qsTr("%1 Painter • Source project: %2")
                            .arg(targetProfile.displayName || qsTr("TI-99/4A"))
                            .arg(tileSet.displayName)
                          : qsTr("%1 Painter • No board-art source project loaded")
                            .arg(targetProfile.displayName || qsTr("TI-99/4A"))
                    color: tileSet.valid ? "#f3c96b" : "#e4bd69"
                    font.bold: true
                    Layout.fillWidth: true
                }
                Button {
                    text: qsTr("Load source project…")
                    onClicked: openTileSetDialog.open()
                }
            }
            Label {
                visible: !tileSet.valid
                text: tileSet.errorString
                      + qsTr("\nYou can continue designing boards and load the three-source project later.")
                color: "#c7cad1"
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            Label {
                visible: tileSet.valid && currentBoard.tileSetId
                         && currentBoard.tileSetId !== tileSet.tileSetId
                text: qsTr("This board was painted with tile set '%1'; the loaded set is '%2'.")
                      .arg(currentBoard.tileSetId).arg(tileSet.tileSetId)
                color: "#e47b7b"
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 14

                ColumnLayout {
                    Layout.preferredWidth: 440
                    Layout.minimumWidth: 300
                    Layout.maximumWidth: 560
                    Layout.fillHeight: true
                    Label { text: qsTr("Source artwork"); color: "#aeb4c0" }
                    ComboBox {
                        id: tileSourceCombo
                        Layout.fillWidth: true
                        model: tileSet.sources
                        textRole: "displayName"
                        valueRole: "id"
                        currentIndex: {
                            for (let index = 0; index < tileSet.sources.length; ++index) {
                                if (tileSet.sources[index].id === window.selectedTileSourceId)
                                    return index
                            }
                            return tileSet.sources.length > 0 ? 0 : -1
                        }
                        onActivated: {
                            window.selectedTileSourceId = currentValue
                            const sourceTiles = tileSet.tilesForSource(currentValue)
                            window.selectedSurfaceTileIds = sourceTiles.length > 0
                                    ? [sourceTiles[0].id] : []
                            window.tileSelectionAnchorIndex = sourceTiles.length > 0 ? 0 : -1
                        }
                    }
                    Label {
                        text: {
                            const source = tileSet.sourceById(window.selectedTileSourceId)
                            return source.id
                                    ? qsTr("%1 × %2 tiles • IDs use %3-rNN-cNN")
                                      .arg(source.columns).arg(source.rows).arg(source.id)
                                    : ""
                        }
                        color: "#747a86"
                        font.pixelSize: 11
                    }
                    Label {
                        text: qsTr("Tiles stay in source-image order • green labels are used by a board")
                        color: "#7bc99b"
                        font.pixelSize: 11
                    }
                    ScrollView {
                        id: tilePalette
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        ScrollBar.horizontal.policy: ScrollBar.AsNeeded
                        ScrollBar.vertical.policy: ScrollBar.AsNeeded

                        Grid {
                            id: sourceTileGrid
                            property var sourceInfo: tileSet.sourceById(
                                window.selectedTileSourceId)
                            columns: Math.max(1, sourceInfo.columns || 1)
                            width: columns * 106 + Math.max(0, columns - 1) * columnSpacing
                            height: Math.max(1, sourceInfo.rows || 1) * 94
                                    + Math.max(0, (sourceInfo.rows || 1) - 1) * rowSpacing
                            rowSpacing: 6
                            columnSpacing: 6

                            Repeater {
                                model: tileSet.tilesForSource(window.selectedTileSourceId)
                                delegate: ItemDelegate {
                                    required property int index
                                    required property var modelData
                                    property bool usedInProject: boardCatalog.usedSurfaceTileIds
                                            .indexOf(modelData.id) >= 0
                                    property bool selected: window.selectedSurfaceTileIds
                                            .indexOf(modelData.id) >= 0
                                    width: 106
                                    height: 94
                                    padding: 3
                                    enabled: tileSet.valid
                                    hoverEnabled: true
                                    ToolTip.visible: tileMouse.containsMouse
                                    ToolTip.text: usedInProject
                                            ? qsTr("%1 — used in this project").arg(modelData.id)
                                            : modelData.id
                                    background: Rectangle {
                                        radius: 4
                                        color: parent.selected ? "#394558" : "#202329"
                                        border.width: parent.selected || parent.usedInProject ? 2 : 1
                                        border.color: parent.selected ? "#f3c96b"
                                                      : parent.usedInProject ? "#7bc99b"
                                                      : tileMouse.containsMouse ? "#737b89" : "#383d46"
                                    }
                                    contentItem: Column {
                                        spacing: 4
                                        Image {
                                            width: 56
                                            height: 56
                                            anchors.horizontalCenter: parent.horizontalCenter
                                            source: modelData.previewUrl
                                            sourceClipRect: Qt.rect(
                                                modelData.column * 8,
                                                modelData.row * 8,
                                                8,
                                                8)
                                            fillMode: Image.Stretch
                                            smooth: false
                                        }
                                        Label {
                                            width: 100
                                            height: 24
                                            leftPadding: 3
                                            rightPadding: 3
                                            text: modelData.id
                                            horizontalAlignment: Text.AlignHCenter
                                            verticalAlignment: Text.AlignVCenter
                                            elide: Text.ElideRight
                                            color: usedInProject ? "#d9ffe7" : "#e7e8eb"
                                            font.pixelSize: 11
                                            font.bold: usedInProject
                                            background: Rectangle {
                                                visible: usedInProject
                                                color: "#28543d"
                                                radius: 3
                                            }
                                        }
                                    }
                                    MouseArea {
                                        id: tileMouse
                                        anchors.fill: parent
                                        hoverEnabled: true
                                        onClicked: function(mouse) {
                                            window.selectSourceTile(
                                                modelData.id, index, mouse.modifiers)
                                        }
                                    }
                                }
                            }
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Button {
                            text: qsTr("Eraser")
                            checkable: true
                            checked: window.selectedSurfaceTileIds.length === 0
                            onClicked: {
                                window.selectedSurfaceTileIds = []
                                window.tileSelectionAnchorIndex = -1
                            }
                        }
                        Label {
                            text: window.selectedSurfaceTileIds.length === 0
                                  ? qsTr("Eraser active")
                                  : qsTr("%1 tile(s) selected")
                                    .arg(window.selectedSurfaceTileIds.length)
                            color: "#aeb4c0"
                        }
                        Item { Layout.fillWidth: true }
                        Button {
                            text: qsTr("Clear board")
                            enabled: !!currentBoard.tileSetId
                            onClicked: {
                                if (!boardCatalog.clearSurfaceTiles(catalogList.currentIndex))
                                    window.statusMessage = boardCatalog.errorString
                            }
                        }
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumWidth: 320
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("Virtual TI game screen")
                            color: "#aeb4c0"
                            font.bold: true
                        }
                        Item { Layout.fillWidth: true }
                        CheckBox {
                            text: qsTr("Edit grid")
                            checked: window.tilePaintEditView
                            onToggled: window.tilePaintEditView = checked
                        }
                        CheckBox {
                            text: qsTr("Pegs")
                            checked: window.tilePaintShowPegs
                            onToggled: window.tilePaintShowPegs = checked
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: window.paintHoverX >= 0
                              ? qsTr("Surface %1,%2 • screen %3,%4 • %5")
                                .arg(window.paintHoverX)
                                .arg(window.paintHoverY)
                                .arg((targetPreviewReport.surfaceOriginX || 0)
                                     + window.paintHoverX)
                                .arg((targetPreviewReport.surfaceOriginY || 0)
                                     + window.paintHoverY)
                                .arg(window.canPlaceSurfaceStamp(
                                         window.paintHoverX, window.paintHoverY)
                                     ? qsTr("valid placement") : qsTr("selection does not fit"))
                              : qsTr("Click or drag on the board surface to stamp the selection.")
                        color: window.paintHoverX >= 0
                               && !window.canPlaceSurfaceStamp(
                                   window.paintHoverX, window.paintHoverY)
                               ? "#e47b7b" : "#747a86"
                        font.pixelSize: 11
                    }

                    SplitView {
                        id: targetPreviewSplit
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        orientation: Qt.Vertical

                        handle: Rectangle {
                            implicitHeight: 7
                            color: SplitHandle.pressed ? "#5b6370"
                                   : SplitHandle.hovered ? "#434953" : "#2a2e35"

                            Rectangle {
                                anchors.centerIn: parent
                                width: 38
                                height: 2
                                radius: 1
                                color: "#727985"
                            }
                        }

                        Rectangle {
                            id: virtualScreenPanel
                            SplitView.fillWidth: true
                            SplitView.fillHeight: true
                            SplitView.minimumHeight: 150
                            color: "#0b0d10"
                            border.color: "#31353d"
                            radius: 6

                        ScrollView {
                            anchors.fill: parent
                            anchors.margins: 8
                            clip: true
                            contentWidth: virtualGameScreen.width
                            contentHeight: virtualGameScreen.height
                            ScrollBar.horizontal.policy: ScrollBar.AsNeeded
                            ScrollBar.vertical.policy: ScrollBar.AsNeeded
                            ScrollBar.horizontal.interactive: true
                            ScrollBar.vertical.interactive: true

                            Item {
                                id: virtualGameScreen
                                property real screenScale: 3
                                property real cellSize: 8 * screenScale
                                width: 256 * screenScale
                                height: 192 * screenScale

                                Image {
                                    anchors.fill: parent
                                    source: targetPreviewReport.imageDataUrl || ""
                                    fillMode: Image.Stretch
                                    smooth: false
                                }

                                Repeater {
                                    model: (currentBoard.surfaceWidth || 1)
                                           * (currentBoard.surfaceHeight || 1)
                                    delegate: Item {
                                        required property int index
                                        property int tileX: index % (currentBoard.surfaceWidth || 1)
                                        property int tileY: Math.floor(
                                            index / (currentBoard.surfaceWidth || 1))
                                        property string tileId: currentBoard.surfaceTiles
                                                && index < currentBoard.surfaceTiles.length
                                                ? currentBoard.surfaceTiles[index] : ""
                                        property var tileInfo: tileSet.tileById(tileId)
                                        property bool editableCell: window.isEditableSurfaceCell(
                                            tileX, tileY)
                                        property string ghostTileId: window.stampTileAtOffset(
                                            tileX - window.paintHoverX,
                                            tileY - window.paintHoverY)
                                        property var ghostInfo: tileSet.tileById(ghostTileId)
                                        property bool eraserGhost: window.selectedSurfaceTileIds.length === 0
                                                && tileX === window.paintHoverX
                                                && tileY === window.paintHoverY
                                        property bool ghostActive: window.paintHoverX >= 0
                                                && (!!ghostTileId || eraserGhost)
                                        x: ((targetPreviewReport.surfaceOriginX || 0) + tileX)
                                           * virtualGameScreen.cellSize
                                        y: ((targetPreviewReport.surfaceOriginY || 0) + tileY)
                                           * virtualGameScreen.cellSize
                                        width: virtualGameScreen.cellSize
                                        height: virtualGameScreen.cellSize
                                        z: 5

                                        Image {
                                            anchors.fill: parent
                                            visible: !!tileId && !!tileInfo.id
                                            source: tileInfo.previewUrl || ""
                                            sourceClipRect: Qt.rect(
                                                tileInfo.column * 8,
                                                tileInfo.row * 8,
                                                8,
                                                8)
                                            fillMode: Image.Stretch
                                            smooth: false
                                        }
                                        Rectangle {
                                            anchors.fill: parent
                                            visible: window.tilePaintEditView && !editableCell
                                            color: "#8a000000"
                                        }
                                        Rectangle {
                                            anchors.fill: parent
                                            visible: window.tilePaintEditView && editableCell
                                            color: "transparent"
                                            border.width: 1
                                            border.color: "#668ad4a0"
                                        }
                                        Image {
                                            anchors.fill: parent
                                            visible: ghostActive && !!ghostTileId && !!ghostInfo.id
                                            source: ghostInfo.previewUrl || ""
                                            sourceClipRect: Qt.rect(
                                                ghostInfo.column * 8,
                                                ghostInfo.row * 8,
                                                8,
                                                8)
                                            fillMode: Image.Stretch
                                            smooth: false
                                            opacity: 0.78
                                        }
                                        Rectangle {
                                            anchors.fill: parent
                                            visible: window.tilePaintEditView && ghostActive
                                            color: eraserGhost ? "#55e47b7b" : "transparent"
                                            border.width: 2
                                            border.color: window.canPlaceSurfaceStamp(
                                                window.paintHoverX, window.paintHoverY)
                                                ? "#7bc99b" : "#e47b7b"
                                        }
                                        Label {
                                            anchors.centerIn: parent
                                            visible: window.tilePaintEditView
                                                     && !!tileId && !tileInfo.id
                                            text: "?"
                                            color: "#e47b7b"
                                            font.bold: true
                                        }
                                    }
                                }

                                Repeater {
                                    model: (currentBoard.width || 1) * (currentBoard.height || 1)
                                    delegate: Item {
                                        required property int index
                                        property int logicalX: index % (currentBoard.width || 1)
                                        property int logicalY: Math.floor(
                                            index / (currentBoard.width || 1))
                                        property string cellValue: currentBoard.rows
                                                && logicalY < currentBoard.rows.length
                                                ? currentBoard.rows[logicalY].charAt(logicalX) : " "
                                        x: ((targetPreviewReport.boardOriginX || 0) + logicalX * 2)
                                           * virtualGameScreen.cellSize
                                        y: ((targetPreviewReport.boardOriginY || 0) + logicalY * 2)
                                           * virtualGameScreen.cellSize
                                        width: virtualGameScreen.cellSize
                                        height: virtualGameScreen.cellSize
                                        visible: window.tilePaintShowPegs && cellValue !== " "
                                        z: 12
                                        Rectangle {
                                            anchors.centerIn: parent
                                            width: parent.width * 0.76
                                            height: width
                                            radius: width / 2
                                            color: cellValue === "O" ? "#5be5ea" : "#26150d"
                                            border.width: Math.max(1, virtualGameScreen.screenScale)
                                            border.color: cellValue === "O" ? "#d9ffff" : "#c98945"
                                        }
                                    }
                                }

                                Canvas {
                                    anchors.fill: parent
                                    visible: window.tilePaintEditView
                                    z: 20
                                    opacity: 0.34
                                    onPaint: {
                                        const context = getContext("2d")
                                        context.clearRect(0, 0, width, height)
                                        context.strokeStyle = "#d7dbe3"
                                        context.lineWidth = 1
                                        for (let column = 0; column <= 32; ++column) {
                                            const x = column * virtualGameScreen.cellSize
                                            context.beginPath()
                                            context.moveTo(x, 0)
                                            context.lineTo(x, height)
                                            context.stroke()
                                        }
                                        for (let row = 0; row <= 24; ++row) {
                                            const y = row * virtualGameScreen.cellSize
                                            context.beginPath()
                                            context.moveTo(0, y)
                                            context.lineTo(width, y)
                                            context.stroke()
                                        }
                                    }
                                }

                                MouseArea {
                                    id: surfacePaintMouse
                                    anchors.fill: parent
                                    z: 30
                                    enabled: tileSet.valid && window.tilePaintEditView
                                    hoverEnabled: true
                                    acceptedButtons: Qt.LeftButton
                                    property int lastStampX: -1000
                                    property int lastStampY: -1000
                                    property bool strokeActive: false

                                    function updateHover(mouse) {
                                        const screenX = Math.floor(
                                            mouse.x / virtualGameScreen.cellSize)
                                        const screenY = Math.floor(
                                            mouse.y / virtualGameScreen.cellSize)
                                        const surfaceX = screenX
                                                - (targetPreviewReport.surfaceOriginX || 0)
                                        const surfaceY = screenY
                                                - (targetPreviewReport.surfaceOriginY || 0)
                                        if (surfaceX >= 0 && surfaceY >= 0
                                                && surfaceX < (currentBoard.surfaceWidth || 0)
                                                && surfaceY < (currentBoard.surfaceHeight || 0)) {
                                            window.paintHoverX = surfaceX
                                            window.paintHoverY = surfaceY
                                        } else {
                                            window.paintHoverX = -1
                                            window.paintHoverY = -1
                                        }
                                    }

                                    function stampHoveredCell() {
                                        if (window.paintHoverX < 0
                                                || (lastStampX === window.paintHoverX
                                                    && lastStampY === window.paintHoverY))
                                            return
                                        if (window.placeSurfaceStamp(
                                                window.paintHoverX, window.paintHoverY)) {
                                            lastStampX = window.paintHoverX
                                            lastStampY = window.paintHoverY
                                        }
                                    }

                                    onPositionChanged: function(mouse) {
                                        updateHover(mouse)
                                        if (strokeActive && (mouse.buttons & Qt.LeftButton))
                                            stampHoveredCell()
                                    }
                                    onPressed: function(mouse) {
                                        updateHover(mouse)
                                        boardCatalog.beginSurfacePaintStroke()
                                        strokeActive = true
                                        lastStampX = -1000
                                        lastStampY = -1000
                                        stampHoveredCell()
                                    }
                                    onReleased: function(mouse) {
                                        updateHover(mouse)
                                        if (strokeActive)
                                            boardCatalog.endSurfacePaintStroke()
                                        strokeActive = false
                                    }
                                    onCanceled: {
                                        if (strokeActive)
                                            boardCatalog.endSurfacePaintStroke()
                                        strokeActive = false
                                    }
                                    onExited: {
                                        if (!strokeActive) {
                                            window.paintHoverX = -1
                                            window.paintHoverY = -1
                                        }
                                    }
                                }
                            }
                        }
                        }

                        Rectangle {
                            id: targetDetailsPanel
                            SplitView.fillWidth: true
                            SplitView.preferredHeight: window.targetDetailsCollapsed
                                                       ? 38 : window.targetDetailsHeight
                            SplitView.minimumHeight: window.targetDetailsCollapsed ? 38 : 110
                            SplitView.maximumHeight: window.targetDetailsCollapsed ? 38 : 360
                            color: "#171a1f"
                            border.color: "#343840"
                            radius: 6
                            clip: true

                            onHeightChanged: {
                                if (!window.targetDetailsCollapsed && height > 40)
                                    window.targetDetailsHeight = height
                            }

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 8
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 24
                                    Label {
                                        text: qsTr("TARGET DETAILS")
                                        color: "#aeb4c0"
                                        font.bold: true
                                    }
                                    Label {
                                        text: qsTr("%1 • %2")
                                              .arg(targetProfile.displayName || qsTr("No target selected"))
                                              .arg(targetPreviewReport.twoPlayer
                                                   ? qsTr("two-player HUD")
                                                   : qsTr("one-player HUD"))
                                        color: "#747a86"
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    ToolButton {
                                        text: window.targetDetailsCollapsed ? "⌃" : "⌄"
                                        ToolTip.visible: hovered
                                        ToolTip.text: window.targetDetailsCollapsed
                                                      ? qsTr("Expand target details")
                                                      : qsTr("Collapse target details")
                                        onClicked: window.targetDetailsCollapsed
                                                   = !window.targetDetailsCollapsed
                                    }
                                }

                                ScrollView {
                                    id: targetDetailsScroll
                                    visible: !window.targetDetailsCollapsed
                                    Layout.fillWidth: true
                                    Layout.fillHeight: true
                                    clip: true
                                    contentWidth: availableWidth
                                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                                    ScrollBar.vertical.policy: ScrollBar.AsNeeded

                                    ColumnLayout {
                                        width: targetDetailsScroll.availableWidth
                                        spacing: 5

                                        RowLayout {
                                            Layout.fillWidth: true
                                            ComboBox {
                                                model: [qsTr("One player"), qsTr("Two players")]
                                                currentIndex: window.targetTwoPlayer ? 1 : 0
                                                onActivated: {
                                                    window.targetTwoPlayer = currentIndex === 1
                                                    window.updateTargetFit()
                                                }
                                            }
                                            Label {
                                                text: targetFit.fits
                                                      ? qsTr("✓ Fits with %1 HUD")
                                                        .arg(targetFit.placement)
                                                      : qsTr("✕ Does not fit an allowed HUD area")
                                                color: targetFit.fits ? "#67d391" : "#e47b7b"
                                                Layout.fillWidth: true
                                            }
                                        }
                                        Label {
                                            visible: targetPreviewReport.valid || false
                                            text: targetPreviewReport.artifactSummary || ""
                                            color: "#c7cad1"
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                        Label {
                                            visible: targetPreviewReport.valid || false
                                            text: qsTr("Generated surface: %1×%2 cells at %3,%4 • %5 unique tile patterns")
                                                  .arg(targetPreviewReport.surfaceColumns || 0)
                                                  .arg(targetPreviewReport.surfaceRows || 0)
                                                  .arg(targetPreviewReport.surfaceOriginX || 0)
                                                  .arg(targetPreviewReport.surfaceOriginY || 0)
                                                  .arg(targetPreviewReport.uniqueSurfacePatterns || 0)
                                            color: "#8d929c"
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                        Label {
                                            visible: targetPreviewReport.valid || false
                                            text: qsTr("Aligned reference art: %1, %2×%3 tiles • verified %4")
                                                  .arg(targetPreviewReport.referenceSurfaceRole || "")
                                                  .arg(targetPreviewReport.referenceColumns || 0)
                                                  .arg(targetPreviewReport.referenceRows || 0)
                                                  .arg(targetPreviewReport.sourceFiles
                                                       ? targetPreviewReport.sourceFiles.map(
                                                             source => source.format).join(" + ") : "")
                                            color: "#8d929c"
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                        Label {
                                            text: targetProfile.screenColumns !== undefined
                                                  ? qsTr("Screen: %1×%2 cells at %3×%4 px • assets: %5")
                                                    .arg(targetProfile.screenColumns)
                                                    .arg(targetProfile.screenRows)
                                                    .arg(targetProfile.cellWidth)
                                                    .arg(targetProfile.cellHeight)
                                                    .arg(targetProfile.assetFormats
                                                         ? targetProfile.assetFormats.join(", ") : "—")
                                                  : ""
                                            color: "#747a86"
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                        Label {
                                            visible: targetPreviewReport.nativeWarnings
                                                     && targetPreviewReport.nativeWarnings.length > 0
                                            text: targetPreviewReport.nativeWarnings
                                                  ? targetPreviewReport.nativeWarnings.join("\n") : ""
                                            color: "#e4bd69"
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                        Label {
                                            visible: !(targetPreviewReport.valid || false)
                                            text: targetPreview.errorString
                                                  || qsTr("Native preview unavailable for this target.")
                                            color: "#e4bd69"
                                            wrapMode: Text.WordWrap
                                            Layout.fillWidth: true
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: qsTr("Click selects one • Ctrl toggles tiles • Shift selects a source range • the complete sparse selection stamps as one undoable placement.")
                    color: "#8d929c"
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }
        }
    }

    Dialog {
        id: unsavedDialog
        anchors.centerIn: parent
        modal: true
        title: qsTr("Unsaved board changes")
        standardButtons: Dialog.Save | Dialog.Discard | Dialog.Cancel

        Label {
            width: 420
            wrapMode: Text.WordWrap
            text: qsTr("Save changes to the current board catalog before continuing?")
        }

        onAccepted: {
            if (boardCatalog.save()) {
                const action = window.pendingAction
                close()
                window.performAction(action)
            } else {
                window.statusMessage = boardCatalog.errorString
            }
        }
        onDiscarded: {
            const action = window.pendingAction
            close()
            window.performAction(action)
        }
        onRejected: window.pendingAction = ""
    }

    Component {
        id: playtestWorkspace

        Item {
            id: playtestWorkspaceRoot
            property real cellPitch: Math.max(
                24,
                Math.min(
                    70,
                    (playtestBoard.width - 60) / Math.max(1, playtest.width),
                    (playtestBoard.height - 60) / Math.max(1, playtest.height)))
            property real cellSize: cellPitch * 0.68

            ColumnLayout {
                anchors.fill: parent
                spacing: 10

            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: playtest.playerCount === 2
                          ? qsTr("TURN P%1").arg(playtest.currentPlayer)
                          : qsTr("ONE PLAYER")
                    color: "#f3c96b"
                    font.bold: true
                    font.pixelSize: 18
                }
                Label {
                    text: qsTr("TIME %1  •  PEGS %2/%3  •  MOVES %4  •  SCORE %5  •  %6 legal")
                          .arg(window.formatTime(playtest.elapsedSeconds))
                          .arg(playtest.initialPegCount)
                          .arg(playtest.pegCount)
                          .arg(playtest.moveCount)
                          .arg(playtest.score)
                          .arg(playtest.legalMoves.length)
                    color: "#c7cad1"
                }
                Item { Layout.fillWidth: true }
                ComboBox {
                    model: [qsTr("One player"), qsTr("Two players")]
                    currentIndex: window.playtestPlayers - 1
                    onActivated: {
                        window.playtestPlayers = currentIndex + 1
                        if (!playtest.startBoard(catalogList.currentIndex, window.playtestPlayers)) {
                            window.playtestPlayers = 1
                            currentIndex = 0
                            playtest.startBoard(catalogList.currentIndex, 1)
                            window.statusMessage = playtest.errorString
                        }
                    }
                }
            }

            RowLayout {
                visible: playtest.playerCount === 2
                Layout.fillWidth: true
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 34
                    radius: 4
                    color: playtest.currentPlayer === 1 ? "#39452f" : "#272a30"
                    Label {
                        anchors.centerIn: parent
                        text: qsTr("P1  %1  •  %2 pegs  •  %3 moves  •  %4 pts  •  %5")
                              .arg(window.formatTime(playtest.playerOneElapsedSeconds))
                              .arg(playtest.playerOnePegCount)
                              .arg(playtest.playerOneMoveCount)
                              .arg(playtest.playerOneScore)
                              .arg(playtest.playerOneStatus)
                        color: "#f1f2f4"
                    }
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 34
                    radius: 4
                    color: playtest.currentPlayer === 2 ? "#39452f" : "#272a30"
                    Label {
                        anchors.centerIn: parent
                        text: qsTr("P2  %1  •  %2 pegs  •  %3 moves  •  %4 pts  •  %5")
                              .arg(window.formatTime(playtest.playerTwoElapsedSeconds))
                              .arg(playtest.playerTwoPegCount)
                              .arg(playtest.playerTwoMoveCount)
                              .arg(playtest.playerTwoScore)
                              .arg(playtest.playerTwoStatus)
                        color: "#f1f2f4"
                    }
                }
            }

            Rectangle {
                id: playtestBoard
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#111317"
                border.color: "#343840"
                radius: 6

                Grid {
                    anchors.centerIn: parent
                    columns: Math.max(1, playtest.width)
                    columnSpacing: playtestWorkspaceRoot.cellPitch
                                   - playtestWorkspaceRoot.cellSize
                    rowSpacing: playtestWorkspaceRoot.cellPitch
                                - playtestWorkspaceRoot.cellSize

                    Repeater {
                        model: playtest.width * playtest.height

                        Item {
                            required property int index
                            property int cellX: index % Math.max(1, playtest.width)
                            property int cellY: Math.floor(index / Math.max(1, playtest.width))
                            property string value: playtest.rows.length > cellY
                                                   ? playtest.rows[cellY].charAt(cellX) : " "
                            property bool selected: playtest.selectedX === cellX
                                                    && playtest.selectedY === cellY
                            property bool destination: window.isPlaytestDestination(cellX, cellY)
                            width: playtestWorkspaceRoot.cellSize
                            height: playtestWorkspaceRoot.cellSize

                            Rectangle {
                                anchors.fill: parent
                                radius: width / 2
                                color: parent.value === "O" ? "#5be5ea"
                                       : parent.value === "." ? "#26150d" : "transparent"
                                border.width: parent.selected ? 6 : parent.destination ? 5
                                              : parent.value !== " " ? 3 : 1
                                border.color: parent.selected ? "#f3c96b"
                                              : parent.destination ? "#67d391"
                                              : parent.value === "O" ? "#d7ffff"
                                              : parent.value === "." ? "#d19b58" : "#343840"
                            }

                            MouseArea {
                                anchors.fill: parent
                                enabled: parent.value !== " " && !playtest.paused
                                cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                                onClicked: playtest.selectCell(parent.cellX, parent.cellY)
                            }
                        }
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: playtest.errorString
                          ? playtest.errorString
                          : playtest.paused ? qsTr("Paused")
                          : playtest.status === "solved" ? qsTr("Solved — one peg remains")
                          : playtest.status === "stuck" ? qsTr("Stuck — no legal moves remain")
                          : playtest.status === "round_complete" ? qsTr("Round complete")
                          : playtest.selectedX >= 0
                            ? qsTr("Choose a highlighted destination")
                            : qsTr("Choose a peg with a legal jump")
                    color: playtest.errorString ? "#e47b7b"
                           : playtest.status === "playing" ? "#c7cad1" : "#f3c96b"
                    Layout.fillWidth: true
                }
                Button { text: qsTr("Restart"); onClicked: playtest.reset() }
                Button {
                    text: playtest.paused ? qsTr("Resume") : qsTr("Pause")
                    enabled: playtest.status === "playing"
                    onClicked: playtest.togglePaused()
                }
                Button {
                    text: qsTr("Hint")
                    enabled: playtest.status === "playing" && !playtest.paused
                    onClicked: playtest.selectHint()
                }
                Button {
                    text: qsTr("Cancel selection")
                    enabled: playtest.selectedX >= 0
                    onClicked: playtest.cancelSelection()
                }
                Button {
                    text: qsTr("Back to Design")
                    onClicked: window.openSelectedInDesign()
                }
            }
        }
        }
    }

    ListModel { id: boardCells }

    menuBar: MenuBar {
        Menu {
            title: qsTr("File")
            Action {
                text: qsTr("Open Catalog…")
                shortcut: StandardKey.Open
                onTriggered: window.requestAction("open")
            }
            Action {
                text: qsTr("Save")
                shortcut: StandardKey.Save
                enabled: boardCatalog.valid && boardCatalog.dirty
                onTriggered: {
                    if (!boardCatalog.save())
                        window.statusMessage = boardCatalog.errorString
                }
            }
            Action {
                text: qsTr("Save As…")
                shortcut: StandardKey.SaveAs
                enabled: boardCatalog.valid
                onTriggered: saveCatalogDialog.open()
            }
            MenuSeparator {}
            Action { text: qsTr("Exit"); onTriggered: window.requestAction("exit") }
        }
        Menu {
            title: qsTr("Edit")
            Action {
                text: boardCatalog.undoText ? qsTr("Undo %1").arg(boardCatalog.undoText) : qsTr("Undo")
                shortcut: StandardKey.Undo
                enabled: boardCatalog.canUndo
                onTriggered: boardCatalog.undo()
            }
            Action {
                text: boardCatalog.redoText ? qsTr("Redo %1").arg(boardCatalog.redoText) : qsTr("Redo")
                shortcut: StandardKey.Redo
                enabled: boardCatalog.canRedo
                onTriggered: boardCatalog.redo()
            }
        }
        Menu {
            title: qsTr("View")
            Action {
                text: qsTr("Board navigator")
                checkable: true
                checked: !window.navigatorCollapsed
                onTriggered: window.navigatorCollapsed = !checked
            }
            Action {
                text: qsTr("Inspector")
                checkable: true
                checked: !window.inspectorCollapsed
                onTriggered: window.inspectorCollapsed = !checked
            }
            Action {
                text: qsTr("Issues")
                checkable: true
                checked: window.issuesExpanded
                onTriggered: window.issuesExpanded = checked
            }
        }
        Menu {
            title: qsTr("Help")
            Action { text: qsTr("About Peg Boards Designer") }
        }
    }

    header: ToolBar {
        height: 56
        background: Rectangle { color: "#23262c" }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            spacing: 12

            Label {
                text: qsTr("PEG BOARDS DESIGNER")
                color: "#f3c96b"
                font.pixelSize: 18
                font.bold: true
                Layout.rightMargin: 18
            }
            ToolButton {
                text: qsTr("Catalog")
                highlighted: window.workspaceMode === "catalog"
                onClicked: window.workspaceMode = "catalog"
            }
            ToolButton {
                text: qsTr("Design")
                highlighted: window.workspaceMode === "design"
                onClicked: window.openSelectedInDesign()
            }
            Item { Layout.fillWidth: true }
            Label { text: qsTr("Preview target:"); color: "#c7cad1" }
            ComboBox {
                id: targetCombo
                model: targetProfiles
                textRole: "displayName"
                currentIndex: 0
                enabled: targetProfiles.valid
                Layout.preferredWidth: 190
                onActivated: window.updateTargetFit()
            }
            Button {
                text: qsTr("▶ Playtest")
                highlighted: window.workspaceMode === "playtest"
                onClicked: window.openPlaytest()
            }
        }
    }

    SplitView {
        anchors.fill: parent
        orientation: Qt.Horizontal

        handle: Rectangle {
            implicitWidth: 6
            color: SplitHandle.pressed ? "#5b6370"
                   : SplitHandle.hovered ? "#434953" : "#2a2e35"

            Rectangle {
                anchors.centerIn: parent
                width: 2
                height: 34
                radius: 1
                color: "#727985"
            }
        }

        Rectangle {
            id: navigatorPanel
            color: "#202329"
            SplitView.preferredWidth: window.navigatorCollapsed ? 38 : window.navigatorWidth
            SplitView.minimumWidth: window.navigatorCollapsed ? 38 : 170
            SplitView.maximumWidth: window.navigatorCollapsed ? 38 : 420
            onWidthChanged: {
                if (!window.navigatorCollapsed && width > 40)
                    window.navigatorWidth = width
            }

            ToolButton {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: 8
                visible: window.navigatorCollapsed
                text: "›"
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Expand board navigator")
                onClicked: window.navigatorCollapsed = false
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 10
                visible: !window.navigatorCollapsed

                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: qsTr("BOARD NAVIGATOR")
                        color: "#aeb4c0"
                        font.bold: true
                        font.pixelSize: 12
                        Layout.fillWidth: true
                    }
                    ToolButton {
                        text: "‹"
                        ToolTip.visible: hovered
                        ToolTip.text: qsTr("Collapse board navigator")
                        onClicked: window.navigatorCollapsed = true
                    }
                }
                TextField {
                    placeholderText: qsTr("Filter boards")
                    Layout.fillWidth: true
                }

                ListView {
                    id: catalogList
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true
                    spacing: 4
                    model: boardCatalog
                    currentIndex: boardCatalog.count > 0 ? 0 : -1
                    section.property: "difficulty"
                    section.criteria: ViewSection.FullString
                    section.delegate: Label {
                        required property string section
                        width: catalogList.width
                        height: 30
                        verticalAlignment: Text.AlignVCenter
                        text: section.toUpperCase()
                        color: section === "beginner" ? "#7bc99b"
                              : section === "novice" ? "#e4bd69" : "#e47b7b"
                        font.bold: true
                    }
                    delegate: ItemDelegate {
                        required property int index
                        required property string boardId
                        required property int boardWidth
                        required property int boardHeight
                        width: catalogList.width
                        highlighted: ListView.isCurrentItem
                        text: boardId + "  " + boardWidth + "×" + boardHeight
                        onClicked: {
                            catalogList.currentIndex = index
                            window.selectBoard(index)
                        }
                    }
                }

                Label {
                    text: boardCatalog.valid
                          ? qsTr("%1 boards  •  catalog loaded").arg(boardCatalog.count)
                          : qsTr("Catalog error")
                    color: boardCatalog.valid ? "#8d929c" : "#e47b7b"
                    font.pixelSize: 12
                }
            }
        }

        Rectangle {
            id: workPane
            color: "#17191d"
            SplitView.fillWidth: true
            SplitView.minimumWidth: 420

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 20
                spacing: 12
                visible: window.workspaceMode === "design"

                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: currentBoard.id
                              ? currentBoard.id + " — " + titleCase(currentBoard.difficulty)
                                + " • " + qsTr("hole shape %1×%2 on %3×%4 grid")
                                  .arg(currentBoard.width).arg(currentBoard.height)
                                  .arg(boardCatalog.projectWidth).arg(boardCatalog.projectHeight)
                              : qsTr("No board selected")
                        color: "#f1f2f4"
                        font.pixelSize: 22
                        font.bold: true
                    }
                    ToolButton {
                        text: qsTr("Peg")
                        checkable: true
                        checked: currentTool === "peg"
                        onClicked: currentTool = "peg"
                    }
                    ToolButton {
                        text: qsTr("Hole")
                        checkable: true
                        checked: currentTool === "hole"
                        onClicked: currentTool = "hole"
                    }
                    ToolButton {
                        text: qsTr("Legal moves (%1)").arg(legalOpeningMoves.length)
                        checkable: true
                        checked: window.showLegalMoves
                        onClicked: window.showLegalMoves = checked
                    }
                    Item { Layout.fillWidth: true }
                    ToolButton {
                        text: window.designMode === "painter" ? qsTr("Holes") : qsTr("Painter")
                        enabled: !!currentBoard.id
                        checkable: true
                        checked: window.designMode === "painter"
                        highlighted: checked
                        onClicked: {
                            if (window.designMode === "painter") {
                                boardCatalog.endSurfacePaintStroke()
                                window.paintHoverX = -1
                                window.paintHoverY = -1
                                window.designMode = "holes"
                            } else {
                                window.updateTargetFit()
                                window.designMode = "painter"
                            }
                        }
                    }
                }

                Loader {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: window.designMode === "painter"
                             && targetProfile.targetId === "ti994a"
                    active: visible
                    sourceComponent: tiPainterWorkspace
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: window.designMode === "painter"
                             && targetProfile.targetId !== "ti994a"
                    color: "#111317"
                    border.color: "#31353d"
                    radius: 6

                    Column {
                        anchors.centerIn: parent
                        spacing: 10
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: qsTr("No Painter is implemented for %1 yet.")
                                  .arg(targetProfile.displayName || qsTr("this target"))
                            color: "#e4bd69"
                            font.pixelSize: 18
                        }
                        Label {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: qsTr("Choose the TI-99/4A target to use the current Painter.")
                            color: "#8d929c"
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: window.designMode === "holes"
                    color: "#111317"
                    border.color: "#31353d"
                    radius: 6

                    ScrollView {
                        anchors.fill: parent
                        anchors.margins: 10
                        clip: true
                        contentWidth: holeCanvas.width
                        contentHeight: holeCanvas.height
                        ScrollBar.horizontal.policy: ScrollBar.AsNeeded
                        ScrollBar.vertical.policy: ScrollBar.AsNeeded
                        ScrollBar.horizontal.interactive: true
                        ScrollBar.vertical.interactive: true

                        Item {
                            id: holeCanvas
                            property real cellSize: 32
                            width: boardCatalog.projectWidth * cellSize
                            height: boardCatalog.projectHeight * cellSize

                            Grid {
                                anchors.fill: parent
                                columns: boardCatalog.projectWidth
                                rows: boardCatalog.projectHeight
                                spacing: 0

                                Repeater {
                                    model: boardCells

                                    Item {
                                        required property int index
                                        required property bool active
                                        required property bool occupied
                                        property int projectX: index % boardCatalog.projectWidth
                                        property int projectY: Math.floor(
                                            index / boardCatalog.projectWidth)
                                        width: holeCanvas.cellSize
                                        height: holeCanvas.cellSize

                                        Rectangle {
                                            anchors.fill: parent
                                            color: (projectX + projectY) % 2
                                                   ? "#15181d" : "#181b20"
                                            border.width: 1
                                            border.color: "#2c3139"
                                        }
                                        Rectangle {
                                            anchors.centerIn: parent
                                            visible: active
                                            width: parent.width * 0.72
                                            height: width
                                            radius: width / 2
                                            color: occupied ? "#5be5ea" : "#26150d"
                                            border.width: occupied ? 3 : 2
                                            border.color: occupied ? "#d7ffff" : "#d19b58"

                                            Rectangle {
                                                visible: occupied
                                                x: 4
                                                y: 4
                                                width: 7
                                                height: 4
                                                radius: 2
                                                color: "#d7ffff"
                                                opacity: 0.75
                                            }
                                        }

                                        MouseArea {
                                            anchors.fill: parent
                                            enabled: !!currentBoard.id
                                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                                            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                                            onClicked: function(mouse) {
                                                const state = mouse.button === Qt.RightButton
                                                        ? "outside" : currentTool
                                                if (!boardCatalog.setProjectCell(
                                                        catalogList.currentIndex,
                                                        projectX,
                                                        projectY,
                                                        state)) {
                                                    statusMessage = boardCatalog.errorString
                                                }
                                            }
                                        }
                                    }
                                }
                            }

                            Canvas {
                                id: moveOverlay
                                anchors.fill: parent
                                z: 4
                                visible: window.showLegalMoves
                                         && window.legalOpeningMoves.length > 0

                                function centerX(x) {
                                    return ((currentBoard.originX || 0) + x + 0.5)
                                            * holeCanvas.cellSize
                                }
                                function centerY(y) {
                                    return ((currentBoard.originY || 0) + y + 0.5)
                                            * holeCanvas.cellSize
                                }

                                onPaint: {
                                    const context = getContext("2d")
                                    context.clearRect(0, 0, width, height)
                                    context.lineWidth = 4
                                    context.strokeStyle = "#f3c96b"
                                    context.fillStyle = "#f3c96b"
                                    context.globalAlpha = 0.9
                                    for (const move of window.legalOpeningMoves) {
                                        const sourceX = centerX(move.sourceX)
                                        const sourceY = centerY(move.sourceY)
                                        const destinationX = centerX(move.destinationX)
                                        const destinationY = centerY(move.destinationY)
                                        context.beginPath()
                                        context.moveTo(sourceX, sourceY)
                                        context.lineTo(destinationX, destinationY)
                                        context.stroke()
                                        const angle = Math.atan2(
                                            destinationY - sourceY,
                                            destinationX - sourceX)
                                        context.beginPath()
                                        context.moveTo(destinationX, destinationY)
                                        context.lineTo(
                                            destinationX - 11 * Math.cos(angle - Math.PI / 6),
                                            destinationY - 11 * Math.sin(angle - Math.PI / 6))
                                        context.lineTo(
                                            destinationX - 11 * Math.cos(angle + Math.PI / 6),
                                            destinationY - 11 * Math.sin(angle + Math.PI / 6))
                                        context.closePath()
                                        context.fill()
                                    }
                                    context.globalAlpha = 1.0
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 42
                    visible: window.designMode === "holes"
                    color: "#202329"
                    radius: 4
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        Label {
                            text: "●"
                            color: !boardCatalog.valid || boardCatalog.errorCount > 0
                                   ? "#e47b7b"
                                   : boardCatalog.warningCount > 0 ? "#e4bd69" : "#67d391"
                        }
                        Label { text: statusMessage; color: "#c7cad1" }
                        Label {
                            text: qsTr("Right-click removes a hole")
                            color: "#747a86"
                            visible: window.designMode === "holes"
                        }
                        Item { Layout.fillWidth: true }
                        Label {
                            text: currentBoard.id
                                  ? qsTr("%1×%2  •  %3 holes  •  %4 pegs")
                                    .arg(currentBoard.width).arg(currentBoard.height)
                                    .arg(currentBoard.holes).arg(pegCount)
                                  : ""
                            color: "#9da2ad"
                        }
                        Button {
                            text: boardCatalog.issueCount === 1
                                  ? qsTr("1 issue")
                                  : qsTr("%1 issues").arg(boardCatalog.issueCount)
                            flat: true
                            onClicked: window.issuesExpanded = !window.issuesExpanded
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: window.designMode === "holes"
                                            && window.issuesExpanded ? 138 : 0
                    visible: window.designMode === "holes" && Layout.preferredHeight > 0
                    clip: true
                    color: "#202329"
                    border.color: "#343840"
                    radius: 4

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 8
                        spacing: 4

                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                text: qsTr("ISSUES")
                                color: "#aeb4c0"
                                font.bold: true
                            }
                            Label {
                                text: qsTr("%1 errors  •  %2 warnings")
                                      .arg(boardCatalog.errorCount)
                                      .arg(boardCatalog.warningCount)
                                color: "#8d929c"
                            }
                            Item { Layout.fillWidth: true }
                            ToolButton {
                                text: "×"
                                onClicked: window.issuesExpanded = false
                            }
                        }

                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            spacing: 2
                            model: boardCatalog.issues

                            delegate: ItemDelegate {
                                required property var modelData
                                width: ListView.view.width
                                height: 30
                                onDoubleClicked: {
                                    for (let index = 0; index < boardCatalog.count; ++index) {
                                        if (boardCatalog.boardAt(index).id === modelData.boardId) {
                                            catalogList.currentIndex = index
                                            window.selectBoard(index)
                                            break
                                        }
                                    }
                                }

                                contentItem: RowLayout {
                                    Label {
                                        text: modelData.severity === "error" ? "●" : "▲"
                                        color: modelData.severity === "error" ? "#e47b7b" : "#e4bd69"
                                    }
                                    Label {
                                        text: modelData.boardId
                                        color: "#f1f2f4"
                                        font.bold: true
                                        Layout.preferredWidth: 42
                                    }
                                    Label {
                                        text: modelData.message
                                        color: "#c7cad1"
                                        elide: Text.ElideRight
                                        Layout.fillWidth: true
                                    }
                                    Label {
                                        text: modelData.code
                                        color: "#747a86"
                                        font.family: "monospace"
                                    }
                                }
                            }

                            Label {
                                anchors.centerIn: parent
                                visible: boardCatalog.issueCount === 0
                                text: qsTr("No validation issues")
                                color: "#67d391"
                            }
                        }
                    }
                }
            }

            Item {
                anchors.fill: parent
                visible: window.workspaceMode === "catalog"

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("BOARD CATALOG PROJECT")
                            color: "#f1f2f4"
                            font.pixelSize: 22
                            font.bold: true
                        }
                        Item { Layout.fillWidth: true }
                        Button {
                            text: qsTr("Open in Design")
                            enabled: catalogList.currentIndex >= 0
                            onClicked: window.openSelectedInDesign()
                        }
                        Button {
                            text: qsTr("Duplicate board number")
                            enabled: catalogList.currentIndex >= 0
                                     && boardCatalog.boardSummaries.length < 50
                            onClicked: window.duplicateSelectedBoardNumber()
                        }
                        Button {
                            text: qsTr("Remove board number")
                            enabled: catalogList.currentIndex >= 0
                                     && boardCatalog.boardSummaries.length > 1
                            onClicked: window.removeSelectedBoardNumber()
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 76
                        color: "#202329"
                        border.color: "#343840"
                        radius: 6

                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 14
                            spacing: 24

                            ColumnLayout {
                                spacing: 2
                                Label {
                                    text: qsTr("%1 / 50").arg(boardCatalog.boardSummaries.length)
                                    color: "#f3c96b"
                                    font.pixelSize: 20
                                    font.bold: true
                                }
                                Label { text: qsTr("numbered boards"); color: "#8d929c" }
                            }
                            ProgressBar {
                                from: 0
                                to: 50
                                value: boardCatalog.boardSummaries.length
                                Layout.fillWidth: true
                            }
                            ColumnLayout {
                                spacing: 2
                                Label {
                                    text: boardCatalog.count
                                    color: "#f1f2f4"
                                    font.pixelSize: 20
                                    font.bold: true
                                }
                                Label { text: qsTr("difficulty records"); color: "#8d929c" }
                            }
                            ColumnLayout {
                                spacing: 2
                                Label {
                                    text: boardCatalog.errorCount > 0
                                          ? qsTr("%1 errors").arg(boardCatalog.errorCount)
                                          : boardCatalog.warningCount > 0
                                            ? qsTr("%1 warnings").arg(boardCatalog.warningCount)
                                            : qsTr("Ready")
                                    color: boardCatalog.errorCount > 0 ? "#e47b7b"
                                           : boardCatalog.warningCount > 0 ? "#e4bd69" : "#67d391"
                                    font.pixelSize: 16
                                    font.bold: true
                                }
                                Label { text: qsTr("project validation"); color: "#8d929c" }
                            }
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        color: "#111317"
                        border.color: "#31353d"
                        radius: 6

                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 0

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.preferredHeight: 34
                                color: "#282c33"
                                RowLayout {
                                    anchors.fill: parent
                                    anchors.leftMargin: 12
                                    anchors.rightMargin: 12
                                    spacing: 12
                                    Label { text: qsTr("BOARD"); color: "#aeb4c0"; font.bold: true; Layout.preferredWidth: 62 }
                                    Label { text: qsTr("DESCRIPTION"); color: "#aeb4c0"; font.bold: true; Layout.fillWidth: true }
                                    Label { text: qsTr("VARIANTS"); color: "#aeb4c0"; font.bold: true; Layout.preferredWidth: 150 }
                                    Label { text: qsTr("SIZE"); color: "#aeb4c0"; font.bold: true; Layout.preferredWidth: 70 }
                                    Label { text: qsTr("ART"); color: "#aeb4c0"; font.bold: true; Layout.preferredWidth: 120 }
                                    Label { text: qsTr("STATUS"); color: "#aeb4c0"; font.bold: true; Layout.preferredWidth: 92 }
                                }
                            }

                            ListView {
                                id: catalogProjectList
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                model: boardCatalog.boardSummaries
                                currentIndex: -1

                                delegate: ItemDelegate {
                                    required property var modelData
                                    width: ListView.view.width
                                    height: 54
                                    highlighted: currentBoard.number === modelData.number
                                    onClicked: {
                                        catalogList.currentIndex = modelData.primaryIndex
                                        window.selectBoard(modelData.primaryIndex)
                                    }
                                    onDoubleClicked: {
                                        catalogList.currentIndex = modelData.primaryIndex
                                        window.selectBoard(modelData.primaryIndex)
                                        window.workspaceMode = "design"
                                    }

                                    contentItem: RowLayout {
                                        spacing: 12
                                        Label {
                                            text: String(modelData.number).padStart(2, "0")
                                            color: "#f3c96b"
                                            font.bold: true
                                            font.pixelSize: 16
                                            Layout.preferredWidth: 62
                                        }
                                        Label {
                                            text: modelData.description
                                            color: "#f1f2f4"
                                            elide: Text.ElideRight
                                            Layout.fillWidth: true
                                        }
                                        Label {
                                            text: modelData.variantIds.join(" / ")
                                            color: modelData.variantCount === 3 ? "#9da2ad" : "#e4bd69"
                                            Layout.preferredWidth: 150
                                        }
                                        Label {
                                            text: modelData.width + "×" + modelData.height
                                            color: "#c7cad1"
                                            Layout.preferredWidth: 70
                                        }
                                        Label {
                                            text: modelData.surfaceId
                                                  + (modelData.painted ? qsTr(" • painted") : qsTr(" • default"))
                                            color: modelData.painted ? "#7bc99b" : "#8d929c"
                                            elide: Text.ElideRight
                                            Layout.preferredWidth: 120
                                        }
                                        Label {
                                            text: modelData.errorCount > 0
                                                  ? qsTr("%1 errors").arg(modelData.errorCount)
                                                  : modelData.issueCount > 0
                                                    ? qsTr("%1 issues").arg(modelData.issueCount)
                                                    : qsTr("Ready")
                                            color: modelData.errorCount > 0 ? "#e47b7b"
                                                   : modelData.issueCount > 0 ? "#e4bd69" : "#67d391"
                                            Layout.preferredWidth: 92
                                        }
                                    }
                                }
                            }
                        }
                    }

                    Label {
                        text: qsTr("Single-click selects a complete board number. Double-click opens its Beginner variant in Design. Duplicate and remove operate on all difficulty variants and are undoable.")
                        color: "#8d929c"
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }

            Loader {
                anchors.fill: parent
                anchors.margins: 20
                visible: window.workspaceMode === "playtest"
                active: visible
                sourceComponent: playtestWorkspace
            }
        }

        Rectangle {
            id: inspectorPanel
            color: "#202329"
            SplitView.preferredWidth: window.inspectorCollapsed ? 38 : window.inspectorWidth
            SplitView.minimumWidth: window.inspectorCollapsed ? 38 : 220
            SplitView.maximumWidth: window.inspectorCollapsed ? 38 : 520
            onWidthChanged: {
                if (!window.inspectorCollapsed && width > 40)
                    window.inspectorWidth = width
            }

            ToolButton {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: 8
                visible: window.inspectorCollapsed
                text: "‹"
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Expand inspector")
                onClicked: window.inspectorCollapsed = false
            }

            ScrollView {
                anchors.fill: parent
                contentWidth: availableWidth
                visible: !window.inspectorCollapsed

                ColumnLayout {
                    width: parent.width
                    spacing: 12

                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("BOARD PROPERTIES")
                            color: "#aeb4c0"
                            font.bold: true
                            Layout.fillWidth: true
                        }
                        ToolButton {
                            text: "›"
                            ToolTip.visible: hovered
                            ToolTip.text: qsTr("Collapse inspector")
                            onClicked: window.inspectorCollapsed = true
                        }
                    }
                    Label { text: qsTr("Board ID"); color: "#8d929c" }
                    TextField {
                        text: currentBoard.id || ""
                        Layout.fillWidth: true
                        onEditingFinished: {
                            if (!boardCatalog.setBoardProperty(
                                    catalogList.currentIndex, "id", text))
                                window.statusMessage = boardCatalog.errorString
                        }
                    }
                    Label { text: qsTr("Board number"); color: "#8d929c" }
                    SpinBox {
                        from: 1
                        to: 50
                        value: currentBoard.number || 1
                        editable: true
                        Layout.fillWidth: true
                        onValueModified: boardCatalog.setBoardProperty(
                            catalogList.currentIndex, "number", value)
                    }
                    Label {
                        text: qsTr("Description (%1/29)").arg(
                            (currentBoard.description || "").length)
                        color: "#8d929c"
                    }
                    TextField {
                        text: currentBoard.description || ""
                        maximumLength: 29
                        Layout.fillWidth: true
                        onEditingFinished: {
                            if (!boardCatalog.setBoardProperty(
                                    catalogList.currentIndex, "description", text))
                                window.statusMessage = boardCatalog.errorString
                        }
                    }
                    Label { text: qsTr("Background asset"); color: "#8d929c" }
                    ComboBox {
                        model: [
                            "underwater-01-coral-reef",
                            "underwater-02-deep-sea-bioluminescence",
                            "underwater-03-kelp-forest",
                            "underwater-04-arctic-ice",
                            "underwater-05-sunken-shipwreck"
                        ]
                        currentIndex: Math.max(0, model.indexOf(currentBoard.backgroundId || ""))
                        Layout.fillWidth: true
                        onActivated: boardCatalog.setBoardProperty(
                            catalogList.currentIndex, "background_id", currentText)
                    }
                    Label { text: qsTr("Board surface"); color: "#8d929c" }
                    ComboBox {
                        model: ["square", "cross", "triangle"]
                        currentIndex: Math.max(0, model.indexOf(currentBoard.surfaceId || "square"))
                        Layout.fillWidth: true
                        onActivated: boardCatalog.setBoardProperty(
                            catalogList.currentIndex, "surface_id", currentText)
                    }
                    Label { text: qsTr("Difficulty"); color: "#8d929c" }
                    ComboBox {
                        model: ["Beginner", "Novice", "Expert"]
                        currentIndex: currentBoard.difficulty === "novice" ? 1
                                      : currentBoard.difficulty === "expert" ? 2 : 0
                        Layout.fillWidth: true
                        onActivated: boardCatalog.setBoardProperty(
                            catalogList.currentIndex,
                            "difficulty",
                            ["beginner", "novice", "expert"][currentIndex])
                    }
                    Label { text: qsTr("Movement axes"); color: "#8d929c" }
                    CheckBox {
                        text: qsTr("Horizontal")
                        checked: hasAxis("horizontal")
                        onClicked: boardCatalog.setAxis(catalogList.currentIndex, "horizontal", checked)
                    }
                    CheckBox {
                        text: qsTr("Vertical")
                        checked: hasAxis("vertical")
                        onClicked: boardCatalog.setAxis(catalogList.currentIndex, "vertical", checked)
                    }
                    CheckBox {
                        text: qsTr("Diagonal down")
                        checked: hasAxis("diagonal_down")
                        onClicked: boardCatalog.setAxis(catalogList.currentIndex, "diagonal_down", checked)
                    }
                    CheckBox {
                        text: qsTr("Diagonal up")
                        checked: hasAxis("diagonal_up")
                        onClicked: boardCatalog.setAxis(catalogList.currentIndex, "diagonal_up", checked)
                    }
                    Label { text: qsTr("Par time"); color: "#8d929c" }
                    TextField {
                        text: formatTime(currentBoard.parSeconds || 0)
                        Layout.fillWidth: true
                        onEditingFinished: {
                            const seconds = parseTime(text)
                            if (!boardCatalog.setBoardProperty(
                                    catalogList.currentIndex, "par_seconds", seconds))
                                window.statusMessage = boardCatalog.errorString
                        }
                    }
                    Label { text: qsTr("Base points"); color: "#8d929c" }
                    SpinBox {
                        from: 1
                        to: 65535
                        value: currentBoard.basePoints || 1
                        editable: true
                        Layout.fillWidth: true
                        onValueModified: boardCatalog.setBoardProperty(
                            catalogList.currentIndex, "base_points", value)
                    }
                    CheckBox {
                        text: qsTr("Approved for two players")
                        checked: currentBoard.twoPlayer || false
                        onClicked: boardCatalog.setBoardProperty(
                            catalogList.currentIndex, "two_player", checked)
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: "#343840" }
                    Label { text: qsTr("PROJECT HOLE GRID"); color: "#aeb4c0"; font.bold: true }
                    Label {
                        text: qsTr("%1×%2 target-independent cells")
                              .arg(boardCatalog.projectWidth)
                              .arg(boardCatalog.projectHeight)
                        color: "#f1f2f4"
                    }
                    Label {
                        text: qsTr("Use Peg or Hole in Design. Right-click a cell to remove shared geometry.")
                        color: "#8d929c"
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: "#343840" }
                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: qsTr("BOARD ANALYSIS")
                            color: "#aeb4c0"
                            font.bold: true
                        }
                        Item { Layout.fillWidth: true }
                        BusyIndicator {
                            running: boardCatalog.analysisRunning
                            visible: running
                            Layout.preferredWidth: 28
                            Layout.preferredHeight: 28
                        }
                    }
                    Button {
                        text: boardCatalog.analysisRunning
                              ? qsTr("Analyzing…") : qsTr("Analyze with gameplay core")
                        enabled: currentBoard.id !== undefined && !boardCatalog.analysisRunning
                        Layout.fillWidth: true
                        onClicked: {
                            if (!boardCatalog.analyzeBoard(catalogList.currentIndex))
                                window.statusMessage = boardCatalog.errorString
                        }
                    }
                    Label {
                        visible: boardAnalysis.status !== undefined
                        text: boardAnalysis.status === "running"
                              ? qsTr("Searching an immutable board snapshot…")
                              : boardAnalysis.status === "solved"
                                ? qsTr("✓ One-peg solution found")
                                : boardAnalysis.status === "bounded"
                                  ? qsTr("△ State limit reached")
                                  : boardAnalysis.status === "invalid"
                                    ? qsTr("✕ Board cannot be analyzed")
                                    : qsTr("✕ No one-peg solution")
                        color: boardAnalysis.status === "solved" ? "#67d391"
                               : boardAnalysis.status === "running" ? "#c7cad1" : "#e4bd69"
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    GridLayout {
                        visible: boardAnalysis.openingMoves !== undefined
                        columns: 2
                        columnSpacing: 10
                        rowSpacing: 4
                        Layout.fillWidth: true

                        Label { text: qsTr("Opening moves"); color: "#8d929c" }
                        Label { text: boardAnalysis.openingMoves ?? "—"; color: "#f1f2f4" }
                        Label { text: qsTr("Solution moves"); color: "#8d929c" }
                        Label {
                            text: boardAnalysis.solutionMoves >= 0
                                  ? boardAnalysis.solutionMoves : "—"
                            color: "#f1f2f4"
                        }
                        Label { text: qsTr("States explored"); color: "#8d929c" }
                        Label { text: boardAnalysis.exploredStates ?? "—"; color: "#f1f2f4" }
                        Label { text: qsTr("Peak branching"); color: "#8d929c" }
                        Label { text: boardAnalysis.peakBranching ?? "—"; color: "#f1f2f4" }
                        Label { text: qsTr("Longest forced run"); color: "#8d929c" }
                        Label { text: boardAnalysis.longestForcedRun ?? "—"; color: "#f1f2f4" }
                    }
                    Rectangle { Layout.fillWidth: true; height: 1; color: "#343840" }
                    Label { text: qsTr("TARGET FIT"); color: "#aeb4c0"; font.bold: true }
                    ComboBox {
                        model: [qsTr("One-player HUD"), qsTr("Two-player HUD")]
                        currentIndex: window.targetTwoPlayer ? 1 : 0
                        Layout.fillWidth: true
                        onActivated: {
                            window.targetTwoPlayer = currentIndex === 1
                            window.updateTargetFit()
                        }
                    }
                    Label {
                        text: targetFit.fits
                              ? qsTr("✓ Fits with %1 HUD").arg(targetFit.placement)
                              : qsTr("✕ Does not fit any allowed HUD placement")
                        color: targetFit.fits ? "#67d391" : "#e47b7b"
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    GridLayout {
                        columns: 2
                        columnSpacing: 10
                        rowSpacing: 4
                        Layout.fillWidth: true

                        Label { text: qsTr("Profile"); color: "#8d929c" }
                        Label {
                            text: targetProfile.displayName || "—"
                            color: "#f1f2f4"
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        Label { text: qsTr("Profile status"); color: "#8d929c" }
                        Label {
                            text: targetProfile.status || "—"
                            color: targetProfile.status === "supported" ? "#67d391" : "#e4bd69"
                        }
                        Label { text: qsTr("Rendered board"); color: "#8d929c" }
                        Label {
                            text: targetFit.renderedWidth !== undefined
                                  ? qsTr("%1×%2 cells")
                                    .arg(targetFit.renderedWidth)
                                    .arg(targetFit.renderedHeight)
                                  : "—"
                            color: "#f1f2f4"
                        }
                        Label { text: qsTr("With margin"); color: "#8d929c" }
                        Label {
                            text: targetFit.requiredWidth !== undefined
                                  ? qsTr("%1×%2 cells")
                                    .arg(targetFit.requiredWidth)
                                    .arg(targetFit.requiredHeight)
                                  : "—"
                            color: "#f1f2f4"
                        }
                        Label { text: qsTr("Available area"); color: "#8d929c" }
                        Label {
                            text: targetFit.fits
                                  ? qsTr("%1×%2 cells")
                                    .arg(targetFit.availableWidth)
                                    .arg(targetFit.availableHeight)
                                  : qsTr("up to %1×%2")
                                    .arg(targetFit.widestArea || 0)
                                    .arg(targetFit.tallestArea || 0)
                            color: "#f1f2f4"
                        }
                        Label { text: qsTr("Screen"); color: "#8d929c" }
                        Label {
                            text: targetProfile.screenColumns !== undefined
                                  ? qsTr("%1×%2 cells at %3×%4 px")
                                    .arg(targetProfile.screenColumns)
                                    .arg(targetProfile.screenRows)
                                    .arg(targetProfile.cellWidth)
                                    .arg(targetProfile.cellHeight)
                                  : "—"
                            color: "#f1f2f4"
                        }
                    }
                    Label {
                        text: targetProfile.assetFormats
                              ? qsTr("Assets: %1").arg(targetProfile.assetFormats.join(", "))
                              : ""
                        color: "#8d929c"
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                    Label {
                        text: targetProfile.compilerStrategy
                              ? qsTr("Compiler: %1").arg(targetProfile.compilerStrategy)
                              : ""
                        color: "#747a86"
                        font.family: "monospace"
                        wrapMode: Text.WrapAnywhere
                        Layout.fillWidth: true
                    }
                    Button {
                        text: qsTr("Show in Painter target details")
                        enabled: currentBoard.id !== undefined && targetProfiles.valid
                        Layout.fillWidth: true
                        onClicked: {
                            window.workspaceMode = "design"
                            window.designMode = "painter"
                            window.targetDetailsCollapsed = false
                            window.updateTargetFit()
                        }
                    }
                    Label {
                        visible: !targetProfiles.valid
                        text: targetProfiles.errorString
                        color: "#e47b7b"
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }
        }
    }
}
