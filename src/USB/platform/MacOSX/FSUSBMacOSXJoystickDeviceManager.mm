/**************************************************************************
Created by Alan Uthoff on 10/15/2013
Copyright (C) 2013

This Code is free software; you can redistribute it and/or
modify it under the terms of the zlib/libpng License as published
by the Free Software Foundation; either
version 2.1 of the License, or (at your option) any later version.
This software is provided 'as-is', without any express or implied warranty.

In no event will the authors be held liable for any damages arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute
it freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented;
you must not claim that you wrote the original software.
If you use this software in a product, an acknowledgment
in the product documentation would be appreciated but is not required.

2. Altered source versions must be plainly marked as such,
and must not be misrepresented as being the original software.

3. This notice may not be removed or altered from any source distribution.
**************************************************************************/
#if  ! __has_feature(objc_arc)
    #error This file must be compiled with ARC. Use -fobjc-arc flag (or convert project to ARC).
#endif

#include "USB/platform/MacOSX/FSUSBMacOSXJoystickDeviceManager.h"
#include "USB/platform/MacOSX/FSMacOSXJoystickDeviceManager.h" // FSMacHIDElementInfo
#include "USB/common/FSUSBJoystickDeviceManager.h"
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDLib.h>
#include <IOKit/IOKitLib.h>
#include <ForceFeedback/ForceFeedback.h>
#include "USB/platform/MacOSX/FSUSBMacOSXJoystick.h"
#include "USB/platform/MacOSX/FSMacUtil.h"
#include "stdio.h"
#include "../../../3rdParty/Mac/IOHID/IOHIDDevice_.h"
#include "common/FreeStickLog.h"
#import <GameController/GCController.h> //need to check on mac OS 11 if the device is handeld by GCController
#import <GameController/GCProductCategories.h>
#import "USB/platform/MacOSX/GCController+hidServices.h"//need to check on mac OS less than 11 if the device is handeld by GCController
#import <Foundation/Foundation.h>
#include <stdexcept>
#include <sstream>
#include <mach/mach_time.h>
#include <set>
using namespace freestick;

// Altered: live managers for requestHIDReconcile (main thread only).
static std::set<FSUSBMacOSXJoystickDeviceManager *> liveHIDManagers;

void requestHIDReconcile()
{
    dispatch_async(dispatch_get_main_queue(), ^{
        const std::set<FSUSBMacOSXJoystickDeviceManager *> managers = liveHIDManagers;
        for (FSUSBMacOSXJoystickDeviceManager * manager : managers)
        {
            if (liveHIDManagers.count(manager) == 0) continue;
            freestickDiag("HID reconcile: re-checking HID devices after GameController rejected a generic HID controller");
            manager->update();
        }
    });
}

FSUSBMacOSXJoystickDeviceManager::FSUSBMacOSXJoystickDeviceManager()
{
    // Altered: support failed/partial initialization and owner-loop teardown.
    hidManagerGamePad = nullptr;
    hidManagerJoyStick = nullptr;
    IOHIDDeviceToIDMap.clear();
    liveHIDManagers.insert(this);
}

unsigned int FSUSBMacOSXJoystickDeviceManager::getDeviceIDFromIOHIDevice(IOHIDDeviceRef deviceRef)
{
    if(IOHIDDeviceToIDMap.find(deviceRef) != IOHIDDeviceToIDMap.end())
       return IOHIDDeviceToIDMap[deviceRef];
    else
      return 0;
}



void FSUSBMacOSXJoystickDeviceManager::addDevice(FSBaseDevice * device)
{
    if(device->getClassType() == FSUSBMACOSXJoystickType)
    {
        FSUSBMacOSXJoystick * macDevice = (FSUSBMacOSXJoystick *) device;
        IOHIDDeviceToIDMap[macDevice->GetIOHIDDeviceRef()] = device->getJoystickID();
    }
    FSUSBJoystickDeviceManager::addDevice(device);
}


void  FSUSBMacOSXJoystickDeviceManager::removeDevice(FSBaseDevice * device)
{

    if(device && device->getClassType() == FSUSBMACOSXJoystickType)
    {
        FSUSBMacOSXJoystick * macDevice = (FSUSBMacOSXJoystick *) device;
        IOHIDDeviceToIDMap.erase(macDevice->GetIOHIDDeviceRef());
    }
    FSUSBJoystickDeviceManager::removeDevice(device);
}



io_service_t AllocForceFeedBackDeviceFromIOHIDDevice(IOHIDDeviceRef device)
{
    io_service_t FFDevice = IO_OBJECT_NULL;
    if(device)
    {
        CFMutableDictionaryRef matchDict = IOServiceMatching(kIOHIDDeviceKey);
        if(matchDict)
        {
            CFTypeRef typeRef = IOHIDDeviceGetProperty( device, CFSTR(kIOHIDLocationIDKey) );
            if(typeRef)
            {
                CFDictionaryAddValue(matchDict, CFSTR(kIOHIDLocationIDKey), typeRef);
                FFDevice =  IOServiceGetMatchingService(kIOMasterPortDefault, matchDict);

            }
            else
            {
                 CFRelease(matchDict);
            }
        }
    }
    return FFDevice;
}

bool FreeFFDevice(io_service_t FFDevice)
{
    kern_return_t results;
    results = IOObjectRelease(FFDevice);
    return (kIOReturnSuccess == results);
}

bool isForceFeedBackSupported(IOHIDDeviceRef device)
{
    //returning false for now since there is no way to test this right now
    return false;
    io_service_t FFDevice;
    FFCAPABILITIES FFDeviceAblities;
    FFDeviceObjectReference FFDeviceRef;
    bool returnValue = false;
    FFDevice = AllocForceFeedBackDeviceFromIOHIDDevice(device);
    if(FFDevice == IO_OBJECT_NULL)
        return false;

    HRESULT result = FFIsForceFeedback(FFDevice);
    if(result == FF_OK)
    {
        if(FFCreateDevice(FFDevice, &FFDeviceRef) == FF_OK)
        {
            if(FFDeviceGetForceFeedbackCapabilities(FFDeviceRef,&FFDeviceAblities) == FF_OK)
            {
                returnValue = true;
            }

        }
    }

    if(result != FFERR_INVALIDPARAM )
    {
        FreeFFDevice(FFDevice);
    }
    return returnValue;
}


void vibrateJoystick(IOHIDDeviceRef device)
{
    io_service_t FFDevice;
    FFCAPABILITIES FFDeviceAblities;
    FFDeviceObjectReference FFDeviceRef;
    FFEFFECT 		pEffectDefinition;
    memset(&pEffectDefinition, 0, sizeof(FFEFFECT));
    pEffectDefinition.dwSize = sizeof(FFEFFECT);
    pEffectDefinition.dwSamplePeriod= 0;
    pEffectDefinition.dwGain = 10000;
    pEffectDefinition.dwFlags = FFEFF_OBJECTOFFSETS;
    FFENVELOPE EnVelop;
    memset(&EnVelop,0,sizeof(FFENVELOPE));
    pEffectDefinition.lpEnvelope=&EnVelop;
    EnVelop.dwSize= sizeof(FFENVELOPE);


    FFEffectObjectReference 	pEffectReference;

    HRESULT reslut;
    kFFEffectType_ConstantForce_ID;

    FFDevice = AllocForceFeedBackDeviceFromIOHIDDevice(device);
    if(FFIsForceFeedback(FFDevice)== FF_OK)
    {
        if(FFCreateDevice(FFDevice, &FFDeviceRef) == FF_OK)
        {
            FFDeviceGetForceFeedbackCapabilities(FFDeviceRef,&FFDeviceAblities);
            if( FFDeviceSendForceFeedbackCommand(FFDeviceRef, FFSFFC_RESET) ==FF_OK)
            {
                reslut = FFDeviceSendForceFeedbackCommand(FFDeviceRef, FFSFFC_SETACTUATORSON);
            }
            reslut =FFDeviceCreateEffect(FFDeviceRef,
                                         kFFEffectType_ConstantForce_ID,
                                         &pEffectDefinition,
                                         &pEffectReference
                                         );
            if(reslut == FF_OK)
            {
                // FFEffectDownload(pEffectReference);
                FFEffectStart(pEffectReference,1,FFES_SOLO);

            }
        }
    }
    FreeFFDevice(FFDevice);
}

void FSUSBMacOSXJoystickDeviceManager::vibrateController(idNumber deviceID)
{
   FSUSBMacOSXJoystick * device =  (FSUSBMacOSXJoystick *) (getDevice(deviceID));
   vibrateJoystick( device->GetIOHIDDeviceRef());
}


void FSUSBMacOSXJoystickDeviceManager::findDpad(IOHIDDeviceRef device)
{
    return ;
    CFStringRef keys[2];
    CFNumberRef values[2];
    CFDictionaryRef criterion;
    int  GD = kHIDPage_GenericDesktop;
    int usage = kHIDUsage_GD_Hatswitch;
    values[0]= CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &GD);
    values[1]= CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &usage);
    keys[0] = CFSTR(kIOHIDElementUsagePageKey);
    keys[1] = CFSTR(kIOHIDElementUsageKey);
    signed long deviceArrayCount  = 0;
    criterion = CFDictionaryCreate(NULL, (const void **)keys, (const void **)values, 2, &kCFCopyStringDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    if (device) {
        assert( IOHIDDeviceGetTypeID() == CFGetTypeID(device) );

        CFArrayRef  deviceElements = IOHIDDeviceCopyMatchingElements(device, criterion, kIOHIDOptionsTypeSeizeDevice);
        CFIndex index;
        if(!deviceElements)
            return;
        deviceArrayCount = CFArrayGetCount(deviceElements);
        if(deviceArrayCount > 0)
        {
            for (index =0; index < deviceArrayCount;index++)
            {
                IOHIDElementRef elemnet = (IOHIDElementRef) CFArrayGetValueAtIndex(deviceElements, index);
                if(!elemnet)
                    continue;
                this->addMapping(getDeviceIDFromIOHIDevice(device),IOHIDElementGetCookie(elemnet),DPadUp);
            }
        }
    }

}

uint32_t FSUSBMacOSXJoystickDeviceManager::createIdForElement(uint32_t usage, uint32_t usagePage, uint32_t elementCookie, long vendorID, long productID )
{
    return FSUSBJoystickDeviceManager::createIdForElement(usage,usagePage);
}

bool isHidDeviceMFI(NSString * controllerId)
{
   // Query the controller list once; the previous code queried it twice and
   // never used the first result.
   NSArray<GCController *> * clist =  [GCController controllers];
    for(GCController * controller in clist)
       {
         // Altered: enumeration alone does not identify an MFi controller.
         // Preserve legacy matching where the category constant is unavailable.

        if (@available(macOS 12.0, *))
         {
             if (![controller.productCategory isEqualToString:GCProductCategoryMFi])
                 continue;
         }
         // Altered: compare normalized identifiers (see normalizeControllerIdentifier).
         if(controllerId != nil && [controller respondsToSelector:@selector(identifier)] && [controller identifier] != nil &&
            normalizeControllerIdentifier([[controller identifier] UTF8String]) == normalizeControllerIdentifier([controllerId UTF8String]))
         {
              return true;
         }
       }
       return false;
}

// Altered: true when GameController currently exposes the device with the given
// LOGICAL_DEVICE identifier only through its generic HID profile
// (GCProductCategoryHID, macOS 13+). Such devices use FreeStick's native mappings.
static bool isGenericHIDGameController(NSString * controllerId)
{
    if (controllerId == nil) return false;
    if (@available(macOS 13.0, *))
    {
        const std::string wanted = normalizeControllerIdentifier([controllerId UTF8String]);
        for (GCController * controller in [GCController controllers])
        {
            if (![controller respondsToSelector:@selector(identifier)] || [controller identifier] == nil) continue;
            if (normalizeControllerIdentifier([[controller identifier] UTF8String]) != wanted) continue;
            return [controller.productCategory isEqualToString:GCProductCategoryHID];
        }
    }
    return false;
}

bool isHidDeviceMFI(vendorIDType vendor,productIDType product)
{
     bool isMFI = false;
     uint16_t vendorID = 0;
     uint16_t productID = 0;
     for(GCController * controller in [GCController controllers])
     {
          // Altered: apply the same MFi category check as the identifier overload.
          if (@available(macOS 12.0, *))
          {
              if (![controller.productCategory isEqualToString:GCProductCategoryMFi])
                  continue;
          }
          // getVendroAndProductID() takes ownership of the +1 reference created here
          // (it calls CFBridgingRelease on it), so it must not be released again.
          // The previous extra CFBridgingRelease(ctr) over-released the controller
          // on the macOS < 11 path.
          const void * ctr = static_cast<const void *>(CFBridgingRetain(controller));
          auto vpId = getVendroAndProductID(ctr);
          if(vpId.first)
          {
             FSUSBJoystickDeviceManager::getUsageFromIdForElement(vpId.second,vendorID,productID);
             if(vendor == vendorID && product == productID)
             {
               isMFI = true;
               break;
             }
          }
     }
     return isMFI;
}

void FSUSBMacOSXJoystickDeviceManager::gamepadWasAdded(void* inContext, IOReturn /*inResult*/, void* /*inSender*/, IOHIDDeviceRef device) {
    FSUSBMacOSXJoystickDeviceManager * manager = (FSUSBMacOSXJoystickDeviceManager *) inContext;
    vendorIDType vendorID = static_cast<vendorIDType>(IOHIDDevice_GetVendorID(device));
    productIDType productID = static_cast<productIDType>(IOHIDDevice_GetProductID(device));
    NSString * physicalDeviceUniqueID = static_cast<NSString *>(( IOHIDDeviceGetProperty( device, CFSTR(kIOHIDPhysicalDeviceUniqueIDKey) ) ));
    NSString * serial = static_cast<NSString*>( ( IOHIDDeviceGetProperty( device, CFSTR(kIOHIDSerialNumberKey) ) ));
    if([physicalDeviceUniqueID length] == 0 && serial != nil)
    {
        physicalDeviceUniqueID = serial;
    }
    NSString * nsDeviceUniqueID = physicalDeviceUniqueID == nil ? nil: [NSString stringWithFormat:@"LOGICAL_DEVICE(%@)", physicalDeviceUniqueID];
    std::string deviceUniqueID = nsDeviceUniqueID ? [nsDeviceUniqueID UTF8String] : "";
    bool mfiController = true;
    BOOL mfiSupportController = NO;

    // Diagnostics only (FREESTICK_DIAG=1): record which check produced the decision.
    BOOL diagApiResult = NO;
    BOOL diagIdentifierMatch = NO;
    BOOL diagVidPidMatch = NO;
    const char * diagPath = "none";
    freestickDiag("HID gamepadWasAdded: vid=0x%04x pid=0x%04x physicalID=%s serial=%s uniqueID=%s",
                  (unsigned)vendorID, (unsigned)productID,
                  freestickDiagCString(( __bridge id)IOHIDDeviceGetProperty(device, CFSTR(kIOHIDPhysicalDeviceUniqueIDKey))),
                  freestickDiagCString(serial),
                  deviceUniqueID.empty() ? "(empty)" : deviceUniqueID.c_str());
    freestickDiagLogGameControllers("HID gamepadWasAdded");

    if(@available(macOS 13, *)) {
        diagPath = "macOS13+: supportsHIDDevice (excluding generic HID profile), then identifier";
         mfiSupportController = [GCController supportsHIDDevice:device];
         diagApiResult = mfiSupportController;
        // Altered: supportsHIDDevice: also returns YES once GameController has attached
        // its generic HID profile (observed: F310 D mode, category "HID"). That profile
        // is not a dedicated GameController layout, so native HID owns the device.
        if(mfiSupportController && isGenericHIDGameController(nsDeviceUniqueID))
        {
            freestickDiag("HID ownership: GameController exposes this device only via its generic HID profile; keeping native HID");
            mfiSupportController = NO;
        }
        else if(mfiSupportController == NO)
        {
           mfiSupportController = isHidDeviceMFI(nsDeviceUniqueID);
           diagIdentifierMatch = mfiSupportController;
        }
    }
    else if(@available(macOS 12, *)) {
        diagPath = "macOS12: identifier only (MFi category filter applies)";
         mfiSupportController = isHidDeviceMFI(nsDeviceUniqueID);
         diagIdentifierMatch = mfiSupportController;
    }
    else if(@available(macOS 11, *))
    {
        diagPath = "macOS11: supportsHIDDevice, then identifier";
        mfiSupportController = [GCController supportsHIDDevice:device];
        diagApiResult = mfiSupportController;
        if(mfiSupportController == NO)
        {
           mfiSupportController = isHidDeviceMFI(nsDeviceUniqueID);
           diagIdentifierMatch = mfiSupportController;
        }

    } else if(@available(macOS 10.9, *))
    {
        diagPath = "macOS<11: vendor/product match via hidServices";
        mfiSupportController = isHidDeviceMFI(vendorID,productID);
        diagVidPidMatch = mfiSupportController;
    }

    // Altered: GameController's side finds its devices by unique ID, so a device
    // without one (e.g. a Twin USB Joystick adapter, no serial number) would be
    // dropped by both sides. Native HID keeps it.
    if(mfiSupportController && deviceUniqueID.empty())
    {
        freestickDiag("HID ownership: no unique ID to match a GameController with; keeping native HID");
        mfiSupportController = NO;
    }

    freestickDiag("HID ownership: path=[%s] supportsHIDDevice=%d identifierMatch=%d vidPidMatch=%d => owner=%s",
                  diagPath, (int)diagApiResult, (int)diagIdentifierMatch, (int)diagVidPidMatch,
                  mfiSupportController ? "GameController (HID skipped)" : "native HID");

    if(mfiSupportController == NO)
    {
        manager->addDevice(device,deviceUniqueID);
        mfiController = false;
    }

    // Altered: record only GameController-owned devices. FSMFIJoystickDeviceManager
    // accepts a GameController only when it finds it here, so HID-owned devices
    // (e.g. F310 D mode, which GameController also exposes with category "HID")
    // stay on native HID instead of being handed over.
    if(deviceUniqueID != "" && mfiSupportController)
    {
        const bool newlyOwned = !getVendorAndProductFromUniqueID(deviceUniqueID).first;
        connectUniqueIDControllers(deviceUniqueID,FSUSBJoystickDeviceManager::createIdForElement(vendorID,productID));
        // Altered: keep reading it, unlisted, for the raw values GameController hides.
        manager->addPairedHIDView(device, deviceUniqueID, vendorID, productID);
        // GameController may already have reported this controller and left it
        // pending; ask it to look again. Only for new entries, so repeated HID
        // callbacks for the same device do not queue repeated refreshes.
        if(newlyOwned) requestGameControllerReconcile();
    }
    else if(mfiSupportController)
    {
        // Diagnostics: GameController claims this device but there is no unique ID to
        // correlate it with, so FSMFIJoystickDeviceManager::addMFIDevice cannot match it.
        freestickDiag("WARNING: GameController-owned HID device has no unique ID; MFI side cannot match it (vid=0x%04x pid=0x%04x)",
                      (unsigned)vendorID, (unsigned)productID);
    }
}

void FSUSBMacOSXJoystickDeviceManager::gamepadWasRemoved(void* inContext, IOReturn inResult, void* inSender, IOHIDDeviceRef device) {
    FSUSBMacOSXJoystickDeviceManager * manager = (FSUSBMacOSXJoystickDeviceManager *) inContext;
    manager->removePairedHIDView(device);
    manager->removeDevice(device);
    EE_DEBUG<<"Gamepad was unplugged"<<std::endl;
}

void FSUSBMacOSXJoystickDeviceManager::gamepadAction(void* inContext, IOReturn inResult, void* inSender, IOHIDValueRef value) {
    static std::stack<FSUSBElementInfoMap> inputTypes;
    IOHIDElementRef element = IOHIDValueGetElement(value);
    IOHIDElementType type = IOHIDElementGetType(element);
    if(!(type == kIOHIDElementTypeInput_Axis || type == kIOHIDElementTypeInput_Button || type == kIOHIDElementTypeInput_Misc || type == kIOHIDElementTypeInput_ScanCodes))
    {
        return ;
    }

    IOHIDDeviceRef device = IOHIDElementGetDevice(element);
    uint32_t usage = 0;
    uint32_t usagePage = 0;
    uint32_t elementID = IOHIDElementGetCookie(element);
    uint32_t uniqueElementID = 0;
    CFIndex min = IOHIDElementGetLogicalMin(element);
    CFIndex max = IOHIDElementGetLogicalMax(element);

    int elementValue = 0;
    if(IOHIDValueGetLength(value) > static_cast<CFIndex>(sizeof(CFIndex)))
    {
        return ;
    }

    elementValue=  static_cast<int>(IOHIDValueGetIntegerValue(value));
    double_t elementScaleValue = IOHIDValueGetScaledValue(value,kIOHIDValueScaleTypeCalibrated);
    usage =IOHIDElementGetUsage(element);
    usagePage = IOHIDElementGetUsagePage(element);

    FSUSBMacOSXJoystickDeviceManager * manager = (FSUSBMacOSXJoystickDeviceManager *) inContext;
    idNumber deviceID = manager->getDeviceIDFromIOHIDevice(device);
    const FSUSBJoystick * fsDevice = manager->getUSBJoystickDevice(deviceID);
    if(fsDevice) {
        uniqueElementID = FSUSBMacOSXJoystickDeviceManager::createIdForElement(usage,usagePage,elementID,fsDevice->getVendorID(),fsDevice->getProductID());
    }
    else
    {
        // Altered: not listed; GameController may list it (paired HID view).
        manager->updatePairedHIDView(device, elementID, elementValue);
    }


    FSUSBJoyStickInputElement * elementDevice = NULL;

    if(fsDevice)
    {
        elementDevice =  (FSUSBJoyStickInputElement * )fsDevice->findInputElement(uniqueElementID);
    }
    if(elementDevice)
    {
       // When IOKit received the value, in Mach absolute time.
       static const mach_timebase_info_data_t timebase = [] { mach_timebase_info_data_t info{}; mach_timebase_info(&info); return info; }();
       FSTimestamp sourceTime;
       sourceTime.nanoseconds = static_cast<int64_t>(IOHIDValueGetTimeStamp(value) * timebase.numer / timebase.denom);
       sourceTime.resolutionNanoseconds = timebase.numer > timebase.denom ? timebase.numer / timebase.denom : 1;
       sourceTime.source = FSTimestampOSEvent;
       sourceTime.domain = FSClockAppleMachAbsolute;
       manager->setSourceTimestamp(sourceTime);
       if(manager->hasRawInputListeners())
           manager->reportElementValue(deviceID, *elementDevice, elementValue);
       elementDevice->getMapping(elementValue,inputTypes);
       bool isValueVaild = elementDevice->isValueInDeadZone(elementValue);
        if(isValueVaild)
        {
            EE_DEBUG<<"Gamepad talked! type of input "<<(unsigned int)IOHIDElementGetType(element)<<" id: "<<uniqueElementID<<" macOS cookie id: "<< elementID<<std::endl;
            if(type == kIOHIDElementTypeInput_Button || type == kIOHIDElementTypeInput_Misc )
            {
                EE_DEBUG<<"Element value: "<<elementValue<<" element scaled value "<<elementScaleValue<<std::endl;

                EE_DEBUG<<"Element Usage page"<<usagePage<<" with Usage "<<usage<<" min "<<min<<" max "<<max<<std::endl;

            }
            EE_DEBUG<<std::endl;
        }
      while(!inputTypes.empty())
      {
        FSUSBElementInfoMap inputType = inputTypes.top();

        FreeStickEventType eventType =  IFSEvent::getEventFromInputType(inputType.getDeviceInput());

        if(FS_isCombinedTriggers(inputType.getDeviceInput()))
        {
            manager->inputOnCombinedTriggersChanged(inputType.getDeviceInput(),deviceID,elementDevice->getJoystickID(),
                                                    elementDevice->getValue(),!isValueVaild,
                                                    elementDevice->getOldValue(),
                                                    !elementDevice->isValueInDeadZone(elementDevice->getOldValue()),
                                                    static_cast<minMaxNumber>(IOHIDElementGetLogicalMin(element)),
                                                    static_cast<minMaxNumber>(IOHIDElementGetLogicalMax(element)));
        }
        //pass in FSEventMaping so we can map release vs press
        else if( eventType != FS_LAST_EVENT && inputType.getDeviceInput() != LastInput)
        {
            if(!isValueVaild)
            {
                manager->inputOnDeviceChangedWithNormilzedValues(eventType,inputType.getEventMapping(),inputType.getDeviceInput(),
                                                                 deviceID,elementDevice->getJoystickID(),
                                                                 0,0);
            }
            else
            {
                manager->inputOnDeviceChanged(eventType,inputType.getEventMapping(),inputType.getDeviceInput(),
                                              deviceID,elementDevice->getJoystickID(),
                                              elementDevice->getValue(),0,
                                              static_cast<minMaxNumber>(IOHIDElementGetLogicalMin(element)),
                                              static_cast<minMaxNumber>(IOHIDElementGetLogicalMax(element)));
            }
        }
        inputTypes.pop();
      }
      manager->setSourceTimestamp(FSTimestamp());
    }

}


void setupIOHDIManager(IOHIDManagerRef & hidManager,int device,void * thisptr )
{
    hidManager = IOHIDManagerCreate( kCFAllocatorDefault, kIOHIDOptionsTypeNone);
    if (!hidManager) throw std::runtime_error("IOHIDManagerCreate failed");
    CFStringRef keys[2];
    CFNumberRef values[2];
    CFDictionaryRef criterion;
    int  GD = kHIDPage_GenericDesktop;
    values[0]= CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &GD);
    values[1]= CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &device);
    keys[0] = CFSTR(kIOHIDDeviceUsagePageKey);
    keys[1] = CFSTR(kIOHIDDeviceUsageKey);
    criterion = CFDictionaryCreate(NULL, (const void **)keys, (const void **)values, 2, &kCFCopyStringDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    IOHIDManagerSetDeviceMatching(hidManager, criterion);
    IOHIDManagerRegisterDeviceMatchingCallback(hidManager, FSUSBMacOSXJoystickDeviceManager::gamepadWasAdded,thisptr);
    IOHIDManagerRegisterDeviceRemovalCallback(hidManager, FSUSBMacOSXJoystickDeviceManager::gamepadWasRemoved,thisptr);
    IOHIDManagerScheduleWithRunLoop(hidManager, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);

    //IOReturn tIOReturn =
    IOReturn opened = IOHIDManagerOpen(hidManager, kIOHIDOptionsTypeNone);
    if (opened != kIOReturnSuccess) {
        IOHIDManagerUnscheduleFromRunLoop(hidManager, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
        CFRelease(hidManager); hidManager = nullptr;
        CFRelease(criterion); CFRelease(values[0]); CFRelease(values[1]);
        std::ostringstream message;
        message << "IOHIDManagerOpen failed (0x" << std::hex << static_cast<uint32_t>(opened)
                << "); check USB sandbox entitlement/device access";
        throw std::runtime_error(message.str());
    }
    IOHIDManagerRegisterInputValueCallback(hidManager,  FSUSBMacOSXJoystickDeviceManager::gamepadAction, thisptr);
    //IOHIDManagerRegisterInputReportCallback( hidManager,foo,thisptr);
    CFRelease(criterion);
    CFRelease(values[0]);
    CFRelease(values[1]);

}


void FSUSBMacOSXJoystickDeviceManager::init()
{
    // Altered: initialize once on the callback/run-loop owner.
    if (![NSThread isMainThread]) {
        EE_ERROR << "FreeStick IOHID init requires main thread; initialization skipped" << std::endl;
        return;
    }
    if (hidManagerGamePad && hidManagerJoyStick) return;
    FSUSBJoystickDeviceManager::init();
    setupIOHDIManager(hidManagerGamePad, kHIDUsage_GD_GamePad, this);
    setupIOHDIManager(hidManagerJoyStick, kHIDUsage_GD_Joystick, this);
    update();
}

void FSUSBMacOSXJoystickDeviceManager::update()
{
    if (![NSThread isMainThread]) {
        EE_ERROR << "FreeStick IOHID update requires main thread; update skipped" << std::endl;
        return;
    }
    // Reconcile preconnected/foreground HID devices. Matching callbacks and
    // explicit scans share the existing duplicate-device guard.
    for (IOHIDManagerRef hid : {hidManagerGamePad, hidManagerJoyStick}) {
        if (!hid) continue;
        CFSetRef devices = IOHIDManagerCopyDevices(hid);
        freestickDiag("HID update(): %s manager reports %ld device(s) via IOHIDManagerCopyDevices",
                      hid == hidManagerGamePad ? "gamepad" : "joystick",
                      devices ? (long)CFSetGetCount(devices) : 0L);
        if (!devices) continue;
        std::vector<const void *> values(CFSetGetCount(devices));
        CFSetGetValues(devices, values.data());
        for (const void * value : values)
            gamepadWasAdded(this, kIOReturnSuccess, nullptr, (IOHIDDeviceRef)value);
        CFRelease(devices);
    }
}


FSUSBMacOSXJoystickDeviceManager::~FSUSBMacOSXJoystickDeviceManager()
{
    liveHIDManagers.erase(this);
    // Altered: quiesce callbacks before base-class/device destruction. The
    // creating/main run loop is the only supported owner for this backend.
    auto close = [this]() {
        while (!_pairedHIDViews.empty()) removePairedHIDView(_pairedHIDViews.begin()->first);
        for (const auto & entry : IOHIDDeviceToIDMap) {
            const auto * device = static_cast<const FSUSBMacOSXJoystick *>(getDevice(entry.second));
            if (device) dissconnectUniqueIDControllers(device->getPhysicalDeviceUniqueID());
        }
        for (IOHIDManagerRef hid : {hidManagerGamePad, hidManagerJoyStick}) {
            if (!hid) continue;
            IOHIDManagerRegisterDeviceMatchingCallback(hid, nullptr, nullptr);
            IOHIDManagerRegisterDeviceRemovalCallback(hid, nullptr, nullptr);
            IOHIDManagerRegisterInputValueCallback(hid, nullptr, nullptr);
            IOHIDManagerUnscheduleFromRunLoop(hid, CFRunLoopGetMain(), kCFRunLoopDefaultMode);
            IOHIDManagerClose(hid, kIOHIDOptionsTypeNone);
            CFRelease(hid);
        }
        hidManagerGamePad = nullptr; hidManagerJoyStick = nullptr;
    };
    if ([NSThread isMainThread]) close();
    else dispatch_sync(dispatch_get_main_queue(), ^{ close(); });
}

// Altered: paired HID views. GameController lists these controllers; IOHID
// opens each one as well (the manager's own open does not deliver their
// values) and keeps the raw value of every input element, for
// FSMacOSXJoystickDeviceManager::getPairedHIDElement. IOHID decodes only
// controllers whose reports its descriptor describes (an Xbox controller over
// Bluetooth); others give no element values.
void FSUSBMacOSXJoystickDeviceManager::addPairedHIDView(IOHIDDeviceRef device, const std::string & identifier,
                                                       vendorIDType vendorID, productIDType productID)
{
    if (_pairedHIDViews.find(device) != _pairedHIDViews.end() || IOHIDDeviceToIDMap.find(device) != IOHIDDeviceToIDMap.end())
        return;
    if (IOHIDDeviceOpen(device, kIOHIDOptionsTypeNone) != kIOReturnSuccess)
        return;
    CFRetain(device);
    PairedHIDView & view = _pairedHIDViews[device];
    view.identifier = normalizeControllerIdentifier(identifier);
    view.vendorID = vendorID;
    view.productID = productID;
    CFArrayRef elements = IOHIDDeviceCopyMatchingElements(device, NULL, kIOHIDOptionsTypeNone);
    if (!elements)
        return;
    for (CFIndex i = 0; i < CFArrayGetCount(elements); ++i)
    {
        IOHIDElementRef element = (IOHIDElementRef)CFArrayGetValueAtIndex(elements, i);
        const IOHIDElementType type = IOHIDElementGetType(element);
        if (type != kIOHIDElementTypeInput_Axis && type != kIOHIDElementTypeInput_Button && type != kIOHIDElementTypeInput_Misc)
            continue;
        PairedHIDField field;
        field.cookie = IOHIDElementGetCookie(element);
        field.elementID = createIdForElement(IOHIDElementGetUsage(element), IOHIDElementGetUsagePage(element),
                                             field.cookie, vendorID, productID);
        field.logicalMin = static_cast<minMaxNumber>(IOHIDElementGetLogicalMin(element));
        field.logicalMax = static_cast<minMaxNumber>(IOHIDElementGetLogicalMax(element));
        view.fields.push_back(field);
    }
    CFRelease(elements);
}

void FSUSBMacOSXJoystickDeviceManager::removePairedHIDView(IOHIDDeviceRef device, bool close)
{
    const auto found = _pairedHIDViews.find(device);
    if (found == _pairedHIDViews.end())
        return;
    _pairedHIDViews.erase(found);
    if (close)
        IOHIDDeviceClose(device, kIOHIDOptionsTypeNone);
    CFRelease(device);
}

void FSUSBMacOSXJoystickDeviceManager::updatePairedHIDView(IOHIDDeviceRef device, IOHIDElementCookie cookie, physicalValueNumber value)
{
    const auto found = _pairedHIDViews.find(device);
    if (found == _pairedHIDViews.end())
        return;
    for (PairedHIDField & field : found->second.fields)
    {
        if (field.cookie == cookie)
        {
            field.hasValue = true;
            field.value = value;
            return;
        }
    }
}

bool FSUSBMacOSXJoystickDeviceManager::findPairedHIDElement(const std::string & identifier, FSDeviceInput input,
                                                           FSMacHIDElementInfo & info) const
{
    if (identifier.empty())
        return false;
    for (const auto & entry : _pairedHIDViews)
    {
        const PairedHIDView & view = entry.second;
        if (view.identifier != identifier)
            continue;
        const deviceID vendorProductID = createVPId(view.vendorID, view.productID);
        const auto digital = _usageMapToInputEvent.find(vendorProductID);
        const auto ranges = _usageMapToInputRangeEvent.find(vendorProductID);
        for (const PairedHIDField & field : view.fields)
        {
            bool gives = false;
            if (digital != _usageMapToInputEvent.end())
            {
                const auto button = digital->second.find(field.elementID);
                gives = button != digital->second.end() && button->second == input;
            }
            if (!gives && ranges != _usageMapToInputRangeEvent.end())
            {
                const auto element = ranges->second.find(field.elementID);
                if (element != ranges->second.end())
                    for (const FSUSBElementInfoMap & range : element->second)
                        gives = gives || range.getDeviceInput() == input;
            }
            if (!gives)
                continue;
            info.elementID = field.elementID;
            info.logicalMin = field.logicalMin;
            info.logicalMax = field.logicalMax;
            info.hasValue = field.hasValue;
            info.value = field.value;
            return true;
        }
        return false;
    }
    return false;
}

void FSUSBMacOSXJoystickDeviceManager::addDevice(IOHIDDeviceRef  device, const std::string & physicalDeviceUniqueID)
{
    // Altered: listed now, so no longer a paired view. It stays open: closing
    // it would also stop the values IOHID delivers for the listed device.
    removePairedHIDView(device, false);
    if(IOHIDDeviceToIDMap.find(device) == IOHIDDeviceToIDMap.end())
    {

        FSUSBMacOSXJoystick * temp = new FSUSBMacOSXJoystick(device, this->getNextID(),0,0,0,isForceFeedBackSupported(device),physicalDeviceUniqueID);
        temp->Init(*this);
        this->addDevice(temp);
        //findDpad(device);
        EE_DEBUG<<"Gamepad was plugged in with "<<temp->getNumberOfButtons()<<" buttons and "<<temp->getNumberOfAnlogSticks()<<" sticks"<<std::endl;
    }

}

void FSUSBMacOSXJoystickDeviceManager::removeDevice(IOHIDDeviceRef device)
{
    if(this->IOHIDDeviceToIDMap.find(device) != IOHIDDeviceToIDMap.end())
    {
        FSUSBMacOSXJoystick * deviceToDelete = (FSUSBMacOSXJoystick *)this->getDevice(this->IOHIDDeviceToIDMap[device]);
        dissconnectUniqueIDControllers(deviceToDelete->getPhysicalDeviceUniqueID());
        this->removeDevice((FSBaseDevice *)deviceToDelete);
    }
}

bool  FSUSBMacOSXJoystickDeviceManager::isDeviceInOtherManagers(void * manager, freestick::vendorIDType vendorID, freestick::productIDType prodcutID)
{
    return deviceMap.end() != std::find_if(deviceMap.begin(),deviceMap.end(),[vendorID,prodcutID](std::pair<unsigned int, FSBaseDevice * > device){
        if(device.second->getClassType() == FSUSBMACOSXJoystickType){
            FSUSBMacOSXJoystick * macDevice = static_cast<FSUSBMacOSXJoystick*>(device.second);
            return macDevice->getVendorID() == vendorID && macDevice->getProductID() == prodcutID;
        }
        else
        {
            return false;
        }
    });
}

bool  FSUSBMacOSXJoystickDeviceManager::removeDeviceFromManagers(freestick::vendorIDType vendorID, freestick::productIDType prodcutID)
{
    bool returnValue = false;
    std::vector <FSUSBMacOSXJoystick *> idsToRemove;

    for(const auto & controller : deviceMap)
    {
        if(controller.second->getClassType() == FSUSBMACOSXJoystickType){
            FSUSBMacOSXJoystick * device = static_cast<FSUSBMacOSXJoystick*>(controller.second);
            if(device->getVendorID() == vendorID && device->getProductID() == prodcutID )
            {
                idsToRemove.push_back(device);
            }
        }
    }

    returnValue = idsToRemove.size() > 0;
    for(auto * deviceToDelete : idsToRemove)
    {
        dissconnectUniqueIDControllers(deviceToDelete->getPhysicalDeviceUniqueID());
        this->removeDevice((FSBaseDevice *)deviceToDelete);
    }
    idsToRemove.clear();
    return returnValue;
}

