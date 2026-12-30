#ifndef NATIVESENSORBACKEND_H
#define NATIVESENSORBACKEND_H

#include "../core/HardwareSnapshot.h"

class NativeSensorBackend
{
public:
    virtual ~NativeSensorBackend() {}
    virtual void poll(HardwareSnapshot &snapshot) = 0;
};

NativeSensorBackend *createNativeSensorBackend();
#endif
