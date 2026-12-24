#include "simplifielcabview.h"
#include "componentlibraryimports.h"
#include "bindingmanager.h"
#include "scenefile.h"
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QMetaMethod>
#include <QHelpEvent>
#include <QToolTip>
#include <QSignalBlocker>
#include "panelshapegeometry.h"
#include "qscrollbar.h"
#include <QQmlComponent>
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

    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setFrameShape(QFrame::NoFrame);
    m_scrollArea->setObjectName("workspace");
    m_scrollArea->setWidget(m_quickWidget);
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
        m_highlightOverlay = m_rootItem->findChild<QQuickItem*>("selectionFrame");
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
    int w = m_baseWidth * m_zoom;
    int h = m_baseHeight * m_zoom;

    // Ограничиваем максимальный размер, чтобы избежать ошибок
    if (w > 10000) w = 10000;
    if (h > 10000) h = 10000;

    m_quickWidget->setMinimumSize(w, h);
    m_quickWidget->resize(w, h);
}

void SimplifiedCabView::updateZoom()
{
    if (!m_rootItem) return;

    m_rootItem->setScale(m_zoom);
    updateScrollContentSize();
    emit zoomChanged(zoomPercent());
}

void SimplifiedCabView::resetView()
{
    if (m_operator) {
        fitPanel();
        return;
    }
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

            m_fit = false;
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
    QHash<QUrl, QQmlComponent*> components;
    QMap<QObject*, QString> objectPaths;
    QMap<QString, QObject*> objectsById;
    QString filePath;
    QStringList errors;
    qreal documentWidth = 1920;
    qreal documentHeight = 1080;
    QUrl backgroundSource;
    QVariant backgroundGeometry;
    qreal backgroundOpacity = 1;
};

bool SimplifiedCabView::loadJsonScene(const QString& path, BindingManager* bindings,
                                      const QString& bindingFile)
{
    QString error;
    const auto groups = SceneFile::read(path, error);
    if (!error.isEmpty())
        return sceneError(path, {error});

    QVector<QJsonObject> objects;
    for (const auto& group : groups) {
        for (const auto& entry : group.second) {
            auto object = entry.toObject();
            if (!object.contains("type") && !group.first.isEmpty())
                object["type"] = group.first;
            if (!object.contains("stackingOrder"))
                object["stackingOrder"] = objects.size();
            objects.append(object);
        }
    }
    std::stable_sort(objects.begin(), objects.end(), [](const QJsonObject &a, const QJsonObject &b) {
        return a["stackingOrder"].toInt() < b["stackingOrder"].toInt();
    });
    return restoreScene(path, objects, bindings, bindingFile);
}

bool SimplifiedCabView::loadSceneCopy(const SimplifiedCabView& source)
{
    // Use the records already committed to the working scene, even if its file changed since opening.
    setComponentLibraryPath(source.componentLibraryPath());
    setCockpitLanguage(source.m_quickWidget->engine()->uiLanguage());
    return restoreScene(source.scenePath(), source.m_sceneRecords, nullptr);
}

bool SimplifiedCabView::sceneError(const QString& path, const QStringList& errors)
{
    m_restorationErrors = errors;
    m_restorationErrors.prepend(tr("Библиотека компонентов: %1").arg(m_componentLibraryPath));
    m_restorationErrors.prepend(tr("Не удалось загрузить сцену: %1").arg(QDir::toNativeSeparators(path)));
    emit sceneRestorationFailed(m_restorationErrors);
    return false;
}

bool SimplifiedCabView::restoreScene(const QString& path, const QVector<QJsonObject>& objects,
                                     BindingManager* bindings, const QString& bindingFile)
{
    if (!m_rootItem)
        return sceneError(path, {tr("Область сцены ещё не готова.")});
    PendingScene scene;
    scene.filePath = QFileInfo(path).absoluteFilePath();
    scene.content.setWidth(scene.documentWidth);
    scene.content.setHeight(scene.documentHeight);
    const auto rejectPending = [this, &scene, &path](const QStringList& errors) {
        // A nested error dialog must not leave the temporary component timers running.
        qDeleteAll(scene.content.childItems());
        return sceneError(path, errors);
    };
    for (const auto &obj : objects)
        if (obj["type"].toString() == "__sceneSettings") createObject(obj, scene);
    for (const auto &obj : objects)
        if (obj["type"].toString() != "__sceneSettings") createObject(obj, scene);
    if (!scene.errors.isEmpty())
        return rejectPending(scene.errors);

    // Bindings are prepared only after all scene resources have restored. A
    // bindings failure keeps both the old scene and its valid save destination.
    if (bindings) {
        // sceneChanged publishes the new objects and their bindings as one transaction.
        const QSignalBlocker staging(bindings);
        if (bindingFile.isEmpty()) {
            if (!bindings->loadForScene(scene.filePath))
                return rejectPending({SceneFile::bindingsPath(QFileInfo(scene.filePath)) + ": " + bindings->lastError()});
        } else {
            BindingManager document;
            if (!document.loadFromJson(bindingFile))
                return rejectPending({bindingFile + ": " + document.lastError()});
            bindings->swapDocument(document);
        }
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
        m_sceneRecords = objects;
        m_rootItem->setProperty("documentWidth", scene.documentWidth);
        m_rootItem->setProperty("documentHeight", scene.documentHeight);
        m_rootItem->setProperty("backgroundGeometry", scene.backgroundGeometry);
        m_rootItem->setProperty("backgroundOpacity", scene.backgroundOpacity);
        m_rootItem->setProperty("backgroundSource", scene.backgroundSource);
        // The drawing and instruments can extend left or above the document origin.
        // Shift them together, leaving the coordinates stored by Constructor unchanged.
        QRectF extent(0, 0, scene.documentWidth, scene.documentHeight);
        if (!scene.backgroundSource.isEmpty()) {
            const auto geometry = scene.backgroundGeometry.toMap();
            extent |= QRectF(geometry["x"].toDouble(), geometry["y"].toDouble(),
                             geometry["width"].toDouble(), geometry["height"].toDouble());
        }
        for (auto* object : m_objectPaths.keys()) {
            auto* item = qobject_cast<QQuickItem*>(object);
            extent |= item->mapRectToItem(sceneParent, item->boundingRect());
            activateObject(item);
        }
        const QRect bounds = extent.toAlignedRect();
        m_rootItem->setProperty("documentOffset", -QPointF(bounds.topLeft()));
        m_baseWidth = bounds.width();
        m_baseHeight = bounds.height();
        m_restorationErrors.clear();
        m_channels = SceneChannels(m_objectsById);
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

    // Reuse component definitions within this load only. A reload can point to another library.
    const auto url = hasShape ? QUrl("qrc:/BackgroundShapeInstance.qml") : QUrl::fromLocalFile(path);
    auto*& component = scene.components[url];
    if (!component)
        component = new QQmlComponent(m_quickWidget->engine(), url, &scene.content);
    if (!component->isReady()) {
        scene.errors << obj["name"].toString() + ".componentPath: " + serializedPath + ": " + component->errorString();
        qWarning() << scene.errors.constLast();
        return;
    }
    QObject* object = component->create();
    QQuickItem* item = qobject_cast<QQuickItem*>(object);
    if (!item) {
        scene.errors << obj["name"].toString() + ".componentPath: creation failed: " + component->errorString();
        delete object;
        return;
    }
    if (hasShape) {
        // Viewer captures the hidden scene once, before the first window frame.
        // Finish the static panel geometry with that frame, including on the GPU backend.
        if (auto* shape = item->findChild<QQuickItem*>("backgroundVectorShape"))
            shape->setProperty("asynchronous", false);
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

    captureItem->setProperty("viewerLayer", true);
    captureItem->setParent(screenArea);
    captureItem->setParentItem(screenArea);
}

QQuickItem* SimplifiedCabView::componentAt(const QPointF& point) const
{
    QQuickItem* hit = nullptr;
    // Channels are grouped by component. Hit-test a multi-channel instrument only once.
    QString last;
    for (const auto& ch : m_channels.dynamic()) {
        if (last == ch.id)
            continue;
        last = ch.id;
        auto* item = qobject_cast<QQuickItem*>(objectById(ch.id));
        if (!item || !item->isVisible() || item->opacity() <= 0
            || !item->contains(item->mapFromScene(point)))
            continue;
        if (!hit || item->z() > hit->z()) {
            hit = item;
        } else if (item->z() == hit->z()) {
            // Scene items share a parent. At equal z Qt paints later siblings on top.
            const auto siblings = item->parentItem()->childItems();
            if (siblings.indexOf(item) > siblings.indexOf(hit))
                hit = item;
        }
    }
    return hit;
}

QString SimplifiedCabView::componentIdAt(const QPointF& documentPoint) const
{
    const auto* hit = componentAt(m_rootItem->mapToScene(documentPoint));
    return hit ? hit->property("my_id").toString() : QString();
}

bool SimplifiedCabView::eventFilter(QObject* watched, QEvent* event)
{
    if (m_operator && watched == m_quickWidget) {
        // Multi-control components name their child buttons and dials after
        // their bindable property. Use the same selection in read and write.
        const auto selectAt = [this](QQuickItem* hit, const QPointF& point) {
            const auto id = hit->property("my_id").toString();
            QString key;
            auto* item = hit;
            while (item) {
                if (m_channels.find(id, item->objectName()))
                    key = item->objectName();
                const auto p = item->mapFromScene(point);
                item = item->childAt(p.x(), p.y());
            }
            emit objectSelected(hit, key);
        };
        if (event->type() == QEvent::ToolTip) {
            auto* help = static_cast<QHelpEvent*>(event);
            auto* hit = componentAt(help->pos());
            if (!hit) {
                QToolTip::hideText();
                return true;
            }
            const auto id = hit->property("my_id").toString();
            QStringList lines { componentTitle(id) };
            const auto caption = componentCaption(id);
            if (!caption.isEmpty())
                lines << caption;
            for (const auto& ch : m_channels.dynamic()) {
                if (ch.id != id)
                    continue;
                if (lines.size() >= 5) {
                    lines << tr("Остальные свойства — в списке приборов");
                    break;
                }
                lines << ch.title + " · " + ch.label(hit->property(ch.key.toUtf8()));
            }
            lines << (writable(id) ? commandHint(id) : tr("Щелчок покажет свойства без записи"));
            QToolTip::showText(help->globalPos(), lines.join("\n").toHtmlEscaped().replace("\n", "<br>"),
                               m_quickWidget, hit->mapRectToScene(hit->boundingRect()).toAlignedRect());
            return true;
        }
        if (event->type() == QEvent::Wheel) {
            auto* wheel = static_cast<QWheelEvent*>(event);
            if (wheel->modifiers() & Qt::ControlModifier) {
                QWheelEvent translated(mapFromGlobal(wheel->globalPosition()), wheel->globalPosition(),
                    wheel->pixelDelta(), wheel->angleDelta(), wheel->buttons(), wheel->modifiers(),
                    wheel->phase(), wheel->inverted());
                wheelEvent(&translated);
                return true;
            }
            auto* hit = componentAt(wheel->position());
            if (!hit || !m_writable.contains(hit->property("my_id").toString()))
                return true;
            selectAt(hit, wheel->position());
        }
        if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick
            || event->type() == QEvent::MouseMove || event->type() == QEvent::MouseButtonRelease) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            auto* h = m_scrollArea->horizontalScrollBar();
            auto* v = m_scrollArea->verticalScrollBar();
            if (m_panning) {
                if (event->type() == QEvent::MouseButtonRelease || !mouse->buttons()) {
                    m_panning = false;
                    m_quickWidget->unsetCursor();
                } else {
                    const auto delta = m_panOrigin - mouse->globalPosition().toPoint();
                    h->setValue(delta.x());
                    v->setValue(delta.y());
                }
                return true;
            }
            if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick) {
                auto* hit = componentAt(mouse->position());
                if (mouse->button() == Qt::MiddleButton || (!hit && mouse->button() == Qt::LeftButton)) {
                    m_panOrigin = mouse->globalPosition().toPoint() + QPoint(h->value(), v->value());
                    m_panning = true;
                    m_quickWidget->setCursor(Qt::ClosedHandCursor);
                    return true;
                }
                if (hit && mouse->button() == Qt::LeftButton) {
                    selectAt(hit, mouse->position());
                    return !m_writable.contains(hit->property("my_id").toString());
                }
                return true;
            }
            if (event->type() == QEvent::MouseMove && !mouse->buttons()) {
                auto* hit = componentAt(mouse->position());
                const auto shape = !hit ? Qt::OpenHandCursor
                    : writable(hit->property("my_id").toString()) ? Qt::PointingHandCursor : Qt::WhatsThisCursor;
                if (m_quickWidget->cursor().shape() != shape)
                    m_quickWidget->setCursor(shape);
            }
            if (m_writable.isEmpty())
                return true;
        }
    }
    if (!m_operator && event->type() == QEvent::MouseButtonPress) {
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
    if (!item || !m_highlightOverlay)
        return false;

    m_highlightedItem = item;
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

    if (m_highlightOverlay)
        m_highlightOverlay->setVisible(false);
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

    const auto rootRect = componentBounds(m_highlightedObjectId);

    m_highlightOverlay->setX(rootRect.x());
    m_highlightOverlay->setY(rootRect.y());
    m_highlightOverlay->setWidth(rootRect.width());
    m_highlightOverlay->setHeight(rootRect.height());
    m_highlightOverlay->setVisible(!rootRect.isEmpty());
}

void SimplifiedCabView::setSignalsOnly(bool enabled)
{
    if (m_signalsOnly == enabled)
        return;
    m_signalsOnly = enabled;
    emit signalsOnlyChanged();
}

QHash<QString, QJsonObject> SimplifiedCabView::sceneValues() const
{
    QHash<QString, QJsonObject> values;
    for (const auto& record : m_sceneRecords)
        values.insert(record["name"].toString(), record["customProperties"].toObject());
    return values;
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

    // The component setter owns customProperties. Replacing its entire map
    // first also re-runs settings restoration on every needle movement.
    const auto* meta = obj->metaObject();
    const int setter = meta->indexOfMethod("setCustomProperty(QVariant,QVariant)");
    if (setter >= 0)
        return meta->method(setter).invoke(obj, Qt::DirectConnection,
            Q_ARG(QVariant, QVariant(propertyName)), Q_ARG(QVariant, value));

    // Plain scene items may expose a property map without the library setter.
    if (meta->indexOfProperty("customProperties") >= 0) {
        auto properties = obj->property("customProperties").toMap();
        properties[propertyName] = value;
        obj->setProperty("customProperties", properties);
    }

    return true;
}
QStringList SimplifiedCabView::objectIds() const
{
    return m_objectsById.keys();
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
    m_channels = {};
    m_writable.clear();
    m_rootItem->setProperty("markers", QVariantList());
    m_sceneFilePath.clear();
    m_sceneRecords.clear();
    m_restorationErrors.clear();
    m_rootItem->setProperty("backgroundSource", QUrl());
    m_rootItem->setProperty("backgroundGeometry", QVariant());
    m_rootItem->setProperty("backgroundOpacity", 1.0);
    m_rootItem->setProperty("documentOffset", QPointF());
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
    m_channels = SceneChannels(m_objectsById);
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

void SimplifiedCabView::setDisplayTestEnabled(bool enabled)
{
    if (m_displayTestEnabled == enabled)
        return;
    m_displayTestEnabled = enabled;
    for (auto* object : std::as_const(m_objectsById)) {
        auto* item = qobject_cast<QQuickItem*>(object);
        if (!item
            || !(item->property("supportsWindowCapture").toBool()
                || item->property("my_type").toString() == "ExternalWindowScreen"))
            continue;
        if (auto* area = item->findChild<QQuickItem*>("externalWindowScreenArea"))
            for (auto* child : area->childItems())
                if (child->property("viewerLayer").toBool())
                    delete child;
        attachExternalWindowCapture(item);
    }
}

void SimplifiedCabView::setAppearance(const QVariantMap& colors)
{
    m_quickWidget->setClearColor(QColor(colors["workspace"].toString()));
    m_rootItem->setProperty("markerColor", QColor(colors["link"].toString()));
}

void SimplifiedCabView::setOperatorView(bool enabled)
{
    m_operator = enabled;
    m_rootItem->setProperty("operatorView", enabled);
    if (enabled) {
        m_quickWidget->setMouseTracking(true);
        m_quickWidget->installEventFilter(this);
        fitPanel();
    } else {
        m_quickWidget->removeEventFilter(this);
        resetView();
    }
}

QImage SimplifiedCabView::scenePreview() const
{
    if (scenePath().isEmpty())
        return {};

    // Render the whole document once, without the operator's selection and control markers.
    // A zoomed viewport can exceed the GPU readback budget, or be too small before first show.
    const auto size = m_quickWidget->size();
    const auto ratio = m_quickWidget->devicePixelRatioF();
    const auto pixels = size * ratio;
    const auto target = sceneSize().scaled(QSize(1600, 1100) / ratio, Qt::KeepAspectRatio);
    const bool resize = qint64(pixels.width()) * pixels.height() > 4096 * 2160
        || size.width() < target.width() / 2 || size.height() < target.height() / 2;
    const auto minimum = m_quickWidget->minimumSize();
    auto* h = m_scrollArea->horizontalScrollBar();
    auto* v = m_scrollArea->verticalScrollBar();
    const QPoint scroll(h->value(), v->value());
    m_rootItem->setProperty("previewing", true);
    if (resize) {
        m_quickWidget->setMinimumSize(target);
        m_quickWidget->resize(target);
        m_rootItem->setScale(qMin(double(target.width()) / m_baseWidth, double(target.height()) / m_baseHeight));
    }
    // A hidden QQuickWidget defers its resize until shown. Deliver it before reading the
    // framebuffer, or the document and its highlight will use different coordinate systems.
    if (m_quickWidget->testAttribute(Qt::WA_PendingResizeEvent))
        m_quickWidget->grab(QRect(0, 0, 1, 1));
    // A QWidget grab may return the previous frame, including the old yellow selection.
    const auto image = m_quickWidget->grabFramebuffer();
    if (resize) {
        m_rootItem->setScale(m_zoom);
        m_quickWidget->setMinimumSize(minimum);
        m_quickWidget->resize(size);
        h->setValue(scroll.x());
        v->setValue(scroll.y());
    }
    m_rootItem->setProperty("previewing", false);
    return image;
}

QTransform SimplifiedCabView::previewTransform(const QSize& size) const
{
    const auto scene = sceneSize();
    const auto area = QRect(QPoint(), size).adjusted(10, 10, -10, -10);
    const auto scale = qMin(double(area.width()) / scene.width(), double(area.height()) / scene.height());
    QTransform transform;
    transform.translate((size.width() - scene.width() * scale) / 2,
                        (size.height() - scene.height() * scale) / 2);
    return transform.scale(scale, scale);
}

QPixmap SimplifiedCabView::instrumentPreview(const QImage& image, const QString& id, const QSize& size, qreal ratio) const
{
    const auto transform = previewTransform(size);
    QPixmap result(size * ratio);
    result.setDevicePixelRatio(ratio);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const auto scene = transform.mapRect(QRectF(QPointF(), sceneSize()));
    painter.drawImage(scene, image);
    const auto bounds = componentBounds(id);
    if (!bounds.isEmpty()) {
        // Keep even the smallest lamp visible at fit-to-window scale.
        const auto frame = transform.mapRect(bounds).adjusted(-6, -6, 6, 6);
        QPainterPath shade;
        shade.addRoundedRect(QRect(QPoint(), size), 12, 12);
        shade.addRoundedRect(frame, 5, 5);
        painter.fillPath(shade, QColor(0, 0, 0, 65));
        painter.setPen(QPen(QColor("#101820"), 6));
        painter.drawRoundedRect(frame, 5, 5);
        painter.setPen(QPen(QColor("#ffea35"), 3));
        painter.drawRoundedRect(frame, 5, 5);
    }
    painter.end();
    return result;
}

void SimplifiedCabView::fitPanel()
{
    m_fit = true;
    const auto size = m_scrollArea->maximumViewportSize();
    if (size.width() < 10 || size.height() < 10)
        return;
    m_fitZoom = qMin(double(size.width() - 2) / m_baseWidth, double(size.height() - 2) / m_baseHeight);
    m_zoom = m_fitZoom;
    updateZoom();
}

void SimplifiedCabView::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (m_operator && m_fit)
        fitPanel();
}

void SimplifiedCabView::changeZoom(double factor)
{
    m_fit = false;
    auto* viewport = m_scrollArea->viewport();
    const auto mid = viewport->rect().center();
    const auto point = m_rootItem->mapFromScene(m_quickWidget->mapFrom(viewport, mid));
    m_zoom = qBound(m_fitZoom * .5, m_zoom * factor, qMax(3., m_fitZoom));
    updateZoom();
    m_scrollArea->horizontalScrollBar()->setValue(qRound(point.x() * m_zoom) - mid.x());
    m_scrollArea->verticalScrollBar()->setValue(qRound(point.y() * m_zoom) - mid.y());
}

void SimplifiedCabView::focusObject(const QString& id)
{
    auto* item = qobject_cast<QQuickItem*>(objectById(id));
    if (!item)
        return;
    const auto point = item->mapToItem(m_rootItem, item->boundingRect().center());
    changeZoom(2.4 * m_fitZoom / m_zoom);
    const auto mid = m_scrollArea->viewport()->rect().center();
    m_scrollArea->horizontalScrollBar()->setValue(qRound(point.x() * m_zoom) - mid.x());
    m_scrollArea->verticalScrollBar()->setValue(qRound(point.y() * m_zoom) - mid.y());
}

void SimplifiedCabView::setWritableProperties(const QHash<QString, QStringList>& properties)
{
    if (m_writable == properties)
        return;
    m_writable = properties;
    m_quickWidget->unsetCursor();
    setMarkers(m_markers);
}

QString SimplifiedCabView::commandHint(const QString& id, const QString& property) const
{
    auto commands = m_writable.value(id);
    if (!property.isEmpty())
        commands = commands.contains(property) ? QStringList{property} : QStringList{};
    if (commands.isEmpty())
        return {};
    const auto* object = objectById(id);
    if (!object)
        return {};
    const auto interaction = object->property("componentInfo").toMap().value("interaction").toString();
    const auto hint = interaction.isEmpty() ? QString()
        : QCoreApplication::translate("ComponentProperties", interaction.toUtf8());
    QStringList actions;
    for (const auto& key : commands) {
        const auto* field = m_channels.field(id, key);
        if (field && !field->action.isEmpty())
            actions << field->action;
    }
    if (!actions.isEmpty())
        return (hint.isEmpty() ? QString() : hint + " · ") + actions.join(" / ");
    if (!hint.isEmpty())
        return hint;
    return tr("Щёлкните по прибору, чтобы переключить");
}

QString SimplifiedCabView::componentCaption(const QString& id) const
{
    auto* item = objectById(id);
    if (!item)
        return {};
    const auto description = item->property("componentInfo").toMap().value("description").toString();
    if (!description.isEmpty())
        return QCoreApplication::translate("ComponentProperties", description.toUtf8());
    const auto text = item->property("m_text").toString();
    const auto labels = item->property("m_textTranslations").toMap();
    return labels.value(text).toMap().value(m_quickWidget->engine()->uiLanguage()).toString().simplified();
}

QRectF SimplifiedCabView::componentBounds(const QString& id) const
{
    auto* item = qobject_cast<QQuickItem*>(objectById(id));
    if (!item || !item->isVisible())
        return {};
    return item->mapRectToItem(m_rootItem, item->boundingRect());
}

void SimplifiedCabView::setMarkers(bool showAll)
{
    m_markers = showAll;
    if (!m_rootItem)
        return;
    QVariantList marks;
    QSet<QString> drawn;
    for (const auto& channel : m_channels.dynamic()) {
        const auto& id = channel.id;
        if (drawn.contains(id) || (!showAll && !m_writable.contains(id)))
            continue;
        const auto rect = componentBounds(id);
        if (rect.isEmpty())
            continue;
        drawn.insert(id);
        marks.append(QVariantMap { { "rect", rect }, { "write", m_writable.contains(id) } });
    }
    m_rootItem->setProperty("markers", marks);
}

QString SimplifiedCabView::componentTitle(const QString& id) const
{
    auto* object = objectById(id);
    if (!object)
        return id;
    const auto type = object->property("my_type").toString();
    const auto subtype = object->property("my_subtype").toString();
    const auto title = object->property("componentInfo").toMap().value("title").toString();
    if (!title.isEmpty())
        return QCoreApplication::translate("ComponentProperties", title.toUtf8());
    const auto text = object->property("m_text").toString().simplified();
    if (!text.isEmpty())
        return text;
    // Use the lettering saved by Constructor, including multiline button faces.
    QStringList lines;
    for (const auto* key : {"labelTop", "labelBottom", "labelBottomRight"}) {
        const auto line = object->property(key).toString().simplified();
        if (!line.isEmpty()) lines << line;
    }
    if (!lines.isEmpty()) return lines.join(" / ");
    for (const auto* key : {"labelText", "coverText", "onText"}) {
        const auto line = object->property(key).toString().simplified();
        if (!line.isEmpty()) return line;
    }
    // Instance captions where the drawing stores the lettering separately from the control.
    static const QMap<QString, const char*> titles {
        { "UpperPowerToggle_1", QT_TR_NOOP("Питание ЭКРАН") },
        { "UpperPowerToggle_2", QT_TR_NOOP("Питание УКВ") },
        { "UpperPowerToggle_3", QT_TR_NOOP("Питание радио") },
        { "UpperPowerToggle_4", QT_TR_NOOP("Питание опознавания") },
        { "UpperPowerToggle_5", QT_TR_NOOP("Питание индикации") },
        { "UpperPowerToggle_6", QT_TR_NOOP("Питание ОСС") },
        { "UpperPowerToggle_7", QT_TR_NOOP("Питание наведения") },
        { "UpperPowerToggle_8", QT_TR_NOOP("Питание СУВ и обороны") },
        { "UpperReserveToggle", QT_TR_NOOP("Резерв индикатора") },
        { "UpperStandbyNavToggle", QT_TR_NOOP("Резервная навигация") },
        { "UpperTgpToggle", QT_TR_NOOP("Прицел") },
        { "UpperCenterGuard_2", QT_TR_NOOP("Бедствие") },
        { "UpperRearGuard_1", QT_TR_NOOP("Пиропатроны кресла I") },
        { "UpperRearGuard_2", QT_TR_NOOP("Пиропатроны кресла II") },
        { "UpperRearTestGuard_1", QT_TR_NOOP("Проверка СДУ 1") },
        { "UpperRearTestGuard_2", QT_TR_NOOP("Проверка СДУ 2") },
        { "UpperReleaseButton", QT_TR_NOOP("Сброс ДО-ЛТЦ") },
        { "UpperStopButton", QT_TR_NOOP("Стоп ДО-ЛТЦ") },
        { "UpperTestButton", QT_TR_NOOP("Контроль ДО-ЛТЦ") },
        { "UpperHighTestButton", QT_TR_NOOP("Контроль «Высокий»") },
        { "UpperCenterToggle_1", QT_TR_NOOP("Комплект опознавания") },
        { "UpperCenterToggle_2", QT_TR_NOOP("Работа / резерв") },
        { "UpperCenterLamp_1", QT_TR_NOOP("Лампа КД") },
        { "UpperCenterLamp_2", QT_TR_NOOP("Лампа КП") },
        { "UpperHighLamp", QT_TR_NOOP("Лампа «Высокий»") },
        { "UpperRearLamp", QT_TR_NOOP("СДУ · лампа Н") },
        { "UpperIntervalSelector", QT_TR_NOOP("Интервал ДО-ЛТЦ") },
        { "UpperSalvoSelector", QT_TR_NOOP("Залп ДО-ЛТЦ") },
        { "UpperCenterSelector", QT_TR_NOOP("Режим опознавания") },
        { "UpperHighSelector", QT_TR_NOOP("Код запроса") },
        { "UpperStabilizerTestSelector", QT_TR_NOOP("Контроль напряжения") },
        { "UpperRearSelector", QT_TR_NOOP("Проверка СДУ") },
        { "UpperDcVoltmeter", QT_TR_NOOP("Вольтметр постоянного тока") },
        { "UpperAcVoltmeter", QT_TR_NOOP("Вольтметр переменного тока") },
        { "UpperStabilizerIndicator_1", QT_TR_NOOP("Стабилизатор слева") },
        { "UpperStabilizerIndicator_2", QT_TR_NOOP("Стабилизатор справа") },
        { "Su30TrainSelector", QT_TR_NOOP("Серия") }, { "Su30TargetType", QT_TR_NOOP("Тип цели") }, { "TpGain", QT_TR_NOOP("Усиление") },
        { "Su30RingToggle", QT_TR_NOOP("Охлаждение") },
        { "Simple_btn_1", QT_TR_NOOP("Сброс") },
        { "Simple_btn_2", QT_TR_NOOP("Визуальная коррекция") }, { "Simple_btn_3", QT_TR_NOOP("Контроль гидроаккумулятора") },
        { "VerticalScaleIndicator_1", QT_TR_NOOP("Левый тормоз") }, { "VerticalScaleIndicator_2", QT_TR_NOOP("Правый тормоз") },
        { "VerticalScaleIndicator_3", QT_TR_NOOP("Гидроаккумулятор") },
        { "LeftEngineTemperatureIndicator_1", QT_TR_NOOP("Температура справа") },
        { "LeftEngineTemperatureIndicator_2", QT_TR_NOOP("Температура слева") },
        { "StandardTumbler2Position_1", QT_TR_NOOP("ПР ручной / авто") }, { "StandardTumbler2Position_2", QT_TR_NOOP("Тормоз") },
        { "StandardTumbler2Position_3", QT_TR_NOOP("Отсечка") }, { "StandardTumbler2Position_4", QT_TR_NOOP("Воздух / земля") },
        { "Su30RedTipToggle", QT_TR_NOOP("Взрыв / невзрыв") }, { "DiscreteTextIndicator_1", QT_TR_NOOP("Режим") },
        { "DiscreteTextIndicator_2", QT_TR_NOOP("Резерв 1") }, { "DiscreteTextIndicator_3", QT_TR_NOOP("Резерв 2") },
        { "DiscreteTextIndicator_4", QT_TR_NOOP("Остаток") }, { "RedSafetySwitchVisual_1", QT_TR_NOOP("Аварийный сброс") },
        { "FaultAnnunciator_24", QT_TR_NOOP("Шасси выпущены") }, { "RedSafetySwitchVisual_2", QT_TR_NOOP("Неупр. пуск") },
        { "TpGain_1", QT_TR_NOOP("Усиление ТП") }, { "RectangularIndicator_1", QT_TR_NOOP("Блоки пусты") },
        { "RectangularIndicator_2", QT_TR_NOOP("Бленкер взрыва") } };
    if (const auto* caption = titles.value(id))
        return tr(caption);
    static const QHash<QString, const char*> types {
        {"GuardedControl", QT_TR_NOOP("Под крышкой")}, {"KnurledKnob", QT_TR_NOOP("Регулятор")},
        {"RotarySelector", QT_TR_NOOP("Селектор")}, {"RoundButton", QT_TR_NOOP("Кнопка")},
        {"Su27Readout", QT_TR_NOOP("Цифровое табло")}, {"Su27Selector", QT_TR_NOOP("Селектор")},
        {"Su27AnalogKnob", QT_TR_NOOP("Регулятор")}, {"Su27KshIndicator", QT_TR_NOOP("Указатель КШ")},
        {"UniversalLamp", QT_TR_NOOP("Лампа")}, {"UniversalButton", QT_TR_NOOP("Кнопка")},
        {"UniversalLampButton", QT_TR_NOOP("Кнопка с лампой")}, {"UniversalToggleSwitch", QT_TR_NOOP("Тумблер")},
        {"MultiPositionToggle", QT_TR_NOOP("Переключатель")}, {"Su27UBRightPnkPrep", QT_TR_NOOP("Подготовка ПНК")},
        {"Su30KNRightPressure", QT_TR_NOOP("Давление")}, {"Su30KNRightNavCheckDisplay", QT_TR_NOOP("Табло навигации")}
    };
    if (types.contains(type))
        return tr(types.value(type)) + " · " + id.section('_', -1);
    if (type == "Su30Mfd" || subtype == "Su30Mfd")
        return object->property("x").toReal() < m_baseWidth / 2 ? tr("Левый МФИ") : tr("Правый МФИ");
    const auto fallback = !subtype.isEmpty() ? subtype : !type.isEmpty() ? type : id;
    const auto* caption = titles.value(id.section('_', 0, 0), titles.value(subtype, titles.value(type)));
    return caption ? tr(caption) : fallback;
}
