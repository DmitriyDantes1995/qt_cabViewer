#include "simplifielcabview.h"
#include "componentlibraryimports.h"
#include "bindingmanager.h"
#include "scenefile.h"
#include <QImageReader>
#include <QHelpEvent>
#include <QToolTip>
#include <QSignalBlocker>
#include "panelshapegeometry.h"
#include "qscrollbar.h"
#include <QQmlComponent>
#include <QTimer>
#include <QJSValue>
#include <QTime>
#include <cmath>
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

    QString error;
    const auto groups = SceneFile::read(path, error);
    if (!error.isEmpty())
        return fail({error});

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
        if (!bindings->loadForScene(scene.filePath))
            return rejectPending({SceneFile::bindingsPath(QFileInfo(scene.filePath)) + ": " + bindings->lastError()});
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
        collectChannels();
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

bool SimplifiedCabView::eventFilter(QObject* watched, QEvent* event)
{
    if (m_operator && watched == m_quickWidget) {
        const auto componentAt = [this](const QPointF& point) {
            QQuickItem* hit = nullptr;
            // Channels are grouped by component. Hit-test a multi-channel instrument only once.
            QString last;
            for (const auto& ch : std::as_const(m_channels)) {
                if (last == ch.id)
                    continue;
                last = ch.id;
                auto* item = qobject_cast<QQuickItem*>(objectById(ch.id));
                if (!item || !item->isVisible() || item->opacity() <= 0
                    || !item->contains(item->mapFromScene(point)))
                    continue;
                if (!hit || item->z() > hit->z()
                    || (item->z() == hit->z()
                        && item->width() * item->height() < hit->width() * hit->height()))
                    hit = item;
            }
            return hit;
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
            for (const auto& ch : std::as_const(m_channels)) {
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
            if (hit->property("my_id").toString() != highlightedObjectId())
                emit objectSelected(hit);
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
                    emit objectSelected(hit);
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
namespace {
QString propertyTitle(const QString& key, const QVariantMap& metadata)
{
    const auto title = metadata.value("displayName", metadata.value("label")).toString();
    if (title.isEmpty())
        return key;
    if (title == "Value" && metadata.value("type") == "enum")
        return "Положение";
    return QCoreApplication::translate("ComponentProperties", title.toUtf8());
}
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

        QVariantList properties;
        const auto fields = m_bindingSchema.value(it.key());
        for (auto field = fields.cbegin(); field != fields.cend(); ++field) {
            properties.append(QVariantMap { { "name", field.key() },
                { "displayName", propertyTitle(field.key(), field.value()) },
                { "value", obj->property(field.key().toUtf8()) } });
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
    m_channels.clear();
    m_bindingSchema.clear();
    m_writable.clear();
    m_rootItem->setProperty("markers", QVariantList());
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
    m_rootItem->setProperty("selectionColor", QColor(colors["link"].toString()));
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
    // One snapshot when opening the project. Avoid a full GPU readback of a zoomed-in canvas.
    const auto pixels = m_quickWidget->size() * m_quickWidget->devicePixelRatioF();
    if (scenePath().isEmpty() || qint64(pixels.width()) * pixels.height() > 4096 * 2160)
        return {};
    // QWidget::grab delivers pending resize events even if the user has not opened the panel yet.
    return m_quickWidget->grab().toImage();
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

QString SimplifiedCabView::commandHint(const QString& id) const
{
    const auto commands = m_writable.value(id);
    if (commands.isEmpty())
        return {};
    const auto* object = objectById(id);
    if (!object)
        return {};
    const auto hint = object->property("componentInfo").toMap().value("interaction").toString();
    QStringList actions;
    for (const auto& key : commands) {
        const auto* field = bindingMetadata(id, key);
        if (field && !field->value("action").toString().isEmpty())
            actions << field->value("action").toString();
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
        return description;
    const auto text = item->property("m_text").toString();
    const auto labels = item->property("m_textTranslations").toMap();
    return labels.value(text).toMap().value("ru").toString().simplified();
}

QPixmap SimplifiedCabView::componentPreview(const QString& id, const QSize& size) const
{
    const auto* item = qobject_cast<QQuickItem*>(objectById(id));
    if (!item || !item->isVisible())
        return {};
    const QRectF bounds = item->mapRectToItem(m_rootItem, item->boundingRect());
    if (bounds.isEmpty())
        return {};
    // Render small controls at thumbnail resolution in the hidden panel. Do not pan or zoom
    // an operator's visible (possibly detached) view, or change the scroll area geometry.
    const auto origin = m_rootItem->position();
    const auto scale = m_rootItem->scale();
    const auto ratio = m_quickWidget->devicePixelRatioF();
    const auto canvas = m_quickWidget->size() * ratio;
    if (qint64(canvas.width()) * canvas.height() > 4096 * 2160) {
        const auto region = item->mapRectToScene(item->boundingRect()).toAlignedRect();
        return m_quickWidget->grab(region).scaled(size * ratio, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    const auto fit = qMin(size.width() / bounds.width(), size.height() / bounds.height());
    const bool magnify = !m_quickWidget->isVisible() && scale < fit;
    if (magnify) {
        m_rootItem->setScale(fit);
        m_rootItem->setPosition(-bounds.topLeft() * fit);
    }
    const QRect region = item->mapRectToScene(item->boundingRect()).toAlignedRect().intersected(m_quickWidget->rect());
    const QRect pixels(region.topLeft() * ratio, region.size() * ratio);
    const auto frame = m_quickWidget->grabFramebuffer();
    auto image = pixels.isEmpty() || frame.isNull() ? QPixmap() : QPixmap::fromImage(frame.copy(pixels));
    if (magnify) {
        m_rootItem->setPosition(origin);
        m_rootItem->setScale(scale);
    }
    if (image.isNull())
        return {};
    image = image.scaled(size * ratio, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    image.setDevicePixelRatio(ratio);
    return image;
}

void SimplifiedCabView::setMarkers(bool showAll)
{
    m_markers = showAll;
    if (!m_rootItem)
        return;
    QVariantList marks;
    QSet<QString> drawn;
    for (const auto& channel : std::as_const(m_channels)) {
        const auto& id = channel.id;
        if (drawn.contains(id) || (!showAll && !m_writable.contains(id)))
            continue;
        auto* item = qobject_cast<QQuickItem*>(objectById(id));
        if (!item || !item->isVisible())
            continue;
        drawn.insert(id);
        const auto rect = item->mapRectToItem(m_rootItem, item->boundingRect());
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
        return title;
    const auto text = object->property("m_text").toString().simplified();
    if (!text.isEmpty())
        return text;
    // Instance captions for the original panel, whose drawing stores only technical IDs.
    static const QMap<QString, QString> titles {
        { "Su30TrainSelector", "Серия" }, { "Su30TargetType", "Тип цели" }, { "TpGain", "Усиление" },
        { "Su30RingToggle", "Охлаждение" },
        { "Simple_btn_1", "Сброс" },
        { "Simple_btn_2", "Визуальная коррекция" }, { "Simple_btn_3", "Контроль гидроаккумулятора" },
        { "VerticalScaleIndicator_1", "Левый тормоз" }, { "VerticalScaleIndicator_2", "Правый тормоз" },
        { "VerticalScaleIndicator_3", "Гидроаккумулятор" },
        { "LeftEngineTemperatureIndicator_1", "Температура справа" },
        { "LeftEngineTemperatureIndicator_2", "Температура слева" },
        { "StandardTumbler2Position_1", "ПР ручной / авто" }, { "StandardTumbler2Position_2", "Тормоз" },
        { "StandardTumbler2Position_3", "Отсечка" }, { "StandardTumbler2Position_4", "Воздух / земля" },
        { "Su30RedTipToggle", "Взрыв / невзрыв" }, { "DiscreteTextIndicator_1", "Режим" },
        { "DiscreteTextIndicator_2", "Резерв 1" }, { "DiscreteTextIndicator_3", "Резерв 2" },
        { "DiscreteTextIndicator_4", "Остаток" }, { "RedSafetySwitchVisual_1", "Аварийный сброс" },
        { "FaultAnnunciator_24", "Шасси выпущены" }, { "RedSafetySwitchVisual_2", "Неупр. пуск" },
        { "TpGain_1", "Усиление ТП" }, { "RectangularIndicator_1", "Блоки пусты" },
        { "RectangularIndicator_2", "Бленкер взрыва" } };
    if (type == "Su30Mfd" || subtype == "Su30Mfd")
        return object->property("x").toReal() < m_baseWidth / 2 ? tr("Левый МФИ") : tr("Правый МФИ");
    const auto fallback = !subtype.isEmpty() ? subtype : !type.isEmpty() ? type : id;
    return titles.value(id, titles.value(id.section('_', 0, 0), titles.value(subtype, titles.value(type, fallback))));
}

const SimplifiedCabView::Channel* SimplifiedCabView::channel(const QString& id, const QString& key) const
{
    for (const auto& ch : m_channels)
        if (ch.id == id && ch.key == key)
            return &ch;
    return nullptr;
}

const QVariantMap* SimplifiedCabView::bindingMetadata(const QString& id, const QString& key) const
{
    const auto fields = m_bindingSchema.constFind(id);
    if (fields == m_bindingSchema.cend())
        return nullptr;
    const auto field = fields->constFind(key);
    return field == fields->cend() ? nullptr : &field.value();
}

void SimplifiedCabView::collectChannels()
{
    m_channels.clear();
    m_bindingSchema.clear();
    for (auto it = m_objectsById.cbegin(); it != m_objectsById.cend(); ++it) {
        auto* obj = it.value();
        const auto schema = obj->property("propertySchema").toMap();
        const auto custom = obj->property("customProperties").toMap();
        const auto pulses = obj->property("componentInfo").toMap().value("pulseSequence").toStringList();
        auto& fields = m_bindingSchema[it.key()];
        auto keys = custom.keys();
        const auto order = [&schema](const QString& key) {
            return schema.value(key).toMap().value("order", 1000).toInt();
        };
        std::stable_sort(keys.begin(), keys.end(), [&](const QString& a, const QString& b) {
            return order(a) < order(b);
        });
        for (const auto& key : keys) {
            const auto meta = schema.value(key).toMap();
            // Old scenes without a schema still expose their serialized fields for manual binding.
            if (!schema.isEmpty() && !meta.value("bindable").toBool())
                continue;
            fields.insert(key, meta);
            Channel ch;
            ch.id = it.key();
            ch.key = key;
            ch.title = propertyTitle(key, meta);
            ch.unit = meta.value("unit").toString();
            ch.format = meta.value("format").toString();
            ch.intervalMs = qMax(1, meta.value("intervalMs", 1000).toInt());
            ch.reverse = meta.value("reverse").toBool();
            const auto type = meta.value("type").toString().toLower();
            if (type == "bool" || type == "boolean") {
                ch.positions = { QVariantMap { { "value", false }, { "label", "Выкл." } },
                    QVariantMap { { "value", true }, { "label", "Вкл." } } };
            } else if (type == "enum") {
                ch.positions = meta.value("values", meta.value("options")).toList();
                if (ch.positions.isEmpty())
                    continue;
            } else if (type == "number") {
                bool lo = false, hi = false;
                ch.minimum = meta.value("min").toDouble(&lo);
                ch.maximum = meta.value("max").toDouble(&hi);
                if (!lo || !hi || !qIsFinite(ch.minimum) || !qIsFinite(ch.maximum) || ch.maximum <= ch.minimum)
                    continue;
                ch.step = meta.value("step").toDouble();
                if (!qIsFinite(ch.step) || ch.step < 0)
                    ch.step = 0;
                // Enumerate small stepped controls, sweep larger instrument scales.
                if (ch.step > 0 && (ch.maximum - ch.minimum) / ch.step <= 31) {
                    const int last = qCeil((ch.maximum - ch.minimum) / ch.step - 1e-9);
                    for (int i = 0; i <= last; ++i) {
                        const double value = i == last ? ch.maximum : ch.minimum + i * ch.step;
                        ch.positions.append(QVariantMap { { "label", QString::number(value) }, { "value", value } });
                    }
                }
            } else {
                continue;
            }
            if (ch.positions.size() == 2) {
                ch.pulse = pulses.indexOf(key);
                ch.pulseCount = pulses.size();
            }
            m_channels.append(ch);
        }
    }
}

QVariant SimplifiedCabView::Channel::sample(qint64 elapsed, bool stepping) const
{
    if (pulse >= 0) {
        const int interval = stepping ? 1000 : pulseCount > 3 ? 400 : 1200;
        const bool pressed = (elapsed / interval) % pulseCount == pulse
            && (stepping || elapsed % interval < interval * 2 / 3);
        return positions.at(int(pressed)).toMap().value("value");
    }
    if (!positions.isEmpty()) {
        const auto index = (elapsed / intervalMs) % positions.size();
        return positions.at(reverse ? positions.size() - 1 - index : index).toMap().value("value");
    }
    const double ratio = (1.0 - std::cos((elapsed % 10000) * M_PI / 5000.0)) * .5;
    const double value = minimum + (maximum - minimum) * ratio;
    if (step <= 0 || value == maximum)
        return value;
    return qMin(maximum, minimum + std::round((value - minimum) / step) * step);
}

QString SimplifiedCabView::Channel::label(const QVariant& value) const
{
    if (!value.isValid())
        return QStringLiteral("—");
    if (format == "time")
        return QTime(0, 0).addSecs(value.toInt()).toString("HH:mm:ss");
    for (const auto& pos : positions) {
        const auto p = pos.toMap();
        if (p.value("value") == value) {
            const auto s = p.value("label").toString();
            return s.isEmpty() ? value.toString() : QCoreApplication::translate("ComponentProperties", s.toUtf8());
        }
    }
    const auto number = value.metaType().id() == QMetaType::Double
        ? QString::number(value.toDouble(), 'g', 5) : value.toString();
    return unit.isEmpty() ? number : number + " " + unit;
}
