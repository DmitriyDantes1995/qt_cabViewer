#include "simplifielcabview.h"
#include <QtTest>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryFile>
#include <QQmlEngine>
#include <QQmlExpression>

class Su30KnobsTest : public QObject
{
    Q_OBJECT
private slots:
    void loadsConstructorKnobs();
    void loadsIndependentWingLamps();
};

void Su30KnobsTest::loadsConstructorKnobs()
{
    const QString source = QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary/elements/Controls/Su30/Su30HmtdsBright/Su30HmtdsBright.qml");
    QVERIFY(!source.isEmpty());
    QDir library(QFileInfo(source).absolutePath());
    for(int i=0;i<4;++i) QVERIFY(library.cdUp());
    const QString libraryPath = qEnvironmentVariable("SU30_TEST_LIBRARY", library.absolutePath());
    QString scene = qEnvironmentVariable("SU30_KNOBS_QA_SCENE");
    QTemporaryFile fixture;
    if (scene.isEmpty()) {
        QVERIFY(fixture.open());
        QJsonArray objects;
        const QStringList paths={"elements/Controls/Other/TpGain/TpGain.qml",
            "elements/Controls/Su30/Su30TargetType/Su30TargetType.qml",
            "elements/Controls/Su30/Su30HmtdsBright/Su30HmtdsBright.qml",
            "elements/Controls/Su30/Su30HmtdsBright/Su30HmtdsBright.qml"};
        const QList<double> values={4,1,37.5,82.25};
        for(int i=0;i<4;++i) objects.append(QJsonObject{{"componentPath",paths[i]},
            {"name",QString("Knob%1").arg(i)},{"width",105},{"height",105},{"scale",1.25},
            {"customProperties",QJsonObject{{"value",values[i]}}}});
        fixture.write(QJsonDocument(QJsonObject{{"Controls",objects}}).toJson());
        fixture.flush();
        scene=fixture.fileName();
    }
    SimplifiedCabView view;
    view.setComponentLibraryPath(libraryPath);
    view.loadJsonScene(scene);
    QTRY_COMPARE(view.getSceneItems().size(),4);
    QFile savedScene(scene);
    QVERIFY(savedScene.open(QIODevice::ReadOnly));
    const QJsonArray saved = QJsonDocument::fromJson(savedScene.readAll()).object().value("Controls").toArray();
    QObject *first = nullptr;
    QObject *second = nullptr;
    for (auto *item : view.getSceneItems()) {
        QJsonObject expected;
        for(const QJsonValue &object : saved)
            if(object.toObject().value("name").toString()==item->property("my_id").toString())
                expected=object.toObject();
        QVERIFY(!expected.isEmpty());
        const double value=expected.value("customProperties").toObject().value("value").toDouble();
        QCOMPARE(item->property("value").toDouble(),value);
        QCOMPARE(item->property("scale").toDouble(),1.25);
        QCOMPARE(item->property("runtimeMode").toBool(),true);
        if(value==37.5) first=item;
        if(value==82.25) second=item;
    }
    QVERIFY(first && second);
    QSignalSpy userChanges(&view,&SimplifiedCabView::userPropertyChanged);
    QVERIFY(QMetaObject::invokeMethod(first,"commitFromUser",Q_ARG(QVariant,61.25)));
    QCOMPARE(userChanges.size(),1);
    QCOMPARE(second->property("value").toDouble(),82.25);
    QCOMPARE(first->property("visualAngle").toDouble(),183.75);
    QCOMPARE(first->property("customProperties").toMap().value("value").toDouble(),61.25);
    QVERIFY(first->findChild<QObject *>("brightnessKnob"));
}

void Su30KnobsTest::loadsIndependentWingLamps()
{
    const QString source = QStringLiteral(TEST_WORKSPACE_ROOT "/ComponentLibrary/common_qml/BaseSceneComponent.qml");
    QVERIFY(!source.isEmpty());
    const QString libraryPath = qEnvironmentVariable("SU30_TEST_LIBRARY", QFileInfo(source).dir().absoluteFilePath(".."));
    const QStringList keys = {"noseGearOn", "leftGearOn", "rightGearOn", "centerWarningOn", "leftFlapOn", "rightFlapOn", "noseWarningOn", "leftUpperFlapOn", "rightUpperFlapOn"};
    QString scene = qEnvironmentVariable("WING_QA_SCENE");
    QTemporaryFile fixture;
    if (scene.isEmpty()) {
        QVERIFY(fixture.open()); QJsonArray objects;
        for (int i = 0; i < 10; ++i) {
            QJsonObject props;
            for (int k = 0; k < keys.size(); ++k) props[keys[k]] = i == 0 || k == i - 1;
            objects.append(QJsonObject{{"componentPath", "elements/Visual/SubstrateComponents/InstrumentFaces/WingConfigurationFace/WingConfigurationFace.qml"},
                {"name", QString("Wing%1").arg(i)}, {"width",98}, {"height",98}, {"customProperties",props}});
        }
        fixture.write(QJsonDocument(QJsonObject{{"Controls",objects}}).toJson()); fixture.flush(); scene=fixture.fileName();
    }
    QFile saved(scene); QVERIFY(saved.open(QIODevice::ReadOnly));
    const auto document = QJsonDocument::fromJson(saved.readAll()).object();
    SimplifiedCabView view; view.setComponentLibraryPath(libraryPath);
    for (int reload = 0; reload < 2; ++reload) {
        view.loadJsonScene(scene); QTRY_COMPARE(view.getSceneItems().size(), 10);
        QCOMPARE(view.restorationErrors(), QStringList());
        for (auto *item : view.getSceneItems()) {
            QJsonObject expected;
            for (const auto &group : document)
                if (group.isArray()) for (const auto &value : group.toArray())
                    if (value.toObject()["name"].toString() == item->property("my_id").toString()) expected = value.toObject();
            QVERIFY(!expected.isEmpty());
            const auto props = expected["customProperties"].toObject();
            for (int k = 0; k < keys.size(); ++k) {
                const bool on = props[keys[k]].toBool();
                QCOMPARE(item->property(keys[k].toUtf8()).toBool(), on);
                auto *lamp = item->findChild<QObject *>(keys[k] + "Lamp"); QVERIFY(lamp);
                QCOMPARE(lamp->property("color").value<QColor>(), QColor(on ? (k == 3 ? "#ff3030" : k == 6 ? "#ffd43b" : "#00d060") : "#202522"));
            }
        }
        const auto ui = view.objectsForUi(); QCOMPARE(ui.size(),10);
        for (const auto &object : ui) {
            const auto properties = object.toMap()["properties"].toList();
            QCOMPARE(properties.size(),9);
            for (const auto &property : properties)
                QVERIFY(property.toMap()["displayName"].toString().contains(QRegularExpression("[А-Яа-яЁё]")));
        }
        auto *item = view.getSceneItems().first();
        for (int k = 0; k < keys.size(); ++k) {
            QVERIFY(view.setObjectCustomProperty(item->property("my_id").toString(), keys[k], k % 2 == 0));
            QCOMPARE(item->property(keys[k].toUtf8()).toBool(), k % 2 == 0);
        }
    }
    QVERIFY(fixture.isOpen() || fixture.open()); fixture.resize(0);
    fixture.write(QJsonDocument(QJsonObject{{"Controls",QJsonArray{QJsonObject{
        {"name","legacy"},{"componentPath","elements/Visual/SubstrateComponents/InstrumentFaces/WingConfigurationFace/WingConfigurationFace.qml"},
        {"customProperties",QJsonObject{}}}}}}).toJson()); fixture.flush();
    view.loadJsonScene(fixture.fileName()); QTRY_COMPARE(view.getSceneItems().size(),1);
    QCOMPARE(view.restorationErrors(), QStringList());
    for (const auto &key : keys) QCOMPARE(view.getSceneItems().first()->property(key.toUtf8()).toBool(),false);
}

QTEST_MAIN(Su30KnobsTest)
#include "tst_su30knobs.moc"
