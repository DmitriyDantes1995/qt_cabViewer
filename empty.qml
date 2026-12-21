import QtQuick 2.15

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
    Repeater {
        model: root.markers
        Rectangle {
            required property var modelData
            x: modelData.rect.x - 1
            y: modelData.rect.y - 1
            width: modelData.rect.width + 2
            height: modelData.rect.height + 2
            z: 10000
            color: "transparent"
            border.width: 1.6 / root.scale
            border.color: modelData.write ? "#ffc17d" : "#7adbe0"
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
