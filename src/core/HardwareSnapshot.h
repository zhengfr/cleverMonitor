#ifndef HARDWARESNAPSHOT_H
#define HARDWARESNAPSHOT_H

#include <QHash>
#include <QString>
#include <QVariant>

class HardwareSnapshot
{
public:
    void set(const QString &key, const QVariant &value);
    void remove(const QString &key);
    void merge(const HardwareSnapshot &other);
    QVariant value(const QString &key) const;
    bool contains(const QString &key) const;
    double number(const QString &key, bool *ok = 0) const;
    QString text(const QString &key) const;
    const QHash<QString, QVariant> &all() const;

    static HardwareSnapshot mock();

private:
    QHash<QString, QVariant> m_values;
};

#endif
