/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#pragma once

#include <QtCore/QByteArray>
#include <QtCore/QObject>
#include <QtCore/QPointer>
#include <QtCore/QTimer>

#include "LinkInterface.h"

class QmlObjectListModel;

/// Transport-level status of a single active LinkInterface.
///
/// This only reflects the Transport layer (see swarm-project/08-decisions.md D-007):
/// name / endpoint / transport type / baud / open state / RX bytes / TX bytes.
/// It intentionally does NOT expose RF / RSSI / LQ / SNR.
class LinkStatusItem : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString  name            READ name            CONSTANT)
    Q_PROPERTY(QString  endpoint        READ endpoint        CONSTANT)
    Q_PROPERTY(QString  transportType   READ transportType   CONSTANT)
    Q_PROPERTY(int      baud            READ baud            CONSTANT)   ///< -1 when the link is not Serial
    Q_PROPERTY(bool     connected       READ connected       NOTIFY connectedChanged)
    Q_PROPERTY(qint64   rxBytes         READ rxBytes         NOTIFY rxBytesChanged)
    Q_PROPERTY(qint64   txBytes         READ txBytes         NOTIFY txBytesChanged)

public:
    explicit LinkStatusItem(LinkInterface* link, QObject* parent = nullptr);

    QString name() const { return _name; }
    QString endpoint() const { return _endpoint; }
    QString transportType() const { return _transportType; }
    int baud() const { return _baud; }
    bool connected() const { return _connected; }
    qint64 rxBytes() const { return _rxBytes; }
    qint64 txBytes() const { return _txBytes; }

    LinkInterface* link() const;

    void setConnected(bool connected);

signals:
    void connectedChanged();
    void rxBytesChanged();
    void txBytesChanged();

private slots:
    void _bytesReceived(LinkInterface* link, const QByteArray& data);
    void _bytesSent(LinkInterface* link, const QByteArray& data);
    void _linkConnected();
    void _linkDisconnected();
    void _linkDestroyed();

private:
    QPointer<LinkInterface> _link;
    QString _name;
    QString _endpoint;
    QString _transportType;
    int _baud = -1;
    bool _connected = false;
    qint64 _rxBytes = 0;
    qint64 _txBytes = 0;
};

/// QML-facing model of transport-level link status.
///
/// Polls LinkManager::links() to discover new/disconnected links and accumulates
/// RX/TX byte counters from LinkInterface::bytesReceived/bytesSent. Exposed to QML
/// as a singleton "LinkStatusModel" under the "QGroundControl" module.
class LinkStatusModel : public QObject
{
    Q_OBJECT

    Q_MOC_INCLUDE("QmlObjectListModel.h")

    Q_PROPERTY(QmlObjectListModel* links READ links CONSTANT)

public:
    explicit LinkStatusModel(QObject* parent = nullptr);

    static void registerQmlTypes();

    QmlObjectListModel* links() { return _links; }

private slots:
    void _refresh();

private:
    LinkStatusItem* _itemForLink(LinkInterface* link) const;

    QmlObjectListModel* _links = nullptr;
    QTimer _refreshTimer;
};
