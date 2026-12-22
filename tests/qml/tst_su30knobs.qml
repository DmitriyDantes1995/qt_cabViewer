import QtQuick 2.15
import QtTest 1.15

TestCase {
    id: suite
    name: "Su30Knobs"
    when: windowShown
    visible: true
    width: 800
    height: 700
    SignalSpy { id: spy; signalName: "userPropertyChanged" }
    function control(name) {
        var path = name === "TpGain" ? "Other/TpGain" : "Su30/" + name
        var component = Qt.createComponent("../../../../WorkSpaceLibGit/WorkspaceLibrary/ComponentLibrary/elements/Controls/" + path + "/" + name + ".qml")
        compare(component.status, Component.Ready, component.errorString())
        var item = createTemporaryObject(component, suite, {x:200,y:200,runtimeMode:true})
        verify(item)
        spy.target = item; spy.clear()
        return item
    }
    function cleanup() { spy.target = null }
    function test_discreteScales_data() {
        return [{tag:"gain",name:"TpGain",values:[0,1,2,3,4,5,6],
                 labels:["0.4","0.5","0.6","0.7","0.8","0.9","1.0"],
                 angles:[-143.88,-34.61,33.66,87.49,106.53,126.58,147.45],knob:"gainKnob"},
                {tag:"target",name:"Su30TargetType",values:[0,1,2],labels:Qt.uiLanguage.startsWith("en") ? ["S","M","L"] : ["М","С","Б"],
                 angles:[-151.34,0,151.34],knob:"targetKnob"}]
    }
    function test_discreteScales(data) {
        var item = control(data.name)
        for (var i = 0; i < data.values.length; ++i) {
            item.setCustomProperty("value", data.values[i])
            compare(item.value, data.values[i])
            compare(item.propertySchema.value.values[i].label, data.labels[i])
            fuzzyCompare(item.visualAngle, data.angles[i], 1.2)
            var knob = findChild(item, data.knob)
            fuzzyCompare(knob.rotation + knob.pointerAngle, item.visualAngle, 0.001)
        }
        compare(spy.count, 0, "Property updates must not send runtime commands")
        for (var factor of [0.75, 2]) {
            item.width = item.designWidth * factor
            item.height = item.designHeight * factor
            for (var j = 0; j < data.values.length; ++j) {
                var angle = item.angles[j] * Math.PI / 180
                var radius = item.width * 0.3
                mouseClick(item, item.inputCenterX + Math.sin(angle)*radius,
                           item.inputCenterY - Math.cos(angle)*radius)
                compare(item.value, data.values[j])
            }
        }
        mouseWheel(item, item.inputCenterX, item.inputCenterY, 0, 120)
        compare(item.value, data.values.length - 1)
    }
    function test_brightnessIndependentBoundedAndScaled() {
        var first = control("Su30HmtdsBright")
        var second = control("Su30HmtdsBright")
        second.x = 450
        first.setCustomProperty("value", 37.5)
        compare(first.value, 37.5); compare(second.value, 0)
        var knob = findChild(first, "brightnessKnob")
        compare(knob.my_type, "Toggle_1", "Reuse the existing round control")
        compare(knob.rotation, first.visualAngle)
        var symbol = findChild(first, "brightnessSymbol")
        verify(symbol)
        compare(symbol.rotation, 0, "The decorative sign is fixed")
        compare(first.propertySchema.value.max, 100)
        compare(first.stateCount, 0, "Brightness must have no invented detents")
        for (var factor of [1,2,0.5]) {
            first.width = first.designWidth * factor
            first.height = first.designHeight * factor
            first.value = 0
            var x = first.inputCenterX, y = first.inputCenterY
            var radius = Math.round(15 * factor)
            mousePress(first, x, y-radius)
            mouseMove(first, x+radius, y)
            mouseRelease(first, x+radius, y)
            fuzzyCompare(first.value, 30, 0.01)
            compare(knob.rotation, first.visualAngle)
            compare(second.value, 0)
        }
        first.value = 100
        mouseWheel(first, first.inputCenterX, first.inputCenterY, 0, 120)
        compare(first.value, 100); compare(first.visualAngle, 300)
        first.setCustomProperty("value", -200); compare(first.value, 0)
        first.setCustomProperty("value", 200); compare(first.value, 100)
        first.setCustomProperty("value", NaN); verify(isFinite(first.value))
        first.customProperties = {value:first.value,hostField:"keep"}
        first.setCustomProperty("value", 42.25)
        compare(first.customProperties.value, 42.25)
        compare(first.customProperties.hostField, "keep")
        var saved = JSON.parse(JSON.stringify(first.customProperties))
        second.customProperties = saved
        second.setCustomProperty("value", saved.value)
        compare(second.value, 42.25)
        compare(second.visualAngle, first.visualAngle)
        first.runtimeMode = false
        mouseWheel(first, first.inputCenterX, first.inputCenterY, 0, 120)
        compare(first.value, 42.25)
    }
}
