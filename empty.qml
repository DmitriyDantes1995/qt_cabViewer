pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: root
    width: 1920
    height: 1080
    transformOrigin: Item.TopLeft
    property point documentOffset: Qt.point(0, 0)
    property real documentWidth: 1920
    property real documentHeight: 1080
    property url backgroundSource: ""
    property var backgroundGeometry: null
    property real backgroundOpacity: 1
    signal backgroundLoadFailed(string source)
    property var markers: []
    property bool operatorView: false
    property bool previewing: false
    property color markerColor: palette.link

    Item {
        id: selection
        objectName: "selectionFrame"
        opacity: root.previewing ? 0 : 1
        enabled: false
        visible: false
        z: 10001
        readonly property real pixel: 1 / root.scale

        // Keep both strokes outside the instrument so lamps retain their true colors.
        Rectangle {
            anchors.fill: parent
            anchors.margins: -8 * selection.pixel
            color: "transparent"
            radius: 6 * selection.pixel
            border.color: "#101820"
            border.width: 5 * selection.pixel
            border.pixelAligned: false

            Rectangle {
                anchors.fill: parent
                anchors.margins: selection.pixel
                color: "transparent"
                radius: parent.radius - selection.pixel
                border.color: "#ffea35"
                border.width: 3 * selection.pixel
                border.pixelAligned: false
            }
        }
    }
    Repeater {
        model: root.markers
        Rectangle {
            id: marker
            visible: !root.previewing
            required property var modelData
            x: modelData.rect.x - 1
            y: modelData.rect.y - 1
            width: modelData.rect.width + 2
            height: modelData.rect.height + 2
            z: 10000
            radius: 3 / root.scale
            color: modelData.write ? "#1affb441" : "transparent"
            border.width: (modelData.write ? 2 : 1) / root.scale
            border.color: modelData.write ? "#ffbd5b" : root.markerColor
            Rectangle {
                visible: marker.modelData.write
                width: 7 / root.scale
                height: width
                radius: width / 2
                color: "#ffbd5b"
                border.color: "#493014"
                border.width: 1 / root.scale
                x: parent.width - width / 2
                y: -height / 2
            }
            enabled: false
        }
    }

    Rectangle {
        x: root.documentOffset.x
        y: root.documentOffset.y
        width: root.documentWidth
        height: root.documentHeight
        z: 0
        visible: !root.operatorView
        color: "#111a21"

        gradient: Gradient {
            GradientStop { position: 0.0; color: "#24323c" }
            GradientStop { position: 1.0; color: "#111a21" }
        }
    }

    // Runtime z values are local to this container. The complete scene-object
    // subtree is always painted after the background, including negative z.
    Item {
        id: document
        objectName: "sceneDocument"
        x: root.documentOffset.x
        y: root.documentOffset.y
        width: root.documentWidth
        height: root.documentHeight
        z: 1
        Image {
            objectName: "backgroundImage"
            source: root.backgroundSource
            x: root.backgroundGeometry ? root.backgroundGeometry.x : 0
            y: root.backgroundGeometry ? root.backgroundGeometry.y : 0
            width: root.backgroundGeometry ? root.backgroundGeometry.width : 0
            height: root.backgroundGeometry ? root.backgroundGeometry.height : 0
            opacity: root.backgroundOpacity
            fillMode: Image.Stretch
            transformOrigin: Item.TopLeft
            onStatusChanged: if (status === Image.Error) root.backgroundLoadFailed(String(source))
        }
        Item {
            objectName: "sceneContent"
            anchors.fill: parent
            z: 1
        }
    }
}
