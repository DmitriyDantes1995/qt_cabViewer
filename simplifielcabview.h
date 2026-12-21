#ifndef SIMPLIFIED_CAB_VIEW_H
#define SIMPLIFIED_CAB_VIEW_H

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

    bool loadJsonScene(const QString& path, BindingManager* bindings = nullptr);
    QString scenePath() const { return m_sceneFilePath; }
    void resetView();
    QList<QObject*> getSceneItems() const { return m_objectPaths.keys(); }
    QStringList objectIds() const;
    QStringList restorationErrors() const { return m_restorationErrors; }
    QStringList customPropertiesForObject(const QString& objectId) const;
    QVariantList objectsForUi() const;

    bool signalsOnly() const { return m_signalsOnly; }
    void setSignalsOnly(bool enabled);
    void setAutomaticPlayback(bool automatic);
    void setDisplayTestEnabled(bool enabled) { m_displayTestEnabled = enabled; }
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
    void sceneChanged(const QString& path);
    void sceneRestorationFailed(const QStringList& errors);
    void objectSelected(QObject* obj);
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

private:
    struct PendingScene;
    void createObject(const QJsonObject& obj, PendingScene& scene);
    void activateObject(QQuickItem* item);
    void attachExternalWindowCapture(QQuickItem* item);
    void updateZoom();
    void updateScrollContentSize();
    void updateHighlightGeometry();
    void connectHighlightTracking();

    QScrollArea* m_scrollArea;
    QWidget* m_scrollContent;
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
