/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#pragma once

#include <QtCore/QObject>

class LinkConfiguration;
class LinkInterface;

/// Thin read-only adapter over a single LinkConfiguration / LinkInterface.
///
/// It exposes a small, bindable surface (name / endpoint / baud / connected)
/// for QML. It never creates, connects or disconnects a link — it only observes
/// the existing QGC Link state via the standard connected/disconnected signals.
class RadioLinkStatusAdapter : public QObject
{
    Q_OBJECT

    Q_MOC_INCLUDE("LinkConfiguration.h")

    Q_PROPERTY(LinkConfiguration* configuration READ configuration WRITE setConfiguration NOTIFY configurationChanged)
    Q_PROPERTY(QString            name          READ name          NOTIFY statusChanged)
    Q_PROPERTY(QString            endpoint      READ endpoint      NOTIFY statusChanged)
    Q_PROPERTY(int                baud          READ baud          NOTIFY statusChanged)
    Q_PROPERTY(bool               connected     READ connected     NOTIFY statusChanged)

public:
    explicit RadioLinkStatusAdapter(QObject* parent = nullptr);

    static void registerQmlTypes();

    LinkConfiguration* configuration() const { return _config; }
    void setConfiguration(LinkConfiguration* config);

    QString name() const;
    QString endpoint() const;
    int baud() const;
    bool connected() const;

signals:
    void configurationChanged();
    void statusChanged();

private:
    void _attachLink();

    LinkConfiguration* _config = nullptr;
    LinkInterface*     _link   = nullptr;

    QMetaObject::Connection _connectedConnection;
    QMetaObject::Connection _disconnectedConnection;
    QMetaObject::Connection _errorConnection;
};
