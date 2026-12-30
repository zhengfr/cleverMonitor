#ifndef AUTOSTART_H
#define AUTOSTART_H

#include <QString>

class AutoStart
{
public:
    static bool isEnabled();
    static bool setEnabled(bool enabled, QString *error = 0);
};

#endif
