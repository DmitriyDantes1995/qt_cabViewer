import QtQuick

Item {
    id: root
    width: 1920
    height: 1080
    transformOrigin: Item.TopLeft
    property real documentWidth: 1920
    property real documentHeight: 1080
    property url backgroundSource: ""
    property var backgroundGeometry: null
    property real backgroundOpacity: 1
    signal backgroundLoadFailed(string source)
    property var markers: []
    property bool operatorView: false
    property color selectionColor: palette.link

    Rectangle {
        objectName: "selectionFrame"
        enabled: false
        visible: false
        z: 10001
        color: Qt.rgba(root.selectionColor.r, root.selectionColor.g, root.selectionColor.b, 0.08)
        border.color: root.selectionColor
        border.width: 2 / root.scale
        radius: 3 / root.scale
    }
    Repeater {
        model: root.markers
        Rectangle {
            required property var modelData
            x: modelData.rect.x - 1
            y: modelData.rect.y - 1
            width: modelData.rect.width + 2
            height: modelData.rect.height + 2
            z: 10000
            radius: 3 / root.scale
            color: modelData.write ? "#1affb441" : "transparent"
            border.width: (modelData.write ? 2 : 1) / root.scale
            border.color: modelData.write ? "#ffbd5b" : root.selectionColor
            Rectangle {
                visible: modelData.write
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
