#include "telemetry.h"

#include <QtDBus>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QTimer>
#include <QtEndian>

using Interfaces = QMap<QString, QVariantMap>;
using Objects = QMap<QDBusObjectPath, Interfaces>;

namespace {
const QString adapterInterface = "org.bluez.Adapter1";
const QString deviceInterface = "org.bluez.Device1";
const QString characteristicInterface = "org.bluez.GattCharacteristic1";
const QString deviceName = "XX-STM32";

QDBusMessage call(const QString &path, const QString &interface, const QString &method,
                  const QVariantList &arguments = {}, int timeout = 5000)
{
    auto message = QDBusMessage::createMethodCall("org.bluez", path, interface, method);
    message.setArguments(arguments);
    return QDBusConnection::systemBus().call(message, QDBus::Block, timeout);
}

Objects objects()
{
    QDBusReply<Objects> reply = call("/", "org.freedesktop.DBus.ObjectManager", "GetManagedObjects");
    if (!reply.isValid())
        throw QString("Bluetooth unavailable. %1").arg(reply.error().message());
    return reply.value();
}

bool cancelled()
{
    return QThread::currentThread()->isInterruptionRequested();
}

void check(const QDBusMessage &reply, const QString &action)
{
    if (reply.type() == QDBusMessage::ErrorMessage)
        throw action + ". " + reply.errorMessage();
}

QString findDevice(const Objects &tree, const QString &adapter)
{
    for (auto it = tree.begin(); it != tree.end(); ++it) {
        const auto device = it.value().value(deviceInterface);
        if (device.value("Name") == deviceName &&
            device.value("Adapter").value<QDBusObjectPath>().path() == adapter)
            return it.key().path();
    }
    return {};
}

struct Session {
    QString adapter;
    QString device;
    QStringList subscriptions;
    bool scanning = false;
    bool ownsConnection = false;

    void stopScan() {
        if (scanning) {
            call(adapter, adapterInterface, "StopDiscovery");
            scanning = false;
        }
    }
    ~Session() {
        stopScan();
        for (const auto &path : subscriptions)
            call(path, characteristicInterface, "StopNotify");
        if (ownsConnection)
            call(device, deviceInterface, "Disconnect");
    }
};

QStringList characteristicPaths(const Objects &tree, const QString &device)
{
    QString service;
    for (auto it = tree.begin(); it != tree.end(); ++it) {
        const auto properties = it.value().value("org.bluez.GattService1");
        if (properties.value("Device").value<QDBusObjectPath>().path() == device &&
            properties.value("UUID").toString() == "00000000-cc7a-482a-984a-7f2ed5b3e58f")
            service = it.key().path();
    }
    QStringList paths(4);
    for (auto it = tree.begin(); it != tree.end(); ++it) {
        const auto properties = it.value().value(characteristicInterface);
        if (service.isEmpty() || properties.value("Service").value<QDBusObjectPath>().path() != service)
            continue;
        for (int index = 0; index < paths.size(); ++index) {
            if (properties.value("UUID").toString() ==
                QString("0000000%1-8e22-4541-9d4c-21edae82ed19").arg(index + 1))
                paths[index] = it.key().path();
        }
    }
    return paths;
}

double measurement(int index, const QByteArray &bytes)
{
    if (bytes.size() != 2) throw QString("Unexpected measurement size");
    const auto raw = qFromLittleEndian<qint16>(bytes.constData());
    return index == 0 ? raw : raw / 1000.0;
}

class NotificationStream : public QObject
{
    Q_OBJECT
public:
    QString device;
    QStringList paths;
    QVariantList values;
    QString error;

signals:
    void updated();
    void ended();

public slots:
    void propertiesChanged(const QString &interface, const QVariantMap &properties,
                           const QStringList &, const QDBusMessage &message)
    {
        if (interface == deviceInterface && message.path() == device &&
            properties.contains("Connected") && !properties.value("Connected").toBool()) {
            error = "Device disconnected";
            emit ended();
            return;
        }
        const auto index = paths.indexOf(message.path());
        if (interface != characteristicInterface || index < 0 || !properties.contains("Value"))
            return;
        try {
            values[index] = measurement(index, properties.value("Value").toByteArray());
            emit updated();
        } catch (const QString &reason) {
            error = reason;
            emit ended();
        }
    }
};
}

Telemetry::Telemetry(QObject *parent) : QObject(parent)
{
    qDBusRegisterMetaType<Interfaces>();
    qDBusRegisterMetaType<Objects>();
}

Telemetry::~Telemetry()
{
    if (m_worker) {
        m_worker->requestInterruption();
        m_worker->wait();
        delete m_worker;
    }
}

void Telemetry::toggle()
{
    if (m_worker) {
        m_worker->requestInterruption();
        m_status = "Disconnecting…";
        m_values.clear();
        emit changed();
        return;
    }
    m_status = "Searching for XX-STM32…";
    auto post = [this](const QString &status, QVariantList values = {}) {
        QMetaObject::invokeMethod(this, [this, status, values] {
            if (m_worker && !m_worker->isInterruptionRequested()) {
                m_status = status;
                m_values = values;
                emit changed();
            }
        }, Qt::QueuedConnection);
    };
    m_worker = QThread::create([post] {
        try {
            Session session;
            auto tree = objects();
            for (auto it = tree.begin(); it != tree.end(); ++it) {
                if (it.value().value(adapterInterface).value("Powered").toBool()) {
                    session.adapter = it.key().path();
                    break;
                }
            }
            if (session.adapter.isEmpty())
                throw QString("No powered Bluetooth adapter");
            session.device = findDevice(tree, session.adapter);
            QElapsedTimer timer;
            if (session.device.isEmpty()) {
                check(call(session.adapter, adapterInterface, "StartDiscovery"), "Scan failed");
                session.scanning = true;
                timer.start();
                while (!cancelled() && session.device.isEmpty() && timer.elapsed() < 15000) {
                    QThread::msleep(200);
                    tree = objects();
                    session.device = findDevice(tree, session.adapter);
                }
                session.stopScan();
            }
            if (cancelled()) return;
            if (session.device.isEmpty()) throw QString("XX-STM32 was not found");
            post("Connecting to XX-STM32…");
            const QDBusObjectPath path(session.device);
            if (!tree.value(path).value(deviceInterface).value("Connected").toBool()) {
                check(call(session.device, deviceInterface, "Connect", {}, 25000), "Connection failed");
                session.ownsConnection = true;
            }
            timer.start();
            while (!cancelled()) {
                tree = objects();
                const auto device = tree.value(path).value(deviceInterface);
                if (!device.value("Connected").toBool()) throw QString("Device disconnected");
                if (device.value("ServicesResolved").toBool()) break;
                if (timer.elapsed() >= 15000) throw QString("Service discovery timed out");
                QThread::msleep(150);
            }
            if (cancelled()) return;
            const auto paths = characteristicPaths(tree, session.device);
            if (paths.contains(QString())) throw QString("Device is missing a telemetry characteristic");
            NotificationStream stream;
            stream.device = session.device;
            stream.paths = paths;
            for (const auto &characteristic : paths) {
                if (cancelled()) return;
                const auto reply = call(characteristic, characteristicInterface, "ReadValue", {QVariantMap{}});
                check(reply, "Could not read XX-STM32");
                stream.values.append(measurement(stream.values.size(), reply.arguments().value(0).toByteArray()));
            }

            QEventLoop loop;
            auto bus = QDBusConnection::systemBus();
            if (!bus.connect("org.bluez", {}, "org.freedesktop.DBus.Properties", "PropertiesChanged",
                             &stream, SLOT(propertiesChanged(QString,QVariantMap,QStringList,QDBusMessage))))
                throw QString("Could not listen for Bluetooth updates");
            QObject::connect(&stream, &NotificationStream::updated, &loop, [&] {
                post("Connected", stream.values);
            });
            QObject::connect(&stream, &NotificationStream::ended, &loop, &QEventLoop::quit);
            QDBusServiceWatcher watcher("org.bluez", bus, QDBusServiceWatcher::WatchForUnregistration);
            QObject::connect(&watcher, &QDBusServiceWatcher::serviceUnregistered, &loop, [&] {
                stream.error = "Bluetooth service stopped";
                loop.quit();
            });
            for (const auto &characteristic : paths) {
                if (cancelled()) return;
                check(call(characteristic, characteristicInterface, "StartNotify"), "Could not subscribe to XX-STM32");
                session.subscriptions.append(characteristic);
            }
            post("Connected", stream.values);
            QTimer cancellationCheck;
            QObject::connect(&cancellationCheck, &QTimer::timeout, &loop, [&] {
                if (cancelled()) loop.quit();
            });
            cancellationCheck.start(100);
            if (!cancelled() && stream.error.isEmpty()) loop.exec();
            if (!stream.error.isEmpty()) throw stream.error;
        } catch (const QString &message) {
            post(message);
        }
    });
    connect(m_worker, &QThread::finished, this, [this] {
        if (m_worker->isInterruptionRequested())
            m_status = "Disconnected";
        m_values.clear();
        m_worker->deleteLater();
        m_worker = nullptr;
        emit changed();
    });
    m_worker->start();
    emit changed();
}

#include "telemetry.moc"
