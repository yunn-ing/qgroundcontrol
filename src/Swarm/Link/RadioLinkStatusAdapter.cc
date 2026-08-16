/****************************************************************************
 *
 * (c) 2024 QGROUNDCONTROL PROJECT <http://www.qgroundcontrol.org>
 *
 * QGroundControl is licensed according to the terms in the file
 * COPYING.md in the root of the source code directory.
 *
 ****************************************************************************/

#include "RadioLinkStatusAdapter.h"

#include "LinkConfiguration.h"
#include "LinkInterface.h"
#include "SerialLink.h"

#include <QtQml/qqml.h>

RadioLinkStatusAdapter::RadioLinkStatusAdapter(QObject* parent)
    : QObject(parent)
{
}

void RadioLinkStatusAdapter::registerQmlTypes()
{
    (void) qmlRegisterType<RadioLinkStatusAdapter>("QGroundControl.Swarm", 1, 0, "RadioLinkStatusAdapter");
}

void RadioLinkStatusAdapter::setConfiguration(LinkConfiguration* config)
{
    if (_config == config) {
        return;
    }

    if (_config) {
        (void) disconnect(_config, nullptr, this, nullptr);
    }

    _config = config;

    if (_config) {
        (void) connect(_config, &LinkConfiguration::linkChanged, this, &RadioLinkStatusAdapter::_attachLink);
        (void) connect(_config, &LinkConfiguration::nameChanged, this, &RadioLinkStatusAdapter::statusChanged);
    }

    _attachLink();

    emit configurationChanged();
    emit statusChanged();
}

void RadioLinkStatusAdapter::_attachLink()
{
    if (_connectedConnection) {
        (void) disconnect(_connectedConnection);
    }
    if (_disconnectedConnection) {
        (void) disconnect(_disconnectedConnection);
    }
    if (_errorConnection) {
        (void) disconnect(_errorConnection);
    }

    _link = _config ? _config->link() : nullptr;

    if (_link) {
        _connectedConnection =
            connect(_link, &LinkInterface::connected, this, &RadioLinkStatusAdapter::statusChanged);
        _disconnectedConnection =
            connect(_link, &LinkInterface::disconnected, this, &RadioLinkStatusAdapter::statusChanged);
        _errorConnection =
            connect(_link, &LinkInterface::communicationError, this, [this](const QString& /*title*/, const QString& /*error*/) {
                emit statusChanged();
            });
    }

    emit statusChanged();
}

QString RadioLinkStatusAdapter::name() const
{
    return _config ? _config->name() : QString();
}

QString RadioLinkStatusAdapter::endpoint() const
{
    const auto* serial = qobject_cast<const SerialConfiguration*>(_config);
    if (serial) {
        return serial->portDisplayName().isEmpty() ? serial->portName() : serial->portDisplayName();
    }

    return {};
}

int RadioLinkStatusAdapter::baud() const
{
    const auto* serial = qobject_cast<const SerialConfiguration*>(_config);
    return serial ? serial->baud() : 0;
}

bool RadioLinkStatusAdapter::connected() const
{
    return _link && _link->isConnected();
}
