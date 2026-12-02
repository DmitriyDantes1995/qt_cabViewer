import QtQuick 2.15
import QtMultimedia

Item {
    id: root
    objectName: "externalWindowCaptureLayer"

    property var targetItem: null
    property var excludedWindowTitles: []
    property string targetWindowTitle: targetItem
                                       ? String(targetItem.targetWindowTitle || "")
                                       : ""
    property string fitMode: targetItem
                             ? String(targetItem.fitMode || "fit")
                             : "fit"
    property string captureState: "noSignal"
    property string captureError: ""
    property string currentWindowDescription: ""
    property string lastLoggedError: ""
    readonly property bool english: /^en(?:[-_]|$)/i.test(Qt.uiLanguage)

    anchors.fill: parent
    clip: true
    z: 1000

    function normalizedTitle(value) {
        return String(value || "").trim().toLowerCase()
    }

    function isExcludedWindow(description) {
        var normalized = normalizedTitle(description)
        if (normalized === "")
            return true

        for (var i = 0; i < excludedWindowTitles.length; ++i) {
            if (normalized === normalizedTitle(excludedWindowTitles[i]))
                return true
        }

        return normalized.indexOf("cabina viewer") !== -1
                || normalized.indexOf("binding editor") !== -1
                || normalized.indexOf("inspector -") === 0
                || normalized.indexOf("controlpanelconstructor") !== -1
                || normalized.indexOf("constructor") !== -1
                || normalized.indexOf("конструктор") !== -1
                || normalized.indexOf("первое окно") !== -1
                || normalized.indexOf("переключение между окнами") !== -1
    }

    function stopCapture(nextState) {
        if (windowCapture.active)
            windowCapture.stop()
        currentWindowDescription = ""
        captureState = nextState || "noSignal"
    }

    function findAndConnect() {
        var requestedTitle = normalizedTitle(targetWindowTitle)
        if (requestedTitle === "") {
            captureError = ""
            stopCapture("noSignal")
            return
        }

        var windows = windowCapture.capturableWindows()
        var match = null
        for (var i = 0; i < windows.length; ++i) {
            var candidate = windows[i]
            if (!candidate || !candidate.isValid)
                continue
            var description = String(candidate.description || "")
            if (isExcludedWindow(description))
                continue
            if (normalizedTitle(description).indexOf(requestedTitle) !== -1) {
                match = candidate
                break
            }
        }

        if (!match) {
            captureError = ""
            stopCapture("noSignal")
            return
        }

        var description = String(match.description || "")
        if (windowCapture.active
                && windowCapture.window.isValid
                && currentWindowDescription === description) {
            return
        }

        if (windowCapture.active)
            windowCapture.stop()
        captureError = ""
        captureState = "connecting"
        currentWindowDescription = description
        windowCapture.window = match
        windowCapture.start()
    }

    onTargetWindowTitleChanged: {
        stopCapture("noSignal")
        Qt.callLater(findAndConnect)
    }

    Component.onCompleted: findAndConnect()
    Component.onDestruction: windowCapture.stop()

    Rectangle {
        anchors.fill: parent
        color: "black"
    }

    VideoOutput {
        id: videoOutput
        anchors.fill: parent
        visible: root.captureState === "streaming"
        fillMode: root.fitMode === "crop"
                  ? VideoOutput.PreserveAspectCrop
                  : (root.fitMode === "stretch"
                     ? VideoOutput.Stretch
                     : VideoOutput.PreserveAspectFit)
    }

    CaptureSession {
        windowCapture: windowCapture
        videoOutput: videoOutput
    }

    WindowCapture {
        id: windowCapture

        onActiveChanged: {
            if (active && root.captureState !== "streaming")
                root.captureState = "connecting"
            else if (!active && root.captureState !== "error")
                root.captureState = "noSignal"
        }

        onErrorOccurred: function(error, errorString) {
            root.captureError = errorString || "Ошибка захвата окна"
            root.captureState = "error"
            if (root.captureError !== root.lastLoggedError) {
                console.warn("Window capture:", root.captureError)
                root.lastLoggedError = root.captureError
            }
        }
    }

    Connections {
        target: videoOutput.videoSink

        function onVideoFrameChanged() {
            if (windowCapture.active) {
                root.captureError = ""
                root.captureState = "streaming"
            }
        }
    }

    Text {
        objectName: "captureStatusText"
        anchors.centerIn: parent
        width: Math.max(0, parent.width - 20)
        visible: root.captureState !== "streaming"
        text: root.captureState === "connecting"
              ? (root.english ? "CONNECTING" : "ПОДКЛЮЧЕНИЕ")
              : (root.captureState === "error"
                 ? (root.english ? "CAPTURE ERROR" : "ОШИБКА ЗАХВАТА")
                 : (root.english ? "NO SIGNAL" : "НЕТ СИГНАЛА"))
        color: root.captureState === "error" ? "#ff8080" : "#d8d8d8"
        font.family: "Arial"
        font.bold: true
        font.pixelSize: Math.max(10, Math.min(24, parent.height / 7))
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.WordWrap
    }

    Timer {
        interval: 1000
        repeat: true
        running: root.visible
        onTriggered: root.findAndConnect()
    }
}
