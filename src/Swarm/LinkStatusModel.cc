/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#include "LinkStatusModel.h"

#include "LinkInterface.h"
#include "LinkManager.h"
#include "QmlObjectListModel.h"
#include "SerialLink.h"
#include "TCPLink.h"
#include "UDPLink.h"

#include <QtCore/QSet>
#include <QtQml/qqml.h>

LinkStatusItem::LinkStatusItem(LinkInterface* link, QObject* parent)
    : QObject(parent)
    , _link(link)
{
    const SharedLinkConfigurationPtr config = link ? link->linkConfiguration() : nullptr;
    if (config) {
        _name = config->name();

        switch (config->type()) {
#ifndef QGC_NO_SERIAL_LINK
        case LinkConfiguration::TypeSerial: {
            _transportType = tr("Serial");
            if (const auto* serialConfig = qobject_cast<const SerialConfiguration*>(config.get())) {
                _baud = serialConfig->baud();
                _endpoint = !serialConfig->portDisplayName().isEmpty() ? serialConfig->portDisplayName() : serialConfig->portName();
            }
            break;
        }
#endif
        case LinkConfiguration::TypeTcp: {
            _transportType = tr("TCP");
            if (const auto* tcpConfig = qobject_cast<const TCPConfiguration*>(config.get())) {
                _endpoint = QStringLiteral("%1:%2").arg(tcpConfig->host()).arg(tcpConfig->port());
            }
            break;
        }
        case LinkConfiguration::TypeUdp: {
            _transportType = tr("UDP");
            if (const auto* udpConfig = qobject_cast<const UDPConfiguration*>(config.get())) {
                _endpoint = udpConfig->hostList().join(QStringLiteral(", "));
            }
            break;
        }
        default:
            _transportType = tr("Other");
            break;
        }
    }

    _connected = link && link->isConnected();

    if (link) {
        (void) connect(link, &LinkInterface::bytesReceived, this, &LinkStatusItem::_bytesReceived);
        (void) connect(link, &LinkInterface::bytesSent,     this, &LinkStatusItem::_bytesSent);
        (void) connect(link, &LinkInterface::connected,     this, &LinkStatusItem::_linkConnected);
        (void) connect(link, &LinkInterface::disconnected,  this, &LinkStatusItem::_linkDisconnected);
        (void) connect(link, &QObject::destroyed,           this, &LinkStatusItem::_linkDestroyed);
    }
}

LinkInterface* LinkStatusItem::link() const
{
    return _link.data();
}

void LinkStatusItem::setConnected(bool connected)
{
    if (_connected != connected) {
        _connected = connected;
        emit connectedChanged();
    }
}

void LinkStatusItem::_bytesReceived(LinkInterface* link, const QByteArray& data)
{
    if (link != _link.data()) {
        return;
    }

    _rxBytes += data.size();
    emit rxBytesChanged();
}

void LinkStatusItem::_bytesSent(LinkInterface* link, const QByteArray& data)
{
    if (link != _link.data()) {
        return;
    }

    _txBytes += data.size();
    emit txBytesChanged();
}

void LinkStatusItem::_linkConnected()
{
    setConnected(true);
}

void LinkStatusItem::_linkDisconnected()
{
    setConnected(false);
}

void LinkStatusItem::_linkDestroyed()
{
    // QPointer already nulls itself; just make sure the state is reflected as closed.
    setConnected(false);
}

static QObject* linkStatusModelSingletonFactory(QQmlEngine*, QJSEngine*)
{
    return new LinkStatusModel();
}

void LinkStatusModel::registerQmlTypes()
{
    (void) qmlRegisterSingletonType<LinkStatusModel>("QGroundControl", 1, 0, "LinkStatusModel", linkStatusModelSingletonFactory);
}

LinkStatusModel::LinkStatusModel(QObject* parent)
    : QObject(parent)
    , _links(new QmlObjectListModel(this))
{
    _refreshTimer.setInterval(1000);
    _refreshTimer.setSingleShot(false);
    (void) connect(&_refreshTimer, &QTimer::timeout, this, &LinkStatusModel::_refresh);
    _refreshTimer.start();

    _refresh();
}

LinkStatusItem* LinkStatusModel::_itemForLink(LinkInterface* link) const
{
    if (!link) {
        return nullptr;
    }

    for (QObject* object : *_links->objectList()) {
        auto* item = qobject_cast<LinkStatusItem*>(object);
        if (item && (item->link() == link)) {
            return item;
        }
    }

    return nullptr;
}

void LinkStatusModel::_refresh()
{
    const QList<SharedLinkInterfacePtr> activeLinks = LinkManager::instance()->links();

    QSet<LinkInterface*> activeSet;
    for (const SharedLinkInterfacePtr& sharedLink : activeLinks) {
        activeSet.insert(sharedLink.get());
    }

    // Create an item for any link we have not seen before.
    for (LinkInterface* link : activeSet) {
        if (!_itemForLink(link)) {
            (void) _links->append(new LinkStatusItem(link, _links));
        }
    }

    // Update the open/closed state. A previously seen link whose LinkInterface is gone
    // (disconnected and destroyed) is retained and simply marked CLOSED so the operator
    // can see the link dropped.
    for (QObject* object : *_links->objectList()) {
        auto* item = qobject_cast<LinkStatusItem*>(object);
        if (!item) {
            continue;
        }

        LinkInterface* const link = item->link();
        const bool active = (link != nullptr) && activeSet.contains(link);
        item->setConnected(active && link->isConnected());
    }
}
