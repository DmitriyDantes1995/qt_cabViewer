#ifndef SIMPLIFIED_CAB_VIEW_H
#define SIMPLIFIED_CAB_VIEW_H

#include "scenechannels.h"
#include <QWidget>
#include <QQuickWidget>
#include <QVBoxLayout>
#include <QScrollArea>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QQmlComponent>
#include <QQuickItem>
#include <QMap>
#include <QDebug>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QCoreApplication>
#include <QDir>
#include <QQmlApplicationEngine>

#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QPointer>
#include <QMetaObject>
#include <QVector>

class PanelShapeGeometry;
class BindingManager;

class SimplifiedCabView : public QWidget
{
    Q_OBJECT
    PanelShapeGeometry *const m_panelGeometry;
    bool m_displayTestEnabled = false;
    bool m_automaticPlayback = false;
    bool m_signalsOnly = false;
    Q_PROPERTY(bool signalsOnly READ signalsOnly WRITE setSignalsOnly NOTIFY signalsOnlyChanged)
public:
    explicit SimplifiedCabView(QWidget *parent = nullptr);
    ~SimplifiedCabView();

    bool loadJsonScene(const QString& path, BindingManager* bindings = nullptr,
                       const QString& bindingFile = {});
    bool loadSceneCopy(const SimplifiedCabView& source);
    QString scenePath() const { return m_sceneFilePath; }
    const SceneChannels& channels() const { return m_channels; }
    QHash<QString, QJsonObject> sceneValues() const;
    QString componentTitle(const QString& id) const;
    void setAppearance(const QVariantMap& colors);
    void setOperatorView(bool enabled);
    void setWritableProperties(const QHash<QString, QStringList>& properties);
    bool writable(const QString& id) const { return m_writable.contains(id); }
    QString commandHint(const QString& id, const QString& key = {}) const;
    QString componentCaption(const QString& id) const;
    QSize sceneSize() const { return {m_baseWidth, m_baseHeight}; }
    QRectF componentBounds(const QString& id) const;
    QString componentIdAt(const QPointF& documentPoint) const;
    void setMarkers(bool showAll);
    QImage scenePreview() const;
    QTransform previewTransform(const QSize& size) const;
    QPixmap instrumentPreview(const QImage& scene, const QString& id, const QSize& size, qreal ratio) const;
    void fitPanel();
    void changeZoom(double factor);
    int zoomPercent() const { return qRound(100 * m_zoom / m_fitZoom); }
    void focusObject(const QString& id);
    void resetView();
    QList<QObject*> getSceneItems() const { return m_objectPaths.keys(); }
    QStringList objectIds() const;
    QStringList restorationErrors() const { return m_restorationErrors; }

    bool signalsOnly() const { return m_signalsOnly; }
    void setSignalsOnly(bool enabled);
    void setAutomaticPlayback(bool automatic);
    void setDisplayTestEnabled(bool enabled);
    void setComponentLibraryPath(const QString& path);
    QString componentLibraryPath() const;
    void setCockpitLanguage(const QString& language);


    QObject* objectById(const QString& id) const;
    bool highlightObject(const QString& objectId);
    void clearHighlight();
    QString highlightedObjectId() const;
    bool setObjectCustomProperty(const QString& objectId,
                                 const QString& propertyName,
                                 const QVariant& value);

    void clearScene();
signals:
    void signalsOnlyChanged();
    void zoomChanged(int percent);
    void sceneChanged(const QString& path);
    void sceneRestorationFailed(const QStringList& errors);
    void objectSelected(QObject* obj, const QString& property = {});
    void userPropertyChanged(const QString& objectId,
                             const QString& propertyName,
                             const QVariant& value);

private slots:
    void onBackgroundLoadFailed(const QString& source);
    void onSceneComponentUserPropertyChanged(const QString& propertyName,
                                             const QVariant& value);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    SceneChannels m_channels;
    QHash<QString, QStringList> m_writable;
    bool m_operator = false, m_fit = false, m_markers = false, m_panning = false;
    QPoint m_panOrigin;
    double m_fitZoom = 1.0;
    struct PendingScene;
    QVector<QJsonObject> m_sceneRecords;
    bool restoreScene(const QString& path, const QVector<QJsonObject>& objects,
                      BindingManager* bindings, const QString& bindingFile = {});
    bool sceneError(const QString& path, const QStringList& errors);
    void createObject(const QJsonObject& obj, PendingScene& scene);
    void activateObject(QQuickItem* item);
    void attachExternalWindowCapture(QQuickItem* item);
    void updateZoom();
    void updateScrollContentSize();
    void updateHighlightGeometry();
    void connectHighlightTracking();
    QQuickItem* componentAt(const QPointF& scenePoint) const;

    QScrollArea* m_scrollArea;
    QQuickWidget* m_quickWidget;
    QQuickItem* m_rootItem;
    QQuickItem* m_sceneContentItem = nullptr;
    QMap<QObject*, QString> m_objectPaths;
    QMap<QString, QObject*> m_objectsById;
    QString resolveComponentPath(const QString& componentPath) const;
    QString m_componentLibraryPath;
    QString m_sceneFilePath;
    QStringList m_restorationErrors;
    QPointer<QQuickItem> m_highlightedItem;
    QPointer<QQuickItem> m_highlightOverlay;
    QString m_highlightedObjectId;
    QVector<QMetaObject::Connection> m_highlightConnections;


    double m_zoom;
    int m_baseWidth;
    int m_baseHeight;
};

#endif
