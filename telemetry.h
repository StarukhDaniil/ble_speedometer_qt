#pragma once

#include <QObject>
#include <QVariant>
#include <QThread>
#include <QtQml/qqmlregistration.h>

class Telemetry : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(bool live READ live NOTIFY changed)
    Q_PROPERTY(QVariantList values READ values NOTIFY changed)

public:
    explicit Telemetry(QObject *parent = nullptr);
    ~Telemetry() override;
    QString status() const { return m_status; }
    bool active() const { return m_worker != nullptr; }
    bool live() const { return !m_values.isEmpty(); }
    QVariantList values() const { return m_values; }
    Q_INVOKABLE void toggle();

signals:
    void changed();

private:
    QString m_status = QStringLiteral("Disconnected");
    QVariantList m_values;
    QThread *m_worker = nullptr;
};
