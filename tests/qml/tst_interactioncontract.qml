import QtQuick 2.15
import QtTest 1.15
import "../../../../WorkSpaceLibGit/WorkspaceLibrary/ComponentLibrary/elements/Controls/simple/Tumblers/2Position/Yellow_Tumb" as TwoPosition
import "../../../../WorkSpaceLibGit/WorkspaceLibrary/ComponentLibrary/elements/Controls/simple/Tumblers/MultiPositionToggle" as MultiPosition
import "../../../../WorkSpaceLibGit/WorkspaceLibrary/ComponentLibrary/elements/Controls/simple/Buttons/RoundButton" as Buttons
import "../../../../WorkSpaceLibGit/WorkspaceLibrary/ComponentLibrary/elements/Controls/simple/Tumblers/2Position/Blue_Tumb" as BlueTumblers
import "../../../../WorkSpaceLibGit/WorkspaceLibrary/ComponentLibrary/elements/Controls/simple/Tumblers/2Position/UniversalToggleSwitch" as Tumblers
import "../../../../WorkSpaceLibGit/WorkspaceLibrary/ComponentLibrary/elements/Controls/simple/Tumblers/2Position/StandardTumbler2Position" as StandardTumblers

TestCase {
    id: testCase
    name: "InteractionContract"
    visible: true
    when: windowShown
    width: 500
    height: 300
    property var controlPanel: panelLoader.item

    TwoPosition.CustomTumbler_Yellow_2pos { id: twoPosition; runtimeMode: true }
    MultiPosition.MultiPositionToggle { id: multiPosition; x: 100; runtimeMode: true }
    Buttons.RoundButton { id: momentaryButton; x: 200; runtimeMode: true }
    Buttons.RoundButton { id: redButton; x: 300; appearance: "red"; runtimeMode: true }
    Buttons.RoundButton { id: brownButton; x: 400; appearance: "brownRound"; runtimeMode: true }
    BlueTumblers.CustomTumbler_Blue_2pos { id: blueTumbler; y: 145; runtimeMode: true }
    Tumblers.UniversalToggleSwitch { id: grayTumbler; x: 100; y: 145; appearance: "metal"; runtimeMode: true }
    StandardTumblers.StandardTumbler2Position { id: standardTumbler; x: 200; y: 145; runtimeMode: true }
    MultiPosition.MultiPositionToggle { id: fourPosition; x: 300; y: 145; appearance: "classicFour"; runtimeMode: true }
    Loader {
        id: panelLoader
        x: 500
        source: "../../../../WorkSpaceLibGit/WorkspaceLibrary/ComponentLibrary/elements/Controls/Panels/circle_pribor_1.qml"
        onLoaded: item.runtimeMode = true
    }

    SignalSpy {
        id: twoPositionSpy
        target: twoPosition
        signalName: "userPropertyChanged"
    }

    SignalSpy { id: genericSpy }

    SignalSpy {
        id: multiPositionSpy
        target: multiPosition
        signalName: "userPropertyChanged"
    }

    SignalSpy {
        id: buttonSpy
        target: momentaryButton
        signalName: "userPropertyChanged"
    }

    function init() {
        twoPosition.oN = 0
        multiPosition.value = 0
        momentaryButton.value = 0
        twoPositionSpy.clear()
        multiPositionSpy.clear()
        buttonSpy.clear()
        genericSpy.clear()
    }

    function test_programmaticUpdatesStaySilent() {
        twoPosition.setCustomProperty("oN", 1)
        multiPosition.setCustomProperty("value", 2)
        momentaryButton.setCustomProperty("value", 1)

        compare(twoPositionSpy.count, 0)
        compare(multiPositionSpy.count, 0)
        compare(buttonSpy.count, 0)
    }

    function test_twoPositionGesture() {
        verify(twoPosition.width > 0 && twoPosition.height > 0)
        compare(twoPosition.runtimeMode, true)
        twoPosition.toggleFromUser()

        compare(twoPosition.oN, 1)
        compare(twoPositionSpy.count, 1)
        compare(twoPositionSpy.signalArguments[0][0], "oN")
        compare(twoPositionSpy.signalArguments[0][1], 1)
    }

    function test_multiPositionGesture() {
        verify(multiPosition.width > 0 && multiPosition.height > 0)
        compare(multiPosition.runtimeMode, true)
        selectDetent(multiPosition, 1)

        compare(multiPosition.value, 1)
        compare(multiPositionSpy.count, 1)
        compare(multiPositionSpy.signalArguments[0][0], "value")
        compare(multiPositionSpy.signalArguments[0][1], 1)
    }

    function test_momentaryButtonGesture() {
        verify(momentaryButton.width > 0 && momentaryButton.height > 0)
        compare(momentaryButton.runtimeMode, true)
        mousePress(momentaryButton)
        compare(momentaryButton.value, 1)
        compare(buttonSpy.count, 1)
        compare(buttonSpy.signalArguments[0][0], "value")
        compare(buttonSpy.signalArguments[0][1], 1)

        mouseRelease(momentaryButton)
        compare(momentaryButton.value, 0)
        compare(buttonSpy.count, 2)
        compare(buttonSpy.signalArguments[1][0], "value")
        compare(buttonSpy.signalArguments[1][1], 0)
    }

    function verifyTwoPositionControl(control) {
        control.value = 0
        genericSpy.target = control
        genericSpy.signalName = "userPropertyChanged"
        genericSpy.clear()

        control.toggleFromUser()
        compare(control.value, 1)
        compare(genericSpy.count, 1)
        compare(genericSpy.signalArguments[0][0], control.valuePropertyName)
        compare(genericSpy.signalArguments[0][1], 1)

        control.toggleFromUser()
        compare(control.value, 0)
        compare(genericSpy.count, 2)
        compare(genericSpy.signalArguments[1][1], 0)
    }

    function test_additionalTwoPositionControls() {
        verifyTwoPositionControl(blueTumbler)
        verifyTwoPositionControl(grayTumbler)
        verifyTwoPositionControl(standardTumbler)
    }

    function test_coloredButtons() {
        for (const control of [redButton, brownButton]) {
            control.value = 0
            genericSpy.target = control
            genericSpy.signalName = "userPropertyChanged"
            genericSpy.clear()
            mousePress(control)
            compare(control.value, 1)
            mouseRelease(control)
            compare(control.value, 0)
            compare(genericSpy.count, 2)
            compare(genericSpy.signalArguments[0][0], "value")
            compare(genericSpy.signalArguments[0][1], 1)
            compare(genericSpy.signalArguments[1][1], 0)
        }
    }

    function selectDetent(control, index) {
        const angle = control.angles[index] * Math.PI / 180
        const radius = Math.min(control.width, control.height) * 0.4
        mouseClick(control, control.width / 2 + Math.sin(angle) * radius,
                   control.height / 2 - Math.cos(angle) * radius)
    }

    function test_fourPositionControl() {
        fourPosition.value = 0
        genericSpy.target = fourPosition
        genericSpy.signalName = "userPropertyChanged"
        genericSpy.clear()
        for (const index of [1, 2, 3, 0])
            selectDetent(fourPosition, index)

        compare(fourPosition.value, 0)
        compare(genericSpy.count, 4)
        compare(genericSpy.signalArguments[2][0], "value")
        compare(genericSpy.signalArguments[2][1], 3)
        compare(genericSpy.signalArguments[3][0], "value")
        compare(genericSpy.signalArguments[3][1], 0)
    }

    function test_compositePanelControls() {
        controlPanel.control_tumb_3pos = 0
        controlPanel.control_tumb_Blue_2pos = 0
        genericSpy.target = controlPanel
        genericSpy.signalName = "userPropertyChanged"
        genericSpy.clear()

        controlPanel.advanceMainSwitchFromUser()
        controlPanel.toggleBlueSwitchFromUser()

        compare(genericSpy.count, 2)
        compare(genericSpy.signalArguments[0][0], "control_tumb_3pos")
        compare(genericSpy.signalArguments[0][1], 1)
        compare(genericSpy.signalArguments[1][0], "control_tumb_Blue_2pos")
        compare(genericSpy.signalArguments[1][1], 1)
    }

    function test_migratedAccessMetadata() {
        var controls = [twoPosition, multiPosition, momentaryButton,
                        redButton, brownButton, blueTumbler, grayTumbler,
                        standardTumbler, fourPosition]
        var properties = ["oN", "value", "value", "value", "value", "oN", "value", "oN", "value"]
        for (var index = 0; index < controls.length; index++)
            compare(controls[index].propertySchema[properties[index]].access,
                    "readWrite")

        compare(controlPanel.propertySchema.control_tumb_3pos.access,
                "readWrite")
        compare(controlPanel.propertySchema.control_tumb_Blue_2pos.access,
                "readWrite")
    }
}
