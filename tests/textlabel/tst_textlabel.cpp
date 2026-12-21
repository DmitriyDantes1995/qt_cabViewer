#include "simplifielcabview.h"
#include <QtTest>
#include <QTemporaryDir>
#include <QFont>
#include <QColor>
#include <QJSValue>
#include <QScrollBar>
#include <QTemporaryFile>

class TextLabelTest : public QObject
{
    Q_OBJECT
private slots:
    void restoresConstructorAppearance();
    void restoresLegacyDefaults();
    void restoresSmallSceneFonts();
    void restoresFullScene();
    void restoresMasterArmComposite();
    void restoresKnobBackgrounds();
    void selectedLibraryWinsOverOldAbsolutePath();
    void blueprintCoordinates();
};

void TextLabelTest::restoresSmallSceneFonts()
{
    const QString library = QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary");
    QVERIFY(!library.isEmpty());
    const QString qaDir = qEnvironmentVariable("TEXTLABEL_SMALL_QA_DIR");
    QTemporaryDir temp;
    for (double size : {1.0, 2.5, 5.0}) {
        QString scene;
        if (!qaDir.isEmpty()) scene = QDir(qaDir).filePath(QStringLiteral("textlabel-small-%1.json").arg(size));
        else {
            scene = temp.filePath("small.json");
            QFile file(scene);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write(QStringLiteral("{\"Visual\":[{\"type\":\"Visual\",\"subtype\":\"TextLabel\",\"componentPath\":\"common_qml/GeneratedTextLabel.qml\",\"customProperties\":{\"fontSize\":%1}}]}").arg(size).toUtf8());
        }
        SimplifiedCabView view;
        view.setComponentLibraryPath(library);
        view.loadJsonScene(scene);
        QTRY_COMPARE(view.getSceneItems().size(), 1);
        QObject *item = view.getSceneItems().constFirst();
        QCOMPARE(item->property("fontSize").toReal(), size);
        QObject *text = item->findChild<QObject *>("generatedTextLabelText");
        QVERIFY(text);
        QCOMPARE(text->property("font").value<QFont>().pixelSize() * text->property("scale").toReal(), size);
    }
}

void TextLabelTest::restoresConstructorAppearance()
{
    const QString library = QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary");
    QVERIFY(!library.isEmpty());
    QTemporaryDir temp;
    QString scene = qEnvironmentVariable("TEXTLABEL_QA_SCENE");
    if (scene.isEmpty()) {
        scene = temp.filePath("scene.json");
        QFile file(scene);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(R"({"Visual":[{"type":"Visual","subtype":"TextLabel","name":"Label","componentPath":"common_qml/GeneratedTextLabel.qml","width":280,"height":130,"rotation":25,"scale":1.25,"z":8,"opacity":0.65,"customProperties":{"labelText":"First\nSecond","fontSize":32,"fitText":true,"textColor":"#8044CCEE","backgroundColor":"#80336699","backgroundEnabled":false,"cornerRadius":12,"horizontalAlignment":4,"verticalAlignment":64}}]})");
    }
    SimplifiedCabView view;
    view.resize(800, 600);
    view.setComponentLibraryPath(library);
    view.loadJsonScene(scene);
    QTRY_COMPARE(view.getSceneItems().size(), 1);
    auto *item = qobject_cast<QQuickItem *>(view.getSceneItems().constFirst());
    QVERIFY(item);
    QCOMPARE(item->width(), 280.0);
    QCOMPARE(item->height(), 130.0);
    QCOMPARE(item->rotation(), 25.0);
    QCOMPARE(item->scale(), 1.25);
    QCOMPARE(item->opacity(), 0.65);
    QCOMPARE(item->z(), 8.0);
    QVERIFY(!item->property("customProperties").toMap().contains("fitText"));
    QCOMPARE(item->property("labelText").toString(), QStringLiteral("First\nSecond"));
    QObject *text = item->findChild<QObject *>("generatedTextLabelText");
    QObject *background = item->findChild<QObject *>("generatedTextLabelBackground");
    QVERIFY(text); QVERIFY(background);
    QCOMPARE(text->property("font").value<QFont>().pixelSize() * text->property("scale").toReal(), 32.0);
    QCOMPARE(text->property("color").value<QColor>(), QColor("#8044CCEE"));
    QCOMPARE(text->property("horizontalAlignment").toInt(), int(Qt::AlignHCenter));
    QCOMPARE(text->property("verticalAlignment").toInt(), int(Qt::AlignBottom));
    QCOMPARE(background->property("color").value<QColor>().alpha(), 0);
    QCOMPARE(background->property("radius").toReal(), 12.0);
    QVERIFY(item->setProperty("backgroundEnabled", true));
    QCOMPARE(background->property("color").value<QColor>(), QColor("#80336699"));
}

void TextLabelTest::restoresLegacyDefaults()
{
    const QString library = QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary");
    QVERIFY(!library.isEmpty());
    QTemporaryDir temp;
    QString scene = qEnvironmentVariable("TEXTLABEL_QA_LEGACY_SCENE");
    if (scene.isEmpty()) {
        QVERIFY2(temp.isValid(), qPrintable(temp.errorString()));
        scene = temp.filePath("legacy.json");
        QFile file(scene);
        QVERIFY2(file.open(QIODevice::WriteOnly), qPrintable(file.errorString()));
        file.write(R"({"Visual":[{"type":"Visual","subtype":"TextLabel","name":"Legacy","componentPath":"common_qml/GeneratedTextLabel.qml","customProperties":{"labelText":"Legacy","backgroundOpacity":0.4}}]})");
    }
    SimplifiedCabView view;
    view.setComponentLibraryPath(library);
    view.loadJsonScene(scene);
    QTRY_COMPARE(view.getSceneItems().size(), 1);
    QObject *item = view.getSceneItems().constFirst();
    QCOMPARE(item->property("width").toReal(), 180.0);
    QCOMPARE(item->property("height").toReal(), 64.0);
    QCOMPARE(item->property("fontSize").toInt(), 18);
    QCOMPARE(item->property("backgroundEnabled").toBool(), true);
    QCOMPARE(item->property("backgroundOpacity").toReal(), 1.0);
    QCOMPARE(item->property("backgroundColor").toString(), QStringLiteral("#66000000"));
    QVERIFY(!item->property("customProperties").toMap().contains("fitText"));
    QCOMPARE(item->property("customProperties").toMap().value("fontSize").toInt(), 18);
    QObject *background = item->findChild<QObject *>("generatedTextLabelBackground");
    QVERIFY(background);
    QCOMPARE(background->property("color").value<QColor>().alpha(), 102);
}

void TextLabelTest::restoresFullScene()
{
    const QString scene = qEnvironmentVariable("SCENE_QA_INPUT");
    if (scene.isEmpty()) QSKIP("Set SCENE_QA_INPUT for full scene compatibility");
    QFile file(scene);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto groups = QJsonDocument::fromJson(file.readAll()).object();
    SimplifiedCabView view;
    view.resize(1400, 950);
    view.setComponentLibraryPath(qEnvironmentVariable("SU30_TEST_LIBRARY", QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary")));
    view.loadJsonScene(scene);
    view.show();
    QTest::qWait(350);
    QStringList differences;
    int count = 0;
    for (const auto &group : groups) {
        for (const auto &v : group.toArray()) {
            const auto obj = v.toObject();
            const QString id = obj["name"].toString();
            if (id == "__sceneSettings") continue;
            ++count;
            QObject *item = view.objectById(id);
            if (!item) { differences << id + ": missing"; continue; }
            for (const auto &key : {"x", "y", "width", "height", "rotation", "scale", "opacity", "locked"}) {
                if (obj.contains(key) && QJsonValue::fromVariant(item->property(key)) != obj[key])
                    differences << id + "." + key;
            }
            if (item->property("userZ").isValid() && item->property("userZ").toDouble() != obj["z"].toDouble()) differences << id + ".z";
            const auto props = obj["customProperties"].toObject();
            if (item->property("supportsGaugeCalibration").toBool() && obj["gaugeInstanceOverride"].isBool()) {
                const QString componentPath = obj["componentPath"].toString();
                const QString profilePath = QDir(view.componentLibraryPath()).filePath(componentPath.left(componentPath.lastIndexOf('.')) + ".gauge.json");
                const QString expectedSource = obj["gaugeInstanceOverride"].toBool() ? "Instance Override" : QFileInfo::exists(profilePath) ? "Component Default" : "Legacy Default";
                if (item->property("gaugeScaleSource").toString() != expectedSource) differences << id + ".gaugeScaleSource: " + item->property("gaugeScaleSource").toString() + " -> " + expectedSource;
            }
            for (const auto &key : props.keys()) {
                QVariant actual = item->property(key.toUtf8());
                if (actual.metaType() == QMetaType::fromType<QJSValue>()) actual = actual.value<QJSValue>().toVariant();
                if (actual.metaType() == QMetaType::fromType<QColor>() &&
                    actual.value<QColor>() == QColor(props[key].toString()))
                    continue;
                if (item->metaObject()->indexOfProperty(key.toUtf8()) >= 0 && QJsonValue::fromVariant(actual) != props[key])
                    differences << id + "." + key;
            }
        }
    }
    const QString screenshot = qEnvironmentVariable("SCENE_QA_SCREENSHOT");
    if (!screenshot.isEmpty()) QVERIFY(view.grab().save(screenshot));
    QCOMPARE(view.getSceneItems().size(), count);
    QVERIFY2(differences.isEmpty(), qPrintable(differences.join('\n')));
    if (groups["__sceneSettings"].toArray().isEmpty()
            || groups["__sceneSettings"].toArray().first().toObject()["customProperties"].toObject()["backgroundPath"].toString().isEmpty()
            || groups["__sceneSettings"].toArray().first().toObject()["customProperties"].toObject()["backgroundGeometry"].isObject())
        QVERIFY(view.restorationErrors().isEmpty());
    else
        QVERIFY(view.restorationErrors().join('\n').contains("__sceneSettings.backgroundGeometry"));
    // Real full-panel controls after loading. Host/binding updates are silent;
    // an explicit user gesture emits exactly one event with the correct ID.
    if (view.objectById("EngineRpmIndicator_1")) {
        QSignalSpy gestures(&view, &SimplifiedCabView::userPropertyChanged);
        QVERIFY(view.setObjectCustomProperty("EngineRpmIndicator_1", "n1Value", 90.0));
        QObject *needle = view.objectById("EngineRpmIndicator_1")->findChild<QObject *>("engineRpmN1Needle");
        QVERIFY(needle);
        auto* rpm = view.objectById("EngineRpmIndicator_1");
        const auto min = rpm->property("n1OutputMinAngle").toDouble();
        const auto max = rpm->property("n1OutputMaxAngle").toDouble();
        const auto expected = min + 90.0 / rpm->property("n1InputMax").toDouble() * (max - min);
        QCOMPARE(needle->property("rotation").toDouble(), expected);
        QCOMPARE(view.objectById("EngineRpmIndicator_1")->property("n2Value").toDouble(), 0.0);
        QVERIFY(view.setObjectCustomProperty("FaultAnnunciator_1", "m_value", true));
        QCOMPARE(view.objectById("FaultAnnunciator_1")->property("alarmState").toBool(), true);
        QCOMPARE(gestures.size(), 0);
        const auto brightness = view.objectById("Su30HmtdsBright_2") ? "Su30HmtdsBright_2" : "Su30HmtdsBright_1";
        QVERIFY(QMetaObject::invokeMethod(view.objectById(brightness), "commitFromUser", Q_ARG(QVariant, 61.25)));
        QCOMPARE(gestures.size(), 1);
        QCOMPARE(gestures.constFirst().at(0).toString(), QString(brightness));
        QCOMPARE(view.objectById(brightness)->property("value").toDouble(), 61.25);
    }
}

void TextLabelTest::restoresKnobBackgrounds()
{
    QTemporaryFile fixture;QVERIFY(fixture.open());
    fixture.write(R"({"Controls":[
{"name":"Gain","componentPath":"elements/Controls/Other/TpGain/TpGain.qml","width":185.4,"height":185.8,"customProperties":{"value":4,"showBackground":true}},
{"name":"Target","componentPath":"elements/Controls/Su30/Su30TargetType/Su30TargetType.qml","width":185.4,"height":185.8,"customProperties":{"value":2,"showBackground":false}},
{"name":"Brightness","componentPath":"elements/Controls/Su30/Su30HmtdsBright/Su30HmtdsBright.qml","width":140,"height":140,"customProperties":{"value":37.5,"showBackground":true}}]})");
    fixture.flush();SimplifiedCabView view;
    view.setComponentLibraryPath(qEnvironmentVariable("SU30_TEST_LIBRARY", QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary")));view.loadJsonScene(fixture.fileName());
    QVERIFY2(view.restorationErrors().isEmpty(),qPrintable(view.restorationErrors().join('\n')));
    QCOMPARE(view.getSceneItems().size(),3);
    const QStringList ids={"Gain","Target","Brightness"};
    const QList<double> angles={106.52674504266514,151.34017782851353,112.5};
    QSignalSpy changes(&view,&SimplifiedCabView::userPropertyChanged);
    for(int i=0;i<3;++i) {
        QObject *item=view.objectById(ids[i]);QVERIFY(item);
        QVERIFY(item->metaObject()->indexOfProperty("showBackground")<0);
        QVERIFY(!item->findChild<QObject *>("componentBackground"));
        QVERIFY(qAbs(item->property("visualAngle").toReal()-angles[i])<1e-10);
        QVERIFY(!item->property("customProperties").toMap().contains("showBackground"));
    }
    QCOMPARE(changes.size(),0);
    QVERIFY(QMetaObject::invokeMethod(view.objectById("Gain"),"commitFromUser",Q_ARG(QVariant,5)));
    QCOMPARE(changes.size(),1);QCOMPARE(changes.first().at(0).toString(),QString("Gain"));
}

void TextLabelTest::restoresMasterArmComposite()
{
    QTemporaryFile fixture;
    QVERIFY(fixture.open());
    fixture.write(R"({"Su30MasterArmSwitch":[{"name":"Arm_1","type":"Su30MasterArmSwitch","subtype":"Su30MasterArmSwitch","componentPath":"elements/Controls/Su30/Su30MasterArmSwitch/Su30MasterArmSwitch.qml","x":120,"y":80,"width":160,"height":200,"rotation":15,"customProperties":{"value":1}}]})");
    fixture.flush();
    SimplifiedCabView view;
    view.setComponentLibraryPath(qEnvironmentVariable("SU30_TEST_LIBRARY", QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary")));
    view.loadJsonScene(fixture.fileName());
    QVERIFY2(view.restorationErrors().isEmpty(),qPrintable(view.restorationErrors().join('\n')));
    QCOMPARE(view.getSceneItems().size(),1);
    QObject *item=view.objectById("Arm_1");
    QVERIFY(item);
    QObject *toggle=item->findChild<QObject *>("masterArmToggle");
    QVERIFY(toggle);
    QCOMPARE(item->property("value").toInt(),1);
    QCOMPARE(toggle->property("value").toInt(),1);
    QCOMPARE(item->property("width").toReal(),160.0);
    QCOMPARE(item->property("height").toReal(),200.0);
    QCOMPARE(item->property("rotation").toReal(),15.0);
    QSignalSpy changes(&view,&SimplifiedCabView::userPropertyChanged);
    QVERIFY(view.setObjectCustomProperty("Arm_1","value",0));
    QCOMPARE(changes.size(),0);
    QCOMPARE(toggle->property("value").toInt(),0);
    QVERIFY(QMetaObject::invokeMethod(toggle,"toggleFromUser"));
    QCOMPARE(changes.size(),1);
    QCOMPARE(changes.first().at(0).toString(),QString("Arm_1"));
    QCOMPARE(changes.first().at(1).toString(),QString("value"));
    QCOMPARE(item->property("value").toInt(),1);
    QCOMPARE(item->property("customProperties").toMap()["value"].toInt(),1);
}

void TextLabelTest::selectedLibraryWinsOverOldAbsolutePath()
{
    QTemporaryDir temp;
    const QString oldLibrary = temp.filePath("old/ComponentLibrary");
    const QString activeLibrary = temp.filePath("active/ComponentLibrary");
    QVERIFY(QDir().mkpath(oldLibrary));
    QVERIFY(QDir().mkpath(activeLibrary));
    for (const auto &library : {oldLibrary, activeLibrary}) {
        QFile component(QDir(library).filePath("Widget.qml"));
        QVERIFY(component.open(QIODevice::WriteOnly));
        component.write(QString("import QtQuick 2.15; Item { width:20; height:25; property int marker: %1; signal userPropertyChanged(string name, var value) }").arg(library == activeLibrary ? 2 : 1).toUtf8());
    }
    const QString scene = temp.filePath("scene.json");
    QFile file(scene);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QJsonDocument(QJsonObject{{"Test",QJsonArray{QJsonObject{{"name","Widget_1"},{"componentPath",QDir(oldLibrary).filePath("Widget.qml")}}}}}).toJson());
    file.close();
    SimplifiedCabView view;
    view.setComponentLibraryPath(activeLibrary);
    view.loadJsonScene(scene);
    QVERIFY(view.objectById("Widget_1"));
    QCOMPARE(view.objectById("Widget_1")->property("marker").toInt(), 2);
    QCOMPARE(view.objectById("Widget_1")->property("width").toDouble(), 20.0);
    QCOMPARE(view.objectById("Widget_1")->property("height").toDouble(), 25.0);
}

void TextLabelTest::blueprintCoordinates()
{
    const QString scene = qEnvironmentVariable("SCENE_QA_INPUT");
    const QString qa = qEnvironmentVariable("SCENE_QA_BLUEPRINT_DIR");
    if (scene.isEmpty() || qa.isEmpty()) QSKIP("Set the user scene and blueprint verification journal");
    QFile journal(QDir(qa).filePath("blueprint-check.bin")); QVERIFY(journal.open(QIODevice::ReadOnly));
    const auto baseline = QJsonDocument::fromJson(journal.readAll()).object();
    // Scoped test input only; no working copy is created in confJson.
    QTemporaryDir savedInput(QDir(qa).filePath("cab-blueprint-XXXXXX")); QVERIFY(savedInput.isValid());
    QFile input(savedInput.filePath("panel.json")); QVERIFY(input.open(QIODevice::WriteOnly));
    input.write(QJsonDocument(baseline["savedScene"].toObject()).toJson()); input.flush();
    SimplifiedCabView view;
    view.resize(1450,1000);
    view.setComponentLibraryPath(qEnvironmentVariable("SU30_TEST_LIBRARY", QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary")));
    view.loadJsonScene(input.fileName());
    view.show(); QTest::qWait(300);
    QVERIFY2(view.restorationErrors().isEmpty(),qPrintable(view.restorationErrors().join('\n')));
    QCOMPARE(view.getSceneItems().size(), QJsonDocument::fromJson(baseline["snapshot"].toString().toUtf8()).array().size()-1);
    auto *quick = view.findChild<QQuickWidget *>(); QVERIFY(quick);
    auto *root = quick->rootObject(); QVERIFY(root);
    auto *drawing = root->findChild<QQuickItem *>("backgroundImage"); QVERIFY(drawing);
    auto *plate = qobject_cast<QQuickItem *>(view.objectById("ContourPanel_2")); QVERIFY(plate);
    auto *control = qobject_cast<QQuickItem *>(view.objectById("FaultAnnunciator_1")); QVERIFY(control);
    auto *document = root->findChild<QQuickItem *>("sceneDocument"); QVERIFY(document);
    const auto expected = baseline["projection"].toObject();
    QCOMPARE(document->width(),expected["surfaceWidth"].toDouble());
    QCOMPARE(document->height(),expected["surfaceHeight"].toDouble());
    QCOMPARE(drawing->x(),expected["x"].toDouble());
    QCOMPARE(drawing->y(),expected["y"].toDouble());
    QCOMPARE(drawing->width(),expected["width"].toDouble());
    QCOMPARE(drawing->height(),expected["height"].toDouble());
    auto aligned = [&]() {
        const QPointF a = drawing->mapToScene(QPointF(drawing->width()*1784/4044,drawing->height()*2165/2797));
        const QPointF b = drawing->mapToScene(QPointF(drawing->width()*1886/4044,drawing->height()*2223/2797));
        return QLineF(a,plate->mapToScene(QPointF(0,0))).length()<0.000001
            && QLineF(b,plate->mapToScene(QPointF(plate->width(),plate->height()))).length()<0.000001
            && QLineF(QPointF(a.x()+(b.x()-a.x())*0.2,a.y()+(b.y()-a.y())*0.25),control->mapToScene(QPointF(0,0))).length()<0.000001
            && QLineF(QPointF(a.x()+(b.x()-a.x())*0.8,a.y()+(b.y()-a.y())*0.75),control->mapToScene(QPointF(control->width(),control->height()))).length()<0.000001;
    };
    QVERIFY(aligned());
    for (int width : {1100,1800,1450}) {
        view.resize(width,900);QTest::qWait(30);
        QWheelEvent zoom(QPointF(300,200),QPointF(300,200),QPoint(),QPoint(0,120),Qt::NoButton,Qt::ControlModifier,Qt::NoScrollPhase,false);
        QApplication::sendEvent(&view,&zoom);
        auto *scroll = view.findChild<QScrollArea *>();QVERIFY(scroll);
        scroll->horizontalScrollBar()->setValue(80);
        scroll->verticalScrollBar()->setValue(50);
        QVERIFY(aligned());
        QCOMPARE(drawing->width(),expected["width"].toDouble());
    }
    view.resetView(); view.resize(1450,1000); QTest::qWait(100);
    QVERIFY(view.grab().save(QDir(qa).filePath("blueprint-cab.png")));
    const int expectedViewWidth = quick->width();
    plate->setX(5000);
    view.loadJsonScene(input.fileName());
    QTest::qWait(30);
    QCOMPARE(quick->width(),expectedViewWidth);
    view.clearScene();
    QTest::qWait(30);
    QVERIFY(root->property("backgroundSource").toUrl().isEmpty());
    QCOMPARE(document->width(),1920.0);
    QCOMPARE(document->height(),1080.0);
    QVERIFY(view.getSceneItems().isEmpty());
    QFile invalidImage(savedInput.filePath("invalid.png"));
    QVERIFY(invalidImage.open(QIODevice::WriteOnly)); invalidImage.write("invalid image"); invalidImage.close();
    auto invalidScene = baseline["savedScene"].toObject();
    auto sceneSettings = invalidScene["__sceneSettings"].toArray();
    auto settingsRecord = sceneSettings[0].toObject();
    auto properties = settingsRecord["customProperties"].toObject();
    properties["backgroundPath"] = invalidImage.fileName();
    settingsRecord["customProperties"] = properties;
    sceneSettings[0] = settingsRecord; invalidScene["__sceneSettings"] = sceneSettings;
    QVERIFY(input.resize(0)); QVERIFY(input.seek(0));
    input.write(QJsonDocument(invalidScene).toJson()); input.flush();
    QSignalSpy backgroundErrors(&view,&SimplifiedCabView::sceneRestorationFailed);
    view.loadJsonScene(input.fileName());
    QTRY_VERIFY_WITH_TIMEOUT(view.restorationErrors().join(';').contains("__sceneSettings.backgroundPath"),1000);
    QVERIFY(!backgroundErrors.isEmpty());
}

QTEST_MAIN(TextLabelTest)
#include "tst_textlabel.moc"
