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
    property int resizeWidth: 1
    property int resizeHeight: 1
    property var legalOpeningMoves: []
    property bool showLegalMoves: true
    property var boardAnalysis: ({})
    property bool targetTwoPlayer: false
    property var targetProfile: ({})
    property var targetFit: ({})
    property var targetPreviewReport: ({})
    property int playtestPlayers: 1
    property bool issuesExpanded: true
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

    function openTargetPreview() {
        updateTargetFit()
        targetPreviewDialog.open()
    }

    function openPlaytest() {
        if (!playtest.startBoard(catalogList.currentIndex, playtestPlayers)) {
            statusMessage = playtest.errorString
            return
        }
        playtestDialog.open()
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
        resizeWidth = board.width
        resizeHeight = board.height
        legalOpeningMoves = boardCatalog.legalMoves(index)
        boardAnalysis = boardCatalog.analysisBoardIndex === index
                        ? boardCatalog.analysisResult : ({})
        updateTargetFit()
        boardCells.clear()
        for (let y = 0; y < board.rows.length; ++y) {
            const row = board.rows[y]
            for (let x = 0; x < row.length; ++x) {
                const value = row.charAt(x)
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

    onClosing: function(closeEvent) {
        if (!allowClose && boardCatalog.dirty) {
            closeEvent.accepted = false
            pendingAction = "exit"
            unsavedDialog.open()
        }
    }

    Component.onCompleted: {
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

    Dialog {
        id: playtestDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(window.width - 60, 940)
        height: Math.min(window.height - 50, 720)
        modal: true
        title: qsTr("Shared-core playtest — %1").arg(playtest.boardId)
        closePolicy: Popup.CloseOnEscape
        onClosed: playtest.pause()

        property real cellPitch: Math.max(
            24,
            Math.min(
                70,
                (playtestBoard.width - 60) / Math.max(1, playtest.width),
                (playtestBoard.height - 60) / Math.max(1, playtest.height)))
        property real cellSize: cellPitch * 0.68

        contentItem: ColumnLayout {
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
                    columnSpacing: playtestDialog.cellPitch - playtestDialog.cellSize
                    rowSpacing: playtestDialog.cellPitch - playtestDialog.cellSize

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
                            width: playtestDialog.cellSize
                            height: playtestDialog.cellSize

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
                Button { text: qsTr("Close"); onClicked: playtestDialog.close() }
            }
        }
    }

    Dialog {
        id: targetPreviewDialog
        parent: Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(window.width - 80, 820)
        height: Math.min(window.height - 70, 690)
        modal: true
        title: qsTr("Native target preview — %1").arg(currentBoard.id || "")
        closePolicy: Popup.CloseOnEscape

        contentItem: ColumnLayout {
            spacing: 10

            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: targetProfile.displayName || qsTr("No target selected")
                    color: "#f3c96b"
                    font.bold: true
                    font.pixelSize: 18
                }
                Label {
                    visible: targetPreviewReport.valid || false
                    text: qsTr("%1 • %2")
                          .arg(targetPreviewReport.skinName || "")
                          .arg(targetPreviewReport.twoPlayer
                               ? qsTr("two-player HUD") : qsTr("one-player HUD"))
                    color: "#aeb4c0"
                }
                Item { Layout.fillWidth: true }
                ComboBox {
                    model: [qsTr("One player"), qsTr("Two players")]
                    currentIndex: window.targetTwoPlayer ? 1 : 0
                    onActivated: {
                        window.targetTwoPlayer = currentIndex === 1
                        window.updateTargetFit()
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#08090b"
                border.color: "#343840"
                radius: 6

                Image {
                    anchors.fill: parent
                    anchors.margins: 16
                    visible: targetPreviewReport.valid || false
                    source: targetPreviewReport.imageDataUrl || ""
                    fillMode: Image.PreserveAspectFit
                    smooth: false
                    cache: false
                }

                Column {
                    anchors.centerIn: parent
                    width: parent.width - 60
                    visible: !(targetPreviewReport.valid || false)
                    spacing: 8
                    Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: qsTr("Native preview unavailable")
                        color: "#e4bd69"
                        font.bold: true
                    }
                    Label {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: targetPreview.errorString
                        color: "#aeb4c0"
                        wrapMode: Text.WordWrap
                    }
                }
            }

            Label {
                visible: targetPreviewReport.valid || false
                text: targetPreviewReport.artifactSummary || ""
                color: "#c7cad1"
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
                visible: targetPreviewReport.nativeWarnings
                         && targetPreviewReport.nativeWarnings.length > 0
                text: targetPreviewReport.nativeWarnings
                      ? targetPreviewReport.nativeWarnings.join("\n") : ""
                color: "#e4bd69"
                wrapMode: Text.WordWrap
                Layout.fillWidth: true
            }
            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: targetPreviewReport.valid
                          ? qsTr("Rendered at the TI's exact 256×192 output size.") : ""
                    color: "#747a86"
                    Layout.fillWidth: true
                }
                Button { text: qsTr("Close"); onClicked: targetPreviewDialog.close() }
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
            Action { text: qsTr("Catalog"); checkable: true; checked: true }
            Action { text: qsTr("Inspector"); checkable: true; checked: true }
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
            ToolButton { text: qsTr("Catalog") }
            ToolButton { text: qsTr("Design"); highlighted: true }
            ToolButton { text: qsTr("Test"); onClicked: window.openPlaytest() }
            ToolButton { text: qsTr("Targets"); onClicked: window.openTargetPreview() }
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
                onClicked: window.openPlaytest()
            }
        }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 1

        Rectangle {
            color: "#202329"
            Layout.preferredWidth: 230
            Layout.fillHeight: true

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 14
                spacing: 10

                Label {
                    text: qsTr("BOARD CATALOG")
                    color: "#aeb4c0"
                    font.bold: true
                    font.pixelSize: 12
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
            color: "#17191d"
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 20
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    Label {
                        text: currentBoard.id
                              ? currentBoard.id + " — " + titleCase(currentBoard.difficulty)
                                + " " + currentBoard.width + "×" + currentBoard.height
                              : qsTr("No board selected")
                        color: "#f1f2f4"
                        font.pixelSize: 22
                        font.bold: true
                    }
                    Item { Layout.fillWidth: true }
                    ToolButton {
                        text: qsTr("Occupied peg")
                        checkable: true
                        checked: currentTool === "peg"
                        onClicked: currentTool = "peg"
                    }
                    ToolButton {
                        text: qsTr("Empty hole")
                        checkable: true
                        checked: currentTool === "hole"
                        onClicked: currentTool = "hole"
                    }
                    ToolButton {
                        text: qsTr("Outside")
                        checkable: true
                        checked: currentTool === "outside"
                        onClicked: currentTool = "outside"
                    }
                    ToolButton {
                        text: qsTr("Legal moves (%1)").arg(legalOpeningMoves.length)
                        checkable: true
                        checked: window.showLegalMoves
                        onClicked: window.showLegalMoves = checked
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    color: "#111317"
                    border.color: "#31353d"
                    radius: 6

                    Rectangle {
                        anchors.centerIn: parent
                        width: Math.max(360, (currentBoard.width || 1) * 54
                                        + Math.max(0, (currentBoard.width || 1) - 1) * 24 + 80)
                        height: Math.max(300, (currentBoard.height || 1) * 54
                                         + Math.max(0, (currentBoard.height || 1) - 1) * 24 + 80)
                        radius: 28
                        color: "#8d5524"
                        border.width: 8
                        border.color: "#5c3218"

                        Canvas {
                            id: moveOverlay
                            anchors.fill: parent
                            z: 2
                            visible: window.showLegalMoves && window.legalOpeningMoves.length > 0

                            function centerX(x) {
                                const boardWidth = currentBoard.width || 1
                                const gridWidth = boardWidth * 54 + Math.max(0, boardWidth - 1) * 24
                                return (width - gridWidth) / 2 + x * 78 + 27
                            }

                            function centerY(y) {
                                const boardHeight = currentBoard.height || 1
                                const gridHeight = boardHeight * 54 + Math.max(0, boardHeight - 1) * 24
                                return (height - gridHeight) / 2 + y * 78 + 27
                            }

                            onPaint: {
                                const context = getContext("2d")
                                context.clearRect(0, 0, width, height)
                                context.lineWidth = 6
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

                                    const angle = Math.atan2(destinationY - sourceY, destinationX - sourceX)
                                    context.beginPath()
                                    context.moveTo(destinationX, destinationY)
                                    context.lineTo(
                                        destinationX - 16 * Math.cos(angle - Math.PI / 6),
                                        destinationY - 16 * Math.sin(angle - Math.PI / 6))
                                    context.lineTo(
                                        destinationX - 16 * Math.cos(angle + Math.PI / 6),
                                        destinationY - 16 * Math.sin(angle + Math.PI / 6))
                                    context.closePath()
                                    context.fill()
                                }
                                context.globalAlpha = 1.0
                            }

                            onWidthChanged: requestPaint()
                            onHeightChanged: requestPaint()
                        }

                        Grid {
                            anchors.centerIn: parent
                            z: 1
                            columns: currentBoard.width || 1
                            rowSpacing: 24
                            columnSpacing: 24

                            Repeater {
                                model: boardCells

                                Item {
                                    required property int index
                                    required property bool active
                                    required property bool occupied
                                    width: 54
                                    height: 54

                                    Rectangle {
                                        anchors.fill: parent
                                        radius: width / 2
                                        color: active ? (occupied ? "#5be5ea" : "#26150d") : "transparent"
                                        border.width: active ? (occupied ? 5 : 3) : 1
                                        border.color: active
                                                      ? (occupied ? "#d7ffff" : "#d19b58")
                                                      : "#4b4f58"

                                        Rectangle {
                                            visible: occupied
                                            x: 10
                                            y: 9
                                            width: 16
                                            height: 9
                                            radius: 5
                                            color: "#d7ffff"
                                            opacity: 0.75
                                        }
                                    }

                                    MouseArea {
                                        anchors.fill: parent
                                        enabled: currentBoard.id !== undefined
                                        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                                        onClicked: {
                                            const x = index % currentBoard.width
                                            const y = Math.floor(index / currentBoard.width)
                                            if (!boardCatalog.setCell(
                                                    catalogList.currentIndex,
                                                    x,
                                                    y,
                                                    currentTool)) {
                                                statusMessage = boardCatalog.errorString
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 42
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
                    Layout.preferredHeight: window.issuesExpanded ? 138 : 0
                    visible: Layout.preferredHeight > 0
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
        }

        Rectangle {
            color: "#202329"
            Layout.preferredWidth: 280
            Layout.fillHeight: true

            ScrollView {
                anchors.fill: parent
                contentWidth: availableWidth

                ColumnLayout {
                    width: parent.width
                    spacing: 12

                    Label { text: qsTr("BOARD PROPERTIES"); color: "#aeb4c0"; font.bold: true }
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
                    Label { text: qsTr("GRID TRANSFORMS"); color: "#aeb4c0"; font.bold: true }
                    GridLayout {
                        columns: 2
                        columnSpacing: 6
                        rowSpacing: 6
                        Layout.fillWidth: true

                        Button {
                            text: qsTr("↶ Rotate")
                            Layout.fillWidth: true
                            onClicked: {
                                if (!boardCatalog.rotateBoard(catalogList.currentIndex, false))
                                    window.statusMessage = boardCatalog.errorString
                            }
                        }
                        Button {
                            text: qsTr("Rotate ↷")
                            Layout.fillWidth: true
                            onClicked: {
                                if (!boardCatalog.rotateBoard(catalogList.currentIndex, true))
                                    window.statusMessage = boardCatalog.errorString
                            }
                        }
                        Button {
                            text: qsTr("Mirror ↔")
                            Layout.fillWidth: true
                            onClicked: {
                                if (!boardCatalog.mirrorBoard(catalogList.currentIndex, true))
                                    window.statusMessage = boardCatalog.errorString
                            }
                        }
                        Button {
                            text: qsTr("Mirror ↕")
                            Layout.fillWidth: true
                            onClicked: {
                                if (!boardCatalog.mirrorBoard(catalogList.currentIndex, false))
                                    window.statusMessage = boardCatalog.errorString
                            }
                        }
                        Button {
                            text: qsTr("Crop to content")
                            Layout.fillWidth: true
                            onClicked: {
                                if (!boardCatalog.cropBoard(catalogList.currentIndex))
                                    window.statusMessage = boardCatalog.errorString
                            }
                        }
                        Button {
                            text: qsTr("Pad by 1")
                            Layout.fillWidth: true
                            onClicked: {
                                if (!boardCatalog.padBoard(catalogList.currentIndex, 1))
                                    window.statusMessage = boardCatalog.errorString
                            }
                        }
                    }
                    Label { text: qsTr("Move content"); color: "#8d929c" }
                    RowLayout {
                        Layout.fillWidth: true
                        Item { Layout.fillWidth: true }
                        Button {
                            text: "←"
                            onClicked: boardCatalog.shiftBoard(catalogList.currentIndex, -1, 0)
                        }
                        Button {
                            text: "↑"
                            onClicked: boardCatalog.shiftBoard(catalogList.currentIndex, 0, -1)
                        }
                        Button {
                            text: "↓"
                            onClicked: boardCatalog.shiftBoard(catalogList.currentIndex, 0, 1)
                        }
                        Button {
                            text: "→"
                            onClicked: boardCatalog.shiftBoard(catalogList.currentIndex, 1, 0)
                        }
                        Item { Layout.fillWidth: true }
                    }
                    Label { text: qsTr("Centered resize"); color: "#8d929c" }
                    RowLayout {
                        Layout.fillWidth: true
                        SpinBox {
                            from: 1
                            to: 15
                            value: window.resizeWidth
                            editable: true
                            Layout.fillWidth: true
                            onValueModified: window.resizeWidth = value
                        }
                        Label { text: "×"; color: "#8d929c" }
                        SpinBox {
                            from: 1
                            to: 15
                            value: window.resizeHeight
                            editable: true
                            Layout.fillWidth: true
                            onValueModified: window.resizeHeight = value
                        }
                        Button {
                            text: qsTr("Apply")
                            onClicked: {
                                if (!boardCatalog.resizeBoard(
                                        catalogList.currentIndex,
                                        window.resizeWidth,
                                        window.resizeHeight))
                                    window.statusMessage = boardCatalog.errorString
                            }
                        }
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
                        text: qsTr("Open native target preview")
                        enabled: currentBoard.id !== undefined && targetProfiles.valid
                        Layout.fillWidth: true
                        onClicked: window.openTargetPreview()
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
