import QtQuick 2.15
import QtTest 1.15

TestCase {
    id: suite
    name: "Su30Controls"
    when: windowShown
    visible: true
    width: 500
    height: 400
    SignalSpy { id: spy; signalName: "userPropertyChanged" }

    function backend(name, properties) {
        var component = Qt.createComponent("../../../../WorkSpaceLibGit/WorkspaceLibrary/ComponentLibrary/common_qml/" + name + ".qml")
        compare(component.status, Component.Ready, component.errorString())
        var object = createTemporaryObject(component, suite, properties || {})
        verify(object !== null)
        object.x = 50; object.y = 50
        object.width = 120; object.height = 120
        object.runtimeMode = true
        spy.target = object; spy.clear()
        return object
    }
    function cleanup() { spy.target = null; spy.clear() }

    function test_momentary_release_and_disable_do_not_stick() {
        var button = backend("MomentaryButton")
        mousePress(button, 60, 60)
        compare(button.value, 1)
        compare(spy.signalArguments[0][0], "value")
        mouseRelease(button, 160, 60)
        compare(button.value, 0)
        compare(spy.count, 2)
        mousePress(button, 60, 60)
        button.runtimeMode = false
        compare(button.value, 0)
        compare(spy.count, 4)
        mouseRelease(button, 60, 60)
        compare(spy.count, 4)
    }
    function test_host_updates_are_silent_and_editor_blocks_mouse() {
        var toggle = backend("Toggle2Position")
        toggle.setCustomProperty("value", 1)
        compare(toggle.currentState, 1)
        compare(spy.count, 0)
        toggle.runtimeMode = false
        mouseClick(toggle, 60, 60)
        compare(toggle.value, 1)
        compare(spy.count, 0)
        toggle.runtimeMode = true
        mouseClick(toggle, 60, 60)
        compare(toggle.value, 0)
        compare(spy.count, 1)
    }
    function test_three_positions_are_directly_reachable_and_bounded() {
        var toggle = backend("Toggle3Position")
        mouseClick(toggle, 60, 10); compare(toggle.value, 2)
        mouseClick(toggle, 60, 60); compare(toggle.value, 1)
        mouseClick(toggle, 60, 110); compare(toggle.value, 0)
        compare(spy.count, 3)
        toggle.value = 9; compare(toggle.value, 2)
        toggle.value = -2; compare(toggle.value, 0)
        compare(spy.count, 3)
        toggle.horizontal = true
        mouseClick(toggle, 110, 60); compare(toggle.value, 2)
        mouseClick(toggle, 60, 60); compare(toggle.value, 1)
        mouseClick(toggle, 10, 60); compare(toggle.value, 0)
    }
    function test_loaded_host_map_tracks_gestures_and_programmatic_state() {
        var control = backend("Toggle2Position")
        // qt_cab replaces the initial binding with the saved scene map.
        control.customProperties = { value: 0, hostField: "keep" }
        mouseClick(control, 60, 60)
        compare(control.customProperties.value, 1)
        compare(control.customProperties.hostField, "keep")
        compare(spy.count, 1)
        control.value = 0
        compare(control.customProperties.value, 0)
        compare(spy.count, 1)
    }
    function test_spring_toggle_cancellation_returns_to_neutral() {
        var toggle = backend("Toggle3Position", { horizontal: true, returnToCenter: true, value: 1 })
        mousePress(toggle, 110, 60); compare(toggle.value, 2)
        mouseRelease(toggle, 110, 60); compare(toggle.value, 1)
        mousePress(toggle, 10, 60); compare(toggle.value, 0)
        toggle.enabled = false; compare(toggle.value, 1)
        mouseRelease(toggle, 10, 60)
        compare(spy.count, 4)
    }
    function test_discrete_rotary_selects_nearest_detent_without_wrap() {
        var knob = backend("RotaryDiscrete", { angles: [-90, 0, 90] })
        mouseClick(knob, 60, 10); compare(knob.value, 1)
        mouseClick(knob, 110, 60); compare(knob.value, 2)
        mouseWheel(knob, 100, 60, 0, 120); compare(knob.value, 2)
        mouseClick(knob, 10, 60); compare(knob.value, 0)
        compare(spy.count, 3)
    }
    function test_analog_rotary_drag_wheel_and_host_roundtrip() {
        var knob = backend("RotaryAnalog")
        mousePress(knob, 60, 10)
        mouseMove(knob, 110, 60, 30)
        mouseRelease(knob, 110, 60)
        fuzzyCompare(knob.value, 0.25, 0.01)
        verify(spy.count > 0)
        spy.clear()
        knob.setCustomProperty("value", 0.5)
        compare(spy.count, 0)
        mouseWheel(knob, 110, 60, 0, 120)
        fuzzyCompare(knob.value, 0.55, 0.001)
        knob.value = 1
        spy.clear()
        mouseWheel(knob, 110, 60, 0, 120)
        compare(knob.value, 1)
        compare(spy.count, 0)
    }
    function test_indicator_never_sends_input_commands() {
        var lamp = backend("Indicator")
        lamp.value = 1
        mouseClick(lamp, 60, 60)
        compare(lamp.currentState, 1)
        compare(spy.count, 0)
        compare(lamp.propertySchema.value.access, "readOnly")
    }
    function test_visual_packages_data() {
        return [
            { tag: "03", name: "Su30MfdButton", states: 2 },
            { tag: "09", name: "UniversalToggleSwitch", group: "simple/Tumblers/2Position", appearance: "redTip", states: 2 },
            { tag: "10", name: "Su30YellowToggle3", states: 3 },
            { tag: "12", name: "UniversalToggleSwitch", group: "simple/Tumblers/2Position", appearance: "su30Ring", states: 2 },
            { tag: "14", name: "Su30RudderTrimToggle", states: 3 },
            { tag: "15", name: "Su30TrainSelector", states: 5 },
            { tag: "17", name: "Su27Selector", group: "Su27", states: 7 },
            { tag: "26", name: "Su30Annunciator", states: 2 },
            { tag: "27", name: "Su30RoundLamp", states: 2 },
            { tag: "28", name: "Su30ResetButton", states: 2 }
        ]
    }
    function test_visual_packages(data) {
        var component = Qt.createComponent("../../../../WorkSpaceLibGit/WorkspaceLibrary/ComponentLibrary/elements/Controls/" + (data.group || "Su30") + "/" + data.name + "/" + data.name + ".qml")
        compare(component.status, Component.Ready, component.errorString())
        var control = createTemporaryObject(component, suite, { x: 50, y: 50, runtimeMode: true })
        verify(control !== null)
        if (data.appearance) {
            control.appearance = data.appearance
            compare(control.effectiveAppearance, data.appearance)
        }
        verify(control.width > 0 && control.height > 0)
        compare(control.stateCount, data.states)
        spy.target = control
        for (var i = 0; i < Math.max(2, data.states); ++i) {
            control.setCustomProperty("value", i)
            compare(control.currentState, i)
            compare(control.customProperties.value, i)
            compare(spy.count, 0)
            wait(50)
            var snapshot = grabImage(control)
            verify(snapshot.width > 0 && snapshot.height > 0)
        }
        if (data.tag === "14") {
            mousePress(control, control.width - 3, control.height / 2)
            compare(control.value, 2)
            mouseRelease(control, control.width - 3, control.height / 2)
            compare(control.value, 1)
        } else if (data.tag === "03" || data.tag === "28") {
            mousePress(control, control.width / 2, control.height / 2)
            compare(control.value, 1)
            mouseRelease(control, control.width / 2, control.height / 2)
            compare(control.value, 0)
        }
    }
}
