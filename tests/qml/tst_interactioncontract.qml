import QtQuick 2.15
import QtTest 1.15
import "../../../ComponentLibrary/elements/Controls/simple/Tumblers/2Position/Yellow_Tumb" as TwoPosition
import "../../../ComponentLibrary/elements/Controls/simple/Tumblers/3Position/GraySquareTumbler3Position" as MultiPosition
import "../../../ComponentLibrary/elements/Controls/simple/Buttons/simple_btn" as Buttons
import "../../../ComponentLibrary/elements/Controls/simple/Buttons/red_btn" as RedButtons
import "../../../ComponentLibrary/elements/Controls/simple/Buttons/Brown_btn" as BrownButtons
import "../../../ComponentLibrary/elements/Controls/simple/Tumblers/2Position/Blue_Tumb" as BlueTumblers
import "../../../ComponentLibrary/elements/Controls/simple/Tumblers/2Position/GrayTumbler2Position" as GrayTumblers
import "../../../ComponentLibrary/elements/Controls/simple/Tumblers/2Position/StandardTumbler2Position" as StandardTumblers
import "../../../ComponentLibrary/elements/Controls/simple/Tumblers/4Position/FourDirectionTumbler4Position" as FourPosition

TestCase {
    id: testCase
    name: "InteractionContract"
    when: windowShown
    width: 500
    height: 300
    property var controlPanel: panelLoader.item

    TwoPosition.CustomTumbler_Yellow_2pos {
        id: twoPosition
        runtimeMode: true
    }

    MultiPosition.GraySquareTumbler3Position {
        id: multiPosition
        x: 150
        runtimeMode: true
    }

    Buttons.Simple_btn {
        id: momentaryButton
        x: 300
        runtimeMode: true
    }

    RedButtons.Red_btn { id: redButton; runtimeMode: true }
    BrownButtons.Brown_btn { id: brownButton; runtimeMode: true }
    BlueTumblers.CustomTumbler_Blue_2pos {
        id: blueTumbler
        runtimeMode: true
    }
    GrayTumblers.GrayTumbler2Position {
        id: grayTumbler
        runtimeMode: true
    }
    StandardTumblers.StandardTumbler2Position {
        id: standardTumbler
        runtimeMode: true
    }
    FourPosition.FourDirectionTumbler4Position {
        id: fourPosition
        runtimeMode: true
    }
    Loader {
        id: panelLoader
        source: "../../../ComponentLibrary/elements/Controls/Panels/circle_pribor_1.qml"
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
        multiPosition.pos = 0
        momentaryButton.oN = 0
        twoPositionSpy.clear()
        multiPositionSpy.clear()
        buttonSpy.clear()
        genericSpy.clear()
    }

    function test_programmaticUpdatesStaySilent() {
        twoPosition.setCustomProperty("oN", 1)
        multiPosition.setCustomProperty("pos", 2)
        momentaryButton.setCustomProperty("oN", 1)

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
        multiPosition.advancePositionFromUser()

        compare(multiPosition.pos, 1)
        compare(multiPositionSpy.count, 1)
        compare(multiPositionSpy.signalArguments[0][0], "pos")
        compare(multiPositionSpy.signalArguments[0][1], 1)
    }

    function test_momentaryButtonGesture() {
        verify(momentaryButton.width > 0 && momentaryButton.height > 0)
        compare(momentaryButton.runtimeMode, true)
        momentaryButton.setPressedFromUser(true)
        compare(momentaryButton.oN, 1)
        compare(buttonSpy.count, 1)
        compare(buttonSpy.signalArguments[0][0], "oN")
        compare(buttonSpy.signalArguments[0][1], 1)

        momentaryButton.setPressedFromUser(false)
        compare(momentaryButton.oN, 0)
        compare(buttonSpy.count, 2)
        compare(buttonSpy.signalArguments[1][0], "oN")
        compare(buttonSpy.signalArguments[1][1], 0)
    }

    function verifyTwoPositionControl(control) {
        control.oN = 0
        genericSpy.target = control
        genericSpy.signalName = "userPropertyChanged"
        genericSpy.clear()

        control.toggleFromUser()
        compare(control.oN, 1)
        compare(genericSpy.count, 1)
        compare(genericSpy.signalArguments[0][0], "oN")
        compare(genericSpy.signalArguments[0][1], 1)

        control.toggleFromUser()
        compare(control.oN, 0)
        compare(genericSpy.count, 2)
        compare(genericSpy.signalArguments[1][1], 0)
    }

    function test_additionalTwoPositionControls() {
        verifyTwoPositionControl(brownButton)
        verifyTwoPositionControl(blueTumbler)
        verifyTwoPositionControl(grayTumbler)
        verifyTwoPositionControl(standardTumbler)
    }

    function test_redMomentaryButton() {
        redButton.oN = 0
        genericSpy.target = redButton
        genericSpy.signalName = "userPropertyChanged"
        genericSpy.clear()

        redButton.setPressedFromUser(true)
        redButton.setPressedFromUser(false)

        compare(genericSpy.count, 2)
        compare(genericSpy.signalArguments[0][0], "oN")
        compare(genericSpy.signalArguments[0][1], 1)
        compare(genericSpy.signalArguments[1][0], "oN")
        compare(genericSpy.signalArguments[1][1], 0)
    }

    function test_fourPositionControl() {
        fourPosition.pos = 0
        genericSpy.target = fourPosition
        genericSpy.signalName = "userPropertyChanged"
        genericSpy.clear()

        for (var expected = 1; expected <= 4; expected++)
            fourPosition.advancePositionFromUser()

        compare(fourPosition.pos, 0)
        compare(genericSpy.count, 4)
        compare(genericSpy.signalArguments[2][0], "pos")
        compare(genericSpy.signalArguments[2][1], 3)
        compare(genericSpy.signalArguments[3][0], "pos")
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
        var properties = ["oN", "pos", "oN", "oN", "oN", "oN", "oN",
                          "oN", "pos"]
        for (var index = 0; index < controls.length; index++)
            compare(controls[index].propertySchema[properties[index]].access,
                    "readWrite")

        compare(controlPanel.propertySchema.control_tumb_3pos.access,
                "readWrite")
        compare(controlPanel.propertySchema.control_tumb_Blue_2pos.access,
                "readWrite")
    }
}
