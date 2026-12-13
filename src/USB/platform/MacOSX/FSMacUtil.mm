#if  ! __has_feature(objc_arc)
    #error This file must be compiled with ARC. Use -fobjc-arc flag (or convert project to ARC).
#endif
#include "USB/platform/MacOSX/FSMacUtil.h"
#include "USB/common/FSUSBJoystickDeviceManager.h"
#include <unordered_map>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#import "USB/platform/MacOSX/GCController+hidServices.h"
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDLib.h>

typedef struct CF_BRIDGED_TYPE(id) __IOHIDServiceClient * IOHIDServiceClientRef;
extern "C" CFTypeRef _Nullable IOHIDServiceClientCopyProperty(IOHIDServiceClientRef service, CFStringRef key);
std::unordered_map<std::string,uint32_t> identifierToVPIDContorllers;
freestick::IMuitControllerManager * iMuitManager = nullptr; //Does not own memeory

// Altered: IOKit and GameController spell the same identifier differently, e.g.
// HID serial "LOGICAL_DEVICE(A0:AB:51:B4:A2:36)" vs GameController
// "LOGICAL_DEVICE(a0-ab-51-b4-a2-36)" for a Bluetooth DualSense. Compare a
// normalized form: ASCII lowercase with ':' and '-' removed.
std::string normalizeControllerIdentifier(const std::string & identifier)
{
    std::string normalized;
    normalized.reserve(identifier.size());
    for (char c : identifier)
    {
        if (c == ':' || c == '-') continue;
        normalized.push_back((c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c);
    }
    return normalized;
}

void connectUniqueIDControllers(const std::string & identifier, u_int32_t vendorAndProductID)
{
    identifierToVPIDContorllers[normalizeControllerIdentifier(identifier)] = vendorAndProductID;
}

void dissconnectUniqueIDControllers(const std::string & identifier)
{
      identifierToVPIDContorllers.erase(normalizeControllerIdentifier(identifier));
}

std::pair<bool,uint32_t> getVendorAndProductFromUniqueID(const std::string & identifier)
{
    uint32_t vpId = 0;
    bool vaild = false;
    auto found = identifierToVPIDContorllers.find(normalizeControllerIdentifier(identifier));
    if( found != identifierToVPIDContorllers.end())
    {
        vaild = true;
        vpId = found->second;
    }
    return std::pair<bool,uint32_t>(vaild,vpId);
}

bool isDeviceInOtherManagers(void * manager, freestick::vendorIDType vendorID, freestick::productIDType prodcutID)
{
    if(iMuitManager != nullptr)
    {
        return iMuitManager->isDeviceInOtherManagers( manager,  vendorID, prodcutID);
    }
    else
    {
        return false;
    }
}

bool removeDeviceFromManagers(freestick::vendorIDType vendorID, freestick::productIDType prodcutID)
{
    if(iMuitManager != nullptr)
    {
        return iMuitManager->removeDeviceFromManagers(vendorID, prodcutID);
    }
    else
    {
        return false;
    }
}

void setManger(freestick::IMuitControllerManager * manager)
{
    iMuitManager = manager;
}

void unSetManger()
{
    iMuitManager = nullptr;
}

std::pair<bool,uint32_t> getVendroAndProductID(const void * controller)
{
    uint16_t vendorID = 0;
    uint16_t productID = 0;
    GCController * gccontroller = static_cast<GCController*>(CFBridgingRelease(controller));
    controller = nullptr;
    for (_GCCControllerHIDServiceInfo *serviceInfo in gccontroller.hidServices) {
        if (serviceInfo.service)
        {
                int vendorInt = 0 ;
                int productInt = 0;
                CFNumberRef vendor = static_cast<CFNumberRef>(IOHIDServiceClientCopyProperty(serviceInfo.service, CFSTR(kIOHIDVendorIDKey)));
                if (vendor)
                {
                    CFNumberGetValue(vendor, kCFNumberSInt32Type, &vendorInt);
                    vendorID = vendorInt;
                    CFRelease(vendor);
                }

                CFNumberRef product = static_cast<CFNumberRef>(IOHIDServiceClientCopyProperty(serviceInfo.service, CFSTR(kIOHIDProductIDKey)));
                if (product)
                {
                    CFNumberGetValue(product, kCFNumberSInt32Type, &productInt);
                    productID = productInt;
                    CFRelease(product);
                }
                return std::pair<bool,uint32_t>(true,freestick::FSUSBJoystickDeviceManager::createIdForElement(vendorID,productID));
        }
    }
    return std::pair<bool,uint32_t>(false,0);
}

bool isMFISupported()
{
    bool mfi = false;
    if(@available(macOS 10.9, *))
    {
        mfi = true;
    }
    return mfi;
}

bool freestickDiagEnabled()
{
    static const bool enabled = []() {
        const char * value = getenv("FREESTICK_DIAG");
        return value != nullptr && value[0] != '\0' && value[0] != '0';
    }();
    return enabled;
}

void freestickDiag(const char * format, ...)
{
    if (!freestickDiagEnabled()) return;
    char buffer[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    fprintf(stderr, "[FreeStick diag][%s] %s\n", [NSThread isMainThread] ? "main" : "bg", buffer);
}

void freestickDiagLogGameControllers(const char * where)
{
    if (!freestickDiagEnabled()) return;
    NSArray<GCController *> * controllers = [GCController controllers];
    freestickDiag("%s: GCController count=%lu", where, (unsigned long)[controllers count]);
    for (GCController * controller in controllers)
    {
        NSString * category = nil;
        if (@available(macOS 10.15, *))
        {
            category = controller.productCategory;
        }
        NSString * identifier = [controller respondsToSelector:@selector(identifier)] ? [controller identifier] : nil;
        freestickDiag("  gc vendorName=%s category=%s identifier=%s extendedGamepad=%d",
                      freestickDiagCString(controller.vendorName),
                      freestickDiagCString(category),
                      freestickDiagCString(identifier),
                      controller.extendedGamepad != nil ? 1 : 0);
    }
}
