#pragma once
#include <string>
#include "Interfaces/IMuitControllerManager.h"
void connectUniqueIDControllers(const std::string & identifier, u_int32_t vendorAndProductID);
void dissconnectUniqueIDControllers(const std::string & identifier);
std::pair<bool,uint32_t> getVendorAndProductFromUniqueID(const std::string & identifier);
bool isDeviceInOtherManagers(void * manager, freestick::vendorIDType vendorID, freestick::productIDType prodcutID);
bool removeDeviceFromManagers(freestick::vendorIDType vendorID, freestick::productIDType prodcutID);
void setManger(freestick::IMuitControllerManager * manager);
void unSetManger();
std::pair<bool,uint32_t> getVendroAndProductID(const void * controller);
bool isMFISupported();
// Altered: identifier comparison that ignores IOKit/GameController spelling differences.
std::string normalizeControllerIdentifier(const std::string & identifier);
// Altered: asynchronously (main queue) re-run GameController discovery on live
// FSMFIJoystickDeviceManager instances. Called when the HID side records a newly
// GameController-owned device so a controller GameController reported earlier is
// not lost. Never runs synchronously inside the caller.
void requestGameControllerReconcile();
// Altered: the reverse. Asynchronously (main queue) re-run the ownership check of
// live FSUSBMacOSXJoystickDeviceManager instances for their connected HID devices.
// Called when GameController rejects a controller (generic HID profile) that the
// HID side skipped because GameController had not set it up yet.
void requestHIDReconcile();

// Diagnostics (no behavior change). Enabled at runtime with FREESTICK_DIAG=1 in
// the environment; output goes to stderr so it works in the harness and in
// host applications without rebuilding.
bool freestickDiagEnabled();
void freestickDiag(const char * format, ...) __attribute__((format(printf, 1, 2)));
void freestickDiagLogGameControllers(const char * where);
#ifdef __OBJC__
#import <Foundation/Foundation.h>
static inline const char * freestickDiagCString(id obj)
{
    if (!obj) return "(null)";
    if ([obj isKindOfClass:[NSString class]])
    {
        const char * s = [(NSString *)obj UTF8String];
        return s ? s : "(null)";
    }
    return "(non-string)";
}
#endif
