import QtQuick 2.15

Rectangle {
    id: screen
    objectName: "displayKeyTest"
    required property Item targetItem
    required property QtObject hostView
    readonly property bool signalsOnly: hostView && hostView.signalsOnly
    readonly property bool mfd: targetItem && targetItem.my_type === "Su30Mfd"
    readonly property var names: mfd ? targetItem.buttonNames : ["brightnessMinus", "brightnessPlus", "feButton"]
    readonly property bool english: /^en/i.test(Qt.uiLanguage)
    property var releasedKeys: []
    property string lastKey: ""
    readonly property int count: releasedKeys.length
    anchors.fill: parent
    color: "#081a20"

    readonly property bool automatic: targetItem && !targetItem.runtimeMode
    function clearHistory() {
        releasedKeys = []
        lastKey = ""
    }
    onAutomaticChanged: clearHistory()
    onSignalsOnlyChanged: clearHistory()

    // With no external window configured, use the same empty state as the live view.
    Loader {
        anchors.fill: parent
        active: screen.signalsOnly
        sourceComponent: ExternalWindowCaptureLayer {}
    }

    Column {
        visible: !screen.signalsOnly
        anchors.centerIn: parent
        spacing: screen.mfd ? 22 : 14
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: screen.automatic ? (screen.english ? "AUTO TEST" : "АВТОПРОГОН")
                                  : (screen.english ? "LOCAL KEY TEST" : "ТЕСТ КНОПОК")
            font.pixelSize: screen.mfd ? 24 : 34
            font.bold: true
            color: "#89c4c8"
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: screen.count + " / " + screen.names.length
            color: screen.count === screen.names.length ? "#84efae" : "#f2fbff"
            font.pixelSize: 56
        }
        Grid {
            anchors.horizontalCenter: parent.horizontalCenter
            columns: screen.mfd ? 7 : 3
            spacing: 5
            Repeater {
                model: screen.names
                Rectangle {
                    required property string modelData
                    required property int index
                    width: screen.mfd ? 41 : 88
                    height: screen.mfd ? 40 : 54
                    radius: 5
                    readonly property bool pressed: !!(screen.targetItem && screen.targetItem[modelData])
                    property bool held: false
                    onPressedChanged: {
                        if (screen.signalsOnly) return
                        if (pressed) {
                            held = true
                            screen.lastKey = modelData
                        } else if (held && screen.releasedKeys.indexOf(modelData) < 0) {
                            held = false
                            screen.releasedKeys = screen.releasedKeys.concat([modelData])
                        }
                    }
                    color: pressed ? "#ffbd68"
                         : screen.releasedKeys.indexOf(modelData) >= 0 ? "#65e2aa" : "#23404a"
                    Text {
                        anchors.centerIn: parent
                        text: screen.mfd ? (["↑", "↓", "←", "→"][Math.floor(parent.index / 7)]
                                            + (parent.index % 7 + 1)) : ["−", "+", "FE"][parent.index]
                        color: parent.color == "#23404a" ? "#d1e6eb" : "#0c2425"
                        font.pixelSize: screen.mfd ? 21 : 34
                    }
                }
            }
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            color: "#cfebec"
            font.pixelSize: screen.mfd ? 25 : 31
            text: screen.mfd ? (screen.lastKey || "—").toUpperCase()
                 : screen.targetItem ? "HDG " + Math.round(screen.targetItem.hdg) + "°    BARO "
                                      + Math.round(screen.targetItem.baro) + "°" : ""
        }
    }
}
