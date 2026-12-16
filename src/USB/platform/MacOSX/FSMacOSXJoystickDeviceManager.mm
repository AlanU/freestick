#include "USB/platform/MacOSX/FSMacOSXJoystickDeviceManager.h"
#include "USB/platform/MacOSX/FSUSBMacOSXJoystickDeviceManager.h"
#include "USB/platform/iOS/FSMFIJoystickManager.h"
#include "USB/platform/iOS/FSMFIJoystick.h"
#include "USB/platform/MacOSX/FSMacUtil.h"
#import <GameController/GameController.h>
#include <CoreFoundation/CoreFoundation.h>
using namespace freestick;

FSMacOSXJoystickDeviceManager::FSMacOSXJoystickDeviceManager()
{
   //TODO fix name of header file FSMFIJoystickDeviceManager
    managers.reserve(2);

    const bool mfiSupported = isMFISupported();

    if (mfiSupported)
    {
        // Trigger asynchronous GameController discovery before
        // starting native HID enumeration.
        (void)[GCController controllers];

        // Allow GameController to process initial discovery events.
        if ([NSThread isMainThread])
        {
            CFRunLoopRunInMode( kCFRunLoopDefaultMode, 0.1, false);
        }
    }

    freestickDiag("FSMacOSXJoystickDeviceManager ctor: mfiSupported=%d mainThread=%d",
                  (int)mfiSupported, (int)[NSThread isMainThread]);
    if (mfiSupported) freestickDiagLogGameControllers("ctor after GameController priming/pump");

    FSUSBMacOSXJoystickDeviceManager *macLegacy = new FSUSBMacOSXJoystickDeviceManager;

    setManger(macLegacy);
    _hidManager = macLegacy;

    // Preserve native HID ownership priority.
    managers.push_back(unique_ptr_of_managers(macLegacy));

    if (mfiSupported)
    {
        managers.push_back(unique_ptr_of_managers(new FSMFIJoystickDeviceManager));
    }

}

FSMacOSXJoystickDeviceManager::~FSMacOSXJoystickDeviceManager()
{
    unSetManger();
}

bool FSMacOSXJoystickDeviceManager::getPairedHIDElement(idNumber deviceID, FSDeviceInput input, FSMacHIDElementInfo & info)
{
    const FSBaseDevice * device = getDevice(deviceID);
    if (!_hidManager || !device || device->getClassType() != FSMFIJoystickType)
        return false;
    const auto * controller = static_cast<const FSMFIJoystick *>(device);
    return _hidManager->findPairedHIDElement(controller->getPairedHIDIdentifier(), input, info);
}

void FSMacOSXJoystickDeviceManager::update()
{
    // Altered: forward reconciliation to both existing native managers.
    FSMultJoystickDeviceManger::update();
}
