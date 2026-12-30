#ifndef TEMPLATEDOCUMENT_H
#define TEMPLATEDOCUMENT_H

#include <QDir>
#include <QImage>
#include <QList>
#include <QSize>
#include <QString>

#include "Component.h"

class TemplateDocument
{
public:
    TemplateDocument();

    QString name;
    int width;
    int height;
    QList<Component> components;

    bool load(const QString &directory, QString *error = 0);
    bool save(const QString &directory, QString *error = 0) const;
    QString directory() const;
    QDir root() const;
    QString resolvedPath(const QString &relative) const;
    QImage background() const;
    void setBackground(const QImage &image);

    static TemplateDocument createDefault(const QString &name = QStringLiteral("未命名模板"));
    static bool validateSize(int width, int height, QString *error = 0);
    static QSize readSize(const QString &directory);

private:
    QDir m_root;
    QImage m_background;
};

#endif
