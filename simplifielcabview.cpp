#include "simplifielcabview.h"
#include "componentlibraryimports.h"
#include "bindingmanager.h"
#include <QImageReader>
#include <QSignalBlocker>
#include "panelshapegeometry.h"
#include "qscrollbar.h"
#include <QQmlComponent>
#include <QTimer>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QFileInfo>
#include <QApplication>
#include <limits>
#include <algorithm>
#include <QtMath>

SimplifiedCabView::SimplifiedCabView(QWidget *parent)
    : QWidget(parent)
    , m_panelGeometry(new PanelShapeGeometry(this))
    , m_scrollArea(nullptr)
    , m_scrollContent(nullptr)
    , m_quickWidget(nullptr)
    , m_rootItem(nullptr)
    , m_zoom(1.0)
    , m_baseWidth(1920)
    , m_baseHeight(1080)
{

    m_quickWidget = new QQuickWidget(this);
    m_quickWidget->setClearColor(QColor("#1a1a1a"));
    m_quickWidget->setResizeMode(QQuickWidget::SizeRootObjectToView);
    m_quickWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    m_scrollContent = new QWidget();
    m_scrollContent->setStyleSheet("background-color: #1a1a1a;");
    QVBoxLayout* contentLayout = new QVBoxLayout(m_scrollContent);
    contentLayout->setContentsMargins(0, 0, 0, 0);
    contentLayout->addWidget(m_quickWidget);

    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setStyleSheet("QScrollArea { background-color: #1a1a1a; border: none; }");
    m_scrollArea->setWidget(m_scrollContent);
    m_scrollArea->setWidgetResizable(false);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_scrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_scrollArea->setAlignment(Qt::AlignCenter);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(m_scrollArea);
    setLayout(layout);

    connect(m_quickWidget, &QQuickWidget::statusChanged, this,
            [this](QQuickWidget::Status status) {
        if (status != QQuickWidget::Ready)
            return;
        m_rootItem = m_quickWidget->rootObject();
        m_sceneContentItem = m_rootItem->findChild<QQuickItem*>(QStringLiteral("sceneContent"));
        connect(m_rootItem, SIGNAL(backgroundLoadFailed(QString)), this,
                SLOT(onBackgroundLoadFailed(QString)), Qt::QueuedConnection);
        updateZoom();
    });
    m_quickWidget->setSource(QUrl(QStringLiteral("qrc:/empty.qml")));
}

SimplifiedCabView::~SimplifiedCabView()
{
    const QSignalBlocker destructionSignals(this);
    clearHighlight();
    if (m_sceneContentItem) {
        for (auto* child : m_sceneContentItem->childItems()) {
            // Destruction callbacks use the scene maps. Destroy children while
            // those members still exist, before QWidget tears down the root.
            delete child;
        }
    }
}

void SimplifiedCabView::onBackgroundLoadFailed(const QString& source)
{
    if (m_rootItem->property("backgroundSource").toUrl() != QUrl(source))
        return; // Ignore a queued failure from a drawing replaced meanwhile.
    const QString error = "__sceneSettings.backgroundPath: cannot load drawing " + source;
    if (!m_restorationErrors.contains(error)) {
        m_restorationErrors.append(error);
        emit sceneRestorationFailed(m_restorationErrors);
    }
}

void SimplifiedCabView::updateScrollContentSize()
{
    if (!m_scrollContent) return;

    int w = m_baseWidth * m_zoom;
    int h = m_baseHeight * m_zoom;

    // Ограничиваем максимальный размер, чтобы избежать ошибок
    if (w > 10000) w = 10000;
    if (h > 10000) h = 10000;

    m_scrollContent->setMinimumSize(w, h);
    m_scrollContent->resize(w, h);

}

void SimplifiedCabView::updateZoom()
{
    if (!m_rootItem) return;

    m_rootItem->setScale(m_zoom);
    updateScrollContentSize();
}

void SimplifiedCabView::resetView()
{
    m_zoom = 1.0;
    updateZoom();

    if (m_scrollArea) {
        m_scrollArea->horizontalScrollBar()->setValue(0);
        m_scrollArea->verticalScrollBar()->setValue(0);
    }
}

void SimplifiedCabView::wheelEvent(QWheelEvent* event)
{
    if (event->modifiers() & Qt::ControlModifier) {
        double delta = event->angleDelta().y() / 1200.0;
        double newZoom = m_zoom + delta;

        if (newZoom < 0.3) newZoom = 0.3;
        if (newZoom > 3.0) newZoom = 3.0;

        if (newZoom != m_zoom) {
            QWidget* viewport = m_scrollArea ? m_scrollArea->viewport() : nullptr;
            QScrollBar* horizontalBar = m_scrollArea
                    ? m_scrollArea->horizontalScrollBar() : nullptr;
            QScrollBar* verticalBar = m_scrollArea
                    ? m_scrollArea->verticalScrollBar() : nullptr;

            QPointF cursorInViewport;
            QPointF sceneAnchor;
            bool preserveAnchor = viewport && horizontalBar && verticalBar
                    && m_quickWidget && m_rootItem;

            if (preserveAnchor) {
                const QPoint viewportOrigin = viewport->mapTo(this, QPoint(0, 0));
                cursorInViewport = event->position() - QPointF(viewportOrigin);

                const QPoint quickOrigin = m_quickWidget->mapTo(
                            viewport, QPoint(0, 0));
                const QPointF cursorInQuick = cursorInViewport
                        - QPointF(quickOrigin);
                sceneAnchor = m_rootItem->mapFromScene(cursorInQuick);
            }

            m_zoom = newZoom;
            updateZoom();

            if (preserveAnchor) {
                const QPointF anchorInQuick = m_rootItem->mapToScene(sceneAnchor);
                const QPoint quickOrigin = m_quickWidget->mapTo(
                            viewport, QPoint(0, 0));
                const QPointF anchorInViewport = QPointF(quickOrigin)
                        + anchorInQuick;
                const QPointF anchorDelta = anchorInViewport
                        - cursorInViewport;

                horizontalBar->setValue(horizontalBar->value()
                                        + qRound(anchorDelta.x()));
                verticalBar->setValue(verticalBar->value()
                                      + qRound(anchorDelta.y()));
            }
        }

        event->accept();
    } else {
        QWidget::wheelEvent(event);
    }
}

// Only this temporary tree owns newly restored objects until commit. Failed
// restoration destroys it synchronously, without touching the live scene.
struct SimplifiedCabView::PendingScene
{
    QQuickItem content;
    QMap<QObject*, QString> objectPaths;
    QMap<QString, QObject*> objectsById;
    QString filePath;
    QStringList errors;
    qreal documentWidth = 1920;
    qreal documentHeight = 1080;
    int baseWidth = 1920;
    int baseHeight = 1080;
    QUrl backgroundSource;
    QVariant backgroundGeometry;
    qreal backgroundOpacity = 1;
};

bool SimplifiedCabView::loadJsonScene(const QString& path, BindingManager* bindings)
{
    const auto fail = [this, &path](const QStringList& errors) {
        m_restorationErrors = errors;
        m_restorationErrors.prepend(tr("Библиотека компонентов: %1").arg(m_componentLibraryPath));
        m_restorationErrors.prepend(tr("Не удалось загрузить сцену: %1")
                                       .arg(QDir::toNativeSeparators(path)));
        emit sceneRestorationFailed(m_restorationErrors);
        return false;
    };
    if (!m_rootItem)
        return fail({tr("Область сцены ещё не готова.")});

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return fail({file.errorString()});
    const QByteArray bytes = file.readAll();
    if (file.error() != QFileDevice::NoError)
        return fail({file.errorString()});
    QJsonParseError parseError;
    const auto doc = QJsonDocument::fromJson(bytes, &parseError);
    if (parseError.error != QJsonParseError::NoError)
        return fail({tr("JSON, байт %1: %2").arg(parseError.offset).arg(parseError.errorString())});

    PendingScene scene;
    scene.filePath = QFileInfo(path).absoluteFilePath();
    scene.content.setWidth(scene.documentWidth);
    scene.content.setHeight(scene.documentHeight);
    const auto rejectPending = [&scene, &fail](const QStringList& errors) {
        // Error dialogs run a nested event loop. Remove temporary objects before
        // notifying UI so their timers cannot keep running behind the dialog.
        qDeleteAll(scene.content.childItems());
        return fail(errors);
    };
    QVector<QJsonObject> objects;
    auto collect = [&](auto &&self, const QJsonValue &value) -> void {
        if (value.isArray()) {
            for (const auto &entry : value.toArray()) {
                if (!entry.isObject())
                    scene.errors << tr("Запись объекта сцены должна быть объектом JSON.");
                else
                    objects.append(entry.toObject());
            }
        } else if (value.isObject()) {
            for (const auto &entry : value.toObject()) self(self, entry);
        } else {
            scene.errors << tr("Группа сцены должна содержать массив объектов JSON или вложенные группы.");
        }
    };
    collect(collect, doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object()));
    for (int i = 0; i < objects.size(); ++i)
        if (!objects[i].contains("stackingOrder")) objects[i]["stackingOrder"] = i;
    std::stable_sort(objects.begin(), objects.end(), [](const QJsonObject &a, const QJsonObject &b) {
        return a["stackingOrder"].toInt() < b["stackingOrder"].toInt();
    });
    for (const auto &obj : objects)
        if (obj["type"].toString() == "__sceneSettings") createObject(obj, scene);
    for (const auto &obj : objects)
        if (obj["type"].toString() != "__sceneSettings") createObject(obj, scene);
    if (!scene.errors.isEmpty())
        return rejectPending(scene.errors);

    // Bindings are prepared only after all scene resources have restored. A
    // bindings failure keeps both the old scene and its valid save destination.
    if (bindings && !bindings->loadForScene(scene.filePath)) {
        const QFileInfo info(scene.filePath);
        return rejectPending({info.absolutePath() + "/" + info.completeBaseName()
                     + ".bindings.json: " + bindings->lastError()});
    }

    QQuickItem* sceneParent = m_sceneContentItem ? m_sceneContentItem : m_rootItem;
    {
        const QSignalBlocker commitSignals(this);
        clearHighlight();
        for (auto* child : sceneParent->childItems())
            delete child;
        m_objectPaths = std::move(scene.objectPaths);
        m_objectsById = std::move(scene.objectsById);
        for (auto* child : scene.content.childItems()) {
            child->setParent(sceneParent);
            child->setParentItem(sceneParent);
        }
        m_sceneFilePath = scene.filePath;
        m_rootItem->setProperty("documentWidth", scene.documentWidth);
        m_rootItem->setProperty("documentHeight", scene.documentHeight);
        m_rootItem->setProperty("backgroundGeometry", scene.backgroundGeometry);
        m_rootItem->setProperty("backgroundOpacity", scene.backgroundOpacity);
        m_rootItem->setProperty("backgroundSource", scene.backgroundSource);
        m_baseWidth = scene.baseWidth;
        m_baseHeight = scene.baseHeight;
        for (auto* object : m_objectPaths.keys()) {
            auto* item = qobject_cast<QQuickItem*>(object);
            const QRectF bounds = item->mapRectToItem(sceneParent, item->boundingRect());
            m_baseWidth = qMax(m_baseWidth, qCeil(bounds.right()));
            m_baseHeight = qMax(m_baseHeight, qCeil(bounds.bottom()));
            activateObject(item);
        }
        m_restorationErrors.clear();
        resetView();
    }
    emit sceneChanged(m_sceneFilePath);
    return true;
}

void SimplifiedCabView::createObject(const QJsonObject& obj, PendingScene& scene)
{
    if (obj["type"].toString() == QStringLiteral("__sceneSettings")) {
        const auto props = obj["customProperties"].toObject();
        const qreal w = props["documentWidth"].toDouble(1920);
        const qreal h = props["documentHeight"].toDouble(1080);
        if (w > 0 && h > 0) {
            scene.documentWidth = w;
            scene.documentHeight = h;
            scene.content.setWidth(w);
            scene.content.setHeight(h);
            scene.baseWidth = qCeil(w);
            scene.baseHeight = qCeil(h);
        }
        const QString source = props["backgroundPath"].toString();
        if (!source.isEmpty()) {
            const auto geometry = props["backgroundGeometry"].toObject();
            if (geometry["width"].toDouble() <= 0 || geometry["height"].toDouble() <= 0) {
                scene.errors << "__sceneSettings.backgroundGeometry: legacy drawing placement is missing; open and save the scene in Constructor";
                return;
            }
            const QString localPath = source.startsWith("file:") ? QUrl(source).toLocalFile()
                : QFileInfo(source).isAbsolute() ? source
                : QDir(QFileInfo(scene.filePath).absolutePath()).absoluteFilePath(source);
            if (!QFileInfo::exists(localPath)) {
                scene.errors << "__sceneSettings.backgroundPath: cannot open " + localPath;
                return;
            }
            scene.backgroundGeometry = geometry.toVariantMap();
            scene.backgroundOpacity = props["backgroundOpacity"].toDouble(1);
            // Header-only validation misses truncated image data; decoding here
            // prevents announcing success before the drawing can be displayed.
            QImageReader image(localPath);
            if (image.read().isNull()) {
                scene.errors << "__sceneSettings.backgroundPath: " + localPath + ": " + image.errorString();
                return;
            }
            scene.backgroundSource = QUrl::fromLocalFile(localPath);
        }
        return;
    }

    if (m_componentLibraryPath.isEmpty()) {
        scene.errors << tr("Библиотека компонентов не настроена.");
        return;
    }

    const QString componentPathValue = obj["componentPath"].toString().trimmed();
    const QString serializedPath = componentPathValue.isEmpty()
        ? obj["fullPath"].toString().trimmed() // Legacy scenes.
        : componentPathValue;
    const bool hasShape = obj["backgroundShape"].isObject() && obj["backgroundShape"].toObject()["points"].toArray().size() >= 3;
    const QString path = resolveComponentPath(serializedPath);
    if (path.isEmpty() && !hasShape) {
        scene.errors << obj["name"].toString() + ".componentPath: " + serializedPath + " cannot be resolved";
        qWarning() << scene.errors.constLast();
        return;
    }

    QQmlComponent component(m_quickWidget->engine(), hasShape ? QUrl("qrc:/BackgroundShapeInstance.qml") : QUrl::fromLocalFile(path));
    if (!component.isReady()) {
        scene.errors << obj["name"].toString() + ".componentPath: " + serializedPath + ": " + component.errorString();
        qWarning() << scene.errors.constLast();
        return;
    }
    QObject* object = component.create();
    QQuickItem* item = qobject_cast<QQuickItem*>(object);
    if (!item) {
        scene.errors << obj["name"].toString() + ".componentPath: creation failed: " + component.errorString();
        delete object;
        return;
    }
    if (hasShape) {
        item->setProperty("componentService", QVariant::fromValue(static_cast<QObject*>(m_panelGeometry)));
        item->setProperty("shapeOverride", obj["backgroundShape"].toObject().toVariantMap());
        item->setProperty("instanceId", obj["instanceId"].toString());
    }

    item->setParent(&scene.content);
    item->setParentItem(&scene.content);
    item->setProperty("my_type", obj["type"].toString());
    item->setProperty("my_subtype", obj["subtype"].toString());
    item->setProperty("componentPath", serializedPath);
    item->setX(obj["x"].toDouble());
    item->setY(obj["y"].toDouble());
    const qreal userZ = obj["z"].toDouble();
    if (item->property("userZ").isValid())
        item->setProperty("userZ", userZ);
    else
        item->setZ(userZ);
    const bool isTextLabel = item->property("my_subtype").toString() == QStringLiteral("TextLabel");
    if (obj.contains("width"))
        item->setWidth(obj["width"].toDouble());
    if (obj.contains("height"))
        item->setHeight(obj["height"].toDouble());
    item->setRotation(obj["rotation"].toDouble());
    item->setScale(obj.contains("scale") ? obj["scale"].toDouble(1.0) : 1.0);
    item->setProperty("locked", obj["locked"].toBool());

    // Use the same calibration contract as Constructor: component profile
    // unless the document explicitly owns an instance override. Old files
    // with saved mapping properties still own those values.
    bool componentProfileAvailable = false;
    if (item->property("supportsGaugeCalibration").toBool()) {
        QMetaObject::invokeMethod(item, "captureGaugeLegacyProfile");
        const auto props = obj["customProperties"].toObject();
        bool instanceOverride = obj["gaugeInstanceOverride"].toBool();
        if (!obj.contains("gaugeInstanceOverride")) {
            for (const auto &key : props.keys()) {
                QVariant isMapping;
                QMetaObject::invokeMethod(item, "isGaugeMappingProperty", Q_RETURN_ARG(QVariant, isMapping), Q_ARG(QVariant, key));
                instanceOverride = instanceOverride || isMapping.toBool();
            }
        }
        QFile profileFile(QFileInfo(path).absolutePath() + "/" + QFileInfo(path).completeBaseName() + ".gauge.json");
        QVariantMap profile;
        if (profileFile.exists()) {
            QJsonParseError error;
            if (profileFile.open(QIODevice::ReadOnly)) {
                const auto doc = QJsonDocument::fromJson(profileFile.readAll(), &error);
                if (error.error == QJsonParseError::NoError && doc.object()["version"].toInt() == 1 && doc.object()["channels"].isObject()) profile = doc.object().toVariantMap();
            }
            if (profile.isEmpty()) scene.errors << obj["name"].toString() + ".gaugeProfile: invalid " + profileFile.fileName();
        }
        componentProfileAvailable = !profile.value("channels").toMap().isEmpty();
        if (!instanceOverride && componentProfileAvailable)
            QMetaObject::invokeMethod(item, "applyGaugeComponentProfile", Q_ARG(QVariant, profile));
        QMetaObject::invokeMethod(item, "setGaugeScaleState",
            Q_ARG(QVariant, instanceOverride ? "Instance Override" : componentProfileAvailable ? "Component Default" : "Legacy Default"),
            Q_ARG(QVariant, componentProfileAvailable), Q_ARG(QVariant, instanceOverride));
    }

    if (obj.contains("customProperties")) {
        QJsonObject props = obj["customProperties"].toObject();
        QVariantMap customMap = item->property("customProperties").toMap();
        for (const QString& k : props.keys()) {
            // Retired plate option for the three transparent rotary controls.
            if (k == QStringLiteral("showBackground")) {
                const QString key = QDir::fromNativeSeparators(QDir(m_componentLibraryPath).relativeFilePath(path));
                if (key == QStringLiteral("elements/Controls/Other/TpGain/TpGain.qml")
                    || key == QStringLiteral("elements/Controls/Su30/Su30TargetType/Su30TargetType.qml")
                    || key == QStringLiteral("elements/Controls/Su30/Su30HmtdsBright/Su30HmtdsBright.qml"))
                    continue;
            }
            if (item->metaObject()->indexOfProperty(k.toUtf8()) < 0)
                scene.errors << obj["name"].toString() + ".customProperties." + k + ": unsupported by " + serializedPath;
            QVariant isMapping;
            if (obj.contains("gaugeInstanceOverride") && !obj["gaugeInstanceOverride"].toBool()
                && item->property("supportsGaugeCalibration").toBool()) {
                QMetaObject::invokeMethod(item, "isGaugeMappingProperty", Q_RETURN_ARG(QVariant, isMapping), Q_ARG(QVariant, k));
                if (isMapping.toBool()) continue;
            }
            const QVariant value = props[k].toVariant();
            if (isTextLabel) {
                QMetaObject::invokeMethod(item, "setCustomProperty",
                                          Q_ARG(QVariant, k), Q_ARG(QVariant, value));
                customMap[k] = item->property(k.toUtf8());
            } else {
                item->setProperty(k.toUtf8(), value);
                customMap[k] = value;
            }
        }

        if (isTextLabel) {
            QMetaObject::invokeMethod(item, "migrateLegacyAppearance");
            customMap = item->property("customProperties").toMap();
        }

        // Preserve the visual behavior of components that had a built-in
        // nonlinear scale before valueMappingMode was serialized.
        if (!componentProfileAvailable && !props.contains(QStringLiteral("valueMappingMode"))) {
            const QVariant legacyMode = item->property("legacyValueMappingMode");
            if (legacyMode.isValid()) {
                item->setProperty("valueMappingMode", legacyMode);
                customMap[QStringLiteral("valueMappingMode")] = legacyMode;
            }
        }
        item->setProperty("customProperties", customMap);
    }

    item->setOpacity(qBound<qreal>(
        0.0,
        obj.contains(QStringLiteral("opacity"))
            ? obj[QStringLiteral("opacity")].toDouble(1.0)
            : 1.0,
        1.0));

    QString objectId = obj["name"].toString();

    item->setProperty("my_id", objectId);
    item->setProperty("runtimeMode", !m_automaticPlayback);

    if (!objectId.isEmpty()) {
        if (scene.objectsById.contains(objectId)) {
            qDebug() << "WARNING: duplicate object id:" << objectId;
        }

        scene.objectsById[objectId] = item;
        qDebug() << "Registered QML object:" << objectId;
    } else {
        qDebug() << "WARNING: QML object has empty my_id. subtype:"
                 << obj["subtype"].toString();
    }

    scene.objectPaths[item] = path;

    qDebug() << "Created:" << obj["subtype"].toString();
}

void SimplifiedCabView::activateObject(QQuickItem* item)
{
    const QString objectId = item->property("my_id").toString();
    const QString itemType = item->property("my_type").toString();

    if (itemType == QStringLiteral("ExternalWindowScreen")
            || item->property("supportsWindowCapture").toBool()) {
        attachExternalWindowCapture(item);
    }

    const bool signalConnected = connect(
        item,
        SIGNAL(userPropertyChanged(QString,QVariant)),
        this,
        SLOT(onSceneComponentUserPropertyChanged(QString,QVariant)),
        Qt::UniqueConnection
        );

    if (!signalConnected) {
        qWarning() << "Scene component does not expose userPropertyChanged:"
                   << objectId << item->property("my_subtype").toString();
    }

    item->setAcceptedMouseButtons(Qt::LeftButton);
    item->setFlag(QQuickItem::ItemHasContents, true);
    item->setFlag(QQuickItem::ItemAcceptsDrops, true);

    item->installEventFilter(this);
    for (auto* child : item->childItems()) {
        child->installEventFilter(this);
    }

    connect(item, &QObject::destroyed,
            this, [this, item, objectId]() {
                m_objectPaths.remove(item);
                if (m_objectsById.value(objectId, nullptr) == item)
                    m_objectsById.remove(objectId);
                if (m_highlightedItem == item)
                    clearHighlight();
            });

}

void SimplifiedCabView::attachExternalWindowCapture(QQuickItem* item)
{
    if (!item || !m_quickWidget || !m_quickWidget->engine())
        return;

    QQmlComponent captureComponent(
        m_quickWidget->engine(),
        QUrl(m_displayTestEnabled ? QStringLiteral("qrc:/DisplayKeyTest.qml")
                                  : QStringLiteral("qrc:/ExternalWindowCaptureLayer.qml")));
    if (!captureComponent.isReady()) {
        qWarning() << "External window capture layer error:"
                   << captureComponent.errorString();
        return;
    }

    QStringList excludedWindowTitles;
    const QWidgetList topLevelWidgets = QApplication::topLevelWidgets();
    for (QWidget* widget : topLevelWidgets) {
        if (widget && !widget->windowTitle().trimmed().isEmpty())
            excludedWindowTitles.append(widget->windowTitle());
    }

    QVariantMap initialProperties;
    initialProperties.insert(
        QStringLiteral("targetItem"),
        QVariant::fromValue(item));
    if (m_displayTestEnabled)
        initialProperties.insert(QStringLiteral("hostView"), QVariant::fromValue(this));
    else
        initialProperties.insert(QStringLiteral("excludedWindowTitles"), excludedWindowTitles);

    QObject* captureObject =
        captureComponent.createWithInitialProperties(initialProperties);
    QQuickItem* captureItem = qobject_cast<QQuickItem*>(captureObject);
    if (!captureItem) {
        qWarning() << "Cannot create external window capture layer:"
                   << captureComponent.errorString();
        delete captureObject;
        return;
    }

    QQuickItem* screenArea = item->findChild<QQuickItem*>(
        QStringLiteral("externalWindowScreenArea"));
    if (!screenArea) {
        qWarning() << "ExternalWindowScreen has no runtime screen area";
        delete captureObject;
        return;
    }

    captureItem->setParent(screenArea);
    captureItem->setParentItem(screenArea);
}

bool SimplifiedCabView::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::MouseButtonPress) {
        QQuickItem* item = qobject_cast<QQuickItem*>(watched);
        while (item) {
            if (m_objectPaths.contains(item)) {
                qDebug() << "Selected:" << item->property("my_subtype").toString();
                emit objectSelected(item);
                return false;
            }
            item = item->parentItem();
        }
    }
    return QWidget::eventFilter(watched, event);
}

void SimplifiedCabView::onSceneComponentUserPropertyChanged(
    const QString& propertyName,
    const QVariant& value)
{
    QObject* item = sender();
    if (!item || !m_objectPaths.contains(item))
        return;

    const QString objectId = item->property("my_id").toString();
    if (objectId.isEmpty()) {
        qWarning() << "Scene component user change ignored: object ID is empty";
        return;
    }

    emit userPropertyChanged(objectId, propertyName, value);
}

QObject* SimplifiedCabView::objectById(const QString& id) const
{
    return m_objectsById.value(id, nullptr);
}

bool SimplifiedCabView::highlightObject(const QString& objectId)
{
    clearHighlight();

    QQuickItem* item = qobject_cast<QQuickItem*>(objectById(objectId));
    if (!item || !m_rootItem || !m_quickWidget || !m_quickWidget->engine())
        return false;

    QQmlComponent component(m_quickWidget->engine());
    component.setData(R"(
        import QtQuick 2.15
        Rectangle {
            color: "#0800dfff"
            border.color: "#00dfff"
            border.width: 3
            radius: 3
            enabled: false
        }
    )", QUrl(QStringLiteral("qrc:/BindingEditorHighlight.qml")));

    QObject* overlayObject = component.create();
    QQuickItem* overlay = qobject_cast<QQuickItem*>(overlayObject);
    if (!overlay) {
        qWarning() << "Cannot create binding editor highlight overlay:"
                   << component.errorString();
        delete overlayObject;
        return false;
    }

    overlay->setParent(m_rootItem);
    overlay->setParentItem(m_rootItem);
    overlay->setAcceptedMouseButtons(Qt::NoButton);
    overlay->setZ(std::numeric_limits<qreal>::max());

    m_highlightedItem = item;
    m_highlightOverlay = overlay;
    m_highlightedObjectId = objectId;

    connectHighlightTracking();
    updateHighlightGeometry();
    return true;
}

void SimplifiedCabView::clearHighlight()
{
    for (const QMetaObject::Connection& connection : m_highlightConnections)
        disconnect(connection);
    m_highlightConnections.clear();

    if (m_highlightOverlay) {
        m_highlightOverlay->setVisible(false);
        m_highlightOverlay->deleteLater();
    }

    m_highlightOverlay.clear();
    m_highlightedItem.clear();
    m_highlightedObjectId.clear();
}

QString SimplifiedCabView::highlightedObjectId() const
{
    return m_highlightedObjectId;
}

void SimplifiedCabView::connectHighlightTracking()
{
    QQuickItem* item = m_highlightedItem.data();
    while (item) {
        m_highlightConnections.append(connect(
            item, &QQuickItem::xChanged,
            this, &SimplifiedCabView::updateHighlightGeometry));
        m_highlightConnections.append(connect(
            item, &QQuickItem::yChanged,
            this, &SimplifiedCabView::updateHighlightGeometry));
        m_highlightConnections.append(connect(
            item, &QQuickItem::widthChanged,
            this, &SimplifiedCabView::updateHighlightGeometry));
        m_highlightConnections.append(connect(
            item, &QQuickItem::heightChanged,
            this, &SimplifiedCabView::updateHighlightGeometry));
        m_highlightConnections.append(connect(
            item, &QQuickItem::scaleChanged,
            this, &SimplifiedCabView::updateHighlightGeometry));
        m_highlightConnections.append(connect(
            item, &QQuickItem::rotationChanged,
            this, &SimplifiedCabView::updateHighlightGeometry));
        m_highlightConnections.append(connect(
            item, &QQuickItem::visibleChanged,
            this, &SimplifiedCabView::updateHighlightGeometry));

        if (item == m_highlightedItem) {
            m_highlightConnections.append(connect(
                item, &QObject::destroyed,
                this, &SimplifiedCabView::clearHighlight));
        }

        if (item == m_rootItem)
            break;
        item = item->parentItem();
    }
}

void SimplifiedCabView::updateHighlightGeometry()
{
    if (!m_highlightedItem || !m_highlightOverlay || !m_rootItem)
        return;

    constexpr qreal margin = 4.0;
    const QRectF localRect(-margin,
                           -margin,
                           m_highlightedItem->width() + 2.0 * margin,
                           m_highlightedItem->height() + 2.0 * margin);
    const QRectF rootRect = m_highlightedItem->mapRectToItem(m_rootItem, localRect);

    m_highlightOverlay->setX(rootRect.x());
    m_highlightOverlay->setY(rootRect.y());
    m_highlightOverlay->setWidth(rootRect.width());
    m_highlightOverlay->setHeight(rootRect.height());
    m_highlightOverlay->setVisible(m_highlightedItem->isVisible()
                                   && rootRect.width() > 0.0
                                   && rootRect.height() > 0.0);
}

void SimplifiedCabView::setSignalsOnly(bool enabled)
{
    if (m_signalsOnly == enabled)
        return;
    m_signalsOnly = enabled;
    emit signalsOnlyChanged();
}

void SimplifiedCabView::setAutomaticPlayback(bool automatic)
{
    if (m_automaticPlayback == automatic)
        return;
    m_automaticPlayback = automatic;
    for (auto* object : std::as_const(m_objectsById))
        object->setProperty("runtimeMode", !automatic);
}

bool SimplifiedCabView::setObjectCustomProperty(const QString& objectId,
                                                const QString& propertyName,
                                                const QVariant& value)
{
    QObject* obj = objectById(objectId);

    if (!obj) {
        return false;
    }

    // A rejected write (for example a read-only property) is not a delivery;
    // leave customProperties untouched so the bridge can retry it.
    if (!obj->setProperty(propertyName.toUtf8().constData(), value))
        return false;

    QVariantMap customProps = obj->property("customProperties").toMap();
    customProps[propertyName] = value;
    obj->setProperty("customProperties", customProps);

    QMetaObject::invokeMethod(
        obj,
        "setCustomProperty",
        Q_ARG(QVariant, QVariant(propertyName)),
        Q_ARG(QVariant, value)
        );

    return true;
}
QStringList SimplifiedCabView::objectIds() const
{
    return m_objectsById.keys();
}
QStringList SimplifiedCabView::customPropertiesForObject(const QString& objectId) const
{
    QObject* obj = objectById(objectId);

    if (!obj)
        return {};

    QVariantMap customProps = obj->property("customProperties").toMap();

    return customProps.keys();
}
QVariantList SimplifiedCabView::objectsForUi() const
{
    QVariantList result;

    for (auto it = m_objectsById.constBegin(); it != m_objectsById.constEnd(); ++it) {
        QObject* obj = it.value();

        if (!obj)
            continue;

        QVariantMap item;
        item["id"] = it.key();
        item["type"] = obj->property("my_type").toString();
        item["subtype"] = obj->property("my_subtype").toString();

        QVariantMap customProps = obj->property("customProperties").toMap();
        const QVariantMap propertySchema = obj->property("propertySchema").toMap();
        const bool schemaDefinesBindingContract = !propertySchema.isEmpty();

        QVariantList properties;
        for (auto propIt = customProps.constBegin(); propIt != customProps.constEnd(); ++propIt) {
            // Components with schema explicitly opt into metadata-driven
            // binding suggestions. Components without schema retain the old
            // show-all behavior for backward compatibility.
            if (schemaDefinesBindingContract) {
                const QVariantMap metadata = propertySchema.value(propIt.key()).toMap();
                if (!metadata.value(QStringLiteral("bindable"), false).toBool())
                    continue;
            }
            QVariantMap prop;
            prop["name"] = propIt.key();
            const QVariantMap metadata = propertySchema.value(propIt.key()).toMap();
            prop["displayName"] = metadata.value("displayName",
                                                metadata.value("label", propIt.key()));
            prop["value"] = propIt.value();
            properties.append(prop);
        }

        item["properties"] = properties;

        result.append(item);
    }

    return result;
}
void SimplifiedCabView::clearScene()
{
    clearHighlight();

    if (!m_rootItem)
        return;

    QQuickItem* sceneParent = m_sceneContentItem
        ? m_sceneContentItem : m_rootItem;
    for (QQuickItem* child : sceneParent->childItems()) {
        if (child)
            child->deleteLater();
    }

    m_objectPaths.clear();
    m_objectsById.clear();
    m_sceneFilePath.clear();
    m_restorationErrors.clear();
    m_rootItem->setProperty("backgroundSource", QUrl());
    m_rootItem->setProperty("backgroundGeometry", QVariant());
    m_rootItem->setProperty("backgroundOpacity", 1.0);
    m_rootItem->setProperty("documentWidth", 1920.0);
    m_rootItem->setProperty("documentHeight", 1080.0);
    m_baseWidth = 1920;
    m_baseHeight = 1080;

    resetView();

    qDebug() << "Scene cleared";
    emit sceneChanged(QString());
}
void SimplifiedCabView::setComponentLibraryPath(const QString& path)
{
    const QString normalizedPath = path.isEmpty() ? QString() : QDir(path).absolutePath();
    if (m_componentLibraryPath == normalizedPath)
        return;
    setComponentLibraryImports(*m_quickWidget->engine(), m_componentLibraryPath, normalizedPath);
    m_componentLibraryPath = normalizedPath;
}

QString SimplifiedCabView::componentLibraryPath() const
{
    return m_componentLibraryPath;
}

void SimplifiedCabView::setCockpitLanguage(const QString& language)
{
    m_quickWidget->engine()->setUiLanguage(language);
}

QString SimplifiedCabView::resolveComponentPath(const QString& componentPath) const
{
    if (componentPath.isEmpty() || m_componentLibraryPath.isEmpty())
        return QString();

    const QString normalized = QDir::fromNativeSeparators(componentPath);
    const QFileInfo serializedInfo(normalized);

    QString relativePath;
    if (!serializedInfo.isAbsolute()) {
        relativePath = normalized;
    } else {
        // Constructor versions that generated panels returned an absolute path.
        // Recover its stable ComponentLibrary-relative suffix so the same scene
        // works after the library/application is moved or deployed elsewhere.
        const QString marker = QStringLiteral("/ComponentLibrary/");
        const int markerIndex = normalized.lastIndexOf(
            marker, -1, Qt::CaseInsensitive);
        if (markerIndex >= 0)
            relativePath = normalized.mid(markerIndex + marker.size());
        else if (serializedInfo.isFile())
            // Genuinely external legacy assets have no library identity.
            return serializedInfo.absoluteFilePath();
    }

    if (relativePath.isEmpty())
        return QString();

    const QDir libraryDir(m_componentLibraryPath);
    const QString candidate = QFileInfo(
        libraryDir.absoluteFilePath(relativePath)).absoluteFilePath();
    const QString relativeCandidate = QDir::fromNativeSeparators(
        libraryDir.relativeFilePath(candidate));
    if (QDir::isAbsolutePath(relativeCandidate)
        || relativeCandidate == QStringLiteral("..")
        || relativeCandidate.startsWith(QStringLiteral("../"))) {
        return QString();
    }

    if (!QFileInfo(candidate).isFile())
        return QString();

    if (serializedInfo.isAbsolute()) {
        qDebug() << "Component path remapped by ComponentLibrary-relative path:"
                 << componentPath << "->" << candidate;
    }
    return candidate;
}
