#if  ! __has_feature(objc_arc)
    #error This file must be compiled with ARC. Use -fobjc-arc flag (or convert project to ARC).
#endif
#include "USB/platform/iOS/FSMFIJoystickManager.h"
#include "USB/platform/iOS/FSMFIJoystick.h"
#include "USB/common/FSUSBJoystickDeviceManager.h"
#include <array>
// Altered: include complete gamepad types with current Apple SDKs.
#import <GameController/GameController.h>
#import <Foundation/Foundation.h>
using namespace freestick;

// Altered: GameController callbacks reach a manager only while it is alive on
// its owning (main) thread; no manager is permanently retained.
#include <map>
#include <memory>
#include "common/FreeStickLog.h"
namespace {
struct MFILifetime {
    FSMFIJoystickDeviceManager * owner = nullptr;
    id connectedObserver = nil;
    id disconnectedObserver = nil;
    NSMutableDictionary<NSValue *, GCController *> * controllers = [NSMutableDictionary new];
};
std::map<FSMFIJoystickDeviceManager *, std::shared_ptr<MFILifetime>> mfiLifetimes;
// When GameController received the input it is reporting for joyStickID.
// Handlers run on the main queue, before GameController takes the next input.
FSTimestamp gameControllerTime(const std::unordered_map<const void *, unsigned int> & controllers, idNumber joyStickID)
{
    FSTimestamp time;
    if (@available(macOS 11, iOS 14, tvOS 14, *))
    {
        for (const auto & entry : controllers)
        {
            if (entry.second != joyStickID) continue;
            // The key is the controller, retained while it is connected.
            GCExtendedGamepad * gamepad = ((__bridge GCController *)entry.first).extendedGamepad;
            if (gamepad && gamepad.lastEventTimestamp > 0)
            {
                time.nanoseconds = static_cast<int64_t>(gamepad.lastEventTimestamp * 1e9);
                time.source = FSTimestampOSEvent;
                time.domain = FSClockAppleGameController;
            }
            break;
        }
    }
    return time;
}
template<class F> void withMFIOwner(std::weak_ptr<MFILifetime> weak, F operation) {
    auto run = [weak, operation]() {
        auto state = weak.lock();
        if (state && state->owner) operation(state->owner);
    };
    if ([NSThread isMainThread]) run();
    else dispatch_async(dispatch_get_main_queue(), ^{ run(); });
}
void clearMFIHandlers(GCController * controller) {
    GCExtendedGamepad * gamepad = controller.extendedGamepad;
    if (!gamepad) return;
    gamepad.valueChangedHandler = nil;
    for (GCControllerButtonInput * button : {gamepad.buttonA, gamepad.buttonB,
        gamepad.buttonX, gamepad.buttonY, gamepad.leftShoulder, gamepad.rightShoulder,
        gamepad.leftTrigger, gamepad.rightTrigger, gamepad.dpad.up, gamepad.dpad.down,
        gamepad.dpad.left, gamepad.dpad.right}) button.valueChangedHandler = nil;
    gamepad.leftThumbstick.xAxis.valueChangedHandler = nil;
    gamepad.leftThumbstick.yAxis.valueChangedHandler = nil;
    gamepad.rightThumbstick.xAxis.valueChangedHandler = nil;
    gamepad.rightThumbstick.yAxis.valueChangedHandler = nil;
    if (@available(macOS 10.14.1, iOS 12.1, tvOS 12.1, *)) {
        gamepad.leftThumbstickButton.valueChangedHandler = nil;
        gamepad.rightThumbstickButton.valueChangedHandler = nil;
    }
    if (@available(macOS 10.15, iOS 13, tvOS 13, *)) {
        gamepad.buttonMenu.valueChangedHandler = nil;
        gamepad.buttonOptions.valueChangedHandler = nil;
    }
    if (@available(macOS 11, iOS 14, tvOS 14, *)) {
        gamepad.buttonHome.valueChangedHandler = nil;
        // Give the Home button back to the system.
        gamepad.buttonHome.preferredSystemGestureState = GCSystemGestureStateEnabled;
    }
}
}

#if TARGET_OS_OSX
#include "USB/platform/MacOSX/FSMacUtil.h"
#import "USB/platform/MacOSX/GCController+hidServices.h"
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDLib.h>
#include <IOKit/IOKitLib.h>
typedef struct CF_BRIDGED_TYPE(id) __IOHIDServiceClient * IOHIDServiceClientRef;
extern "C" CFTypeRef _Nullable IOHIDServiceClientCopyProperty(IOHIDServiceClientRef service, CFStringRef key);

// Altered: see FSMacUtil.h. Always deferred to the main queue so it never re-enters
// an IOKit callback; managers destroyed before it runs are skipped via the lifetime map.
void requestGameControllerReconcile()
{
    dispatch_async(dispatch_get_main_queue(), ^{
        std::vector<std::weak_ptr<MFILifetime>> states;
        for (const auto & entry : mfiLifetimes) states.push_back(entry.second);
        for (const auto & weak : states)
        {
            auto state = weak.lock();
            if (!state || !state->owner) continue;
            freestickDiag("MFI reconcile: re-checking GameController controllers after HID ownership update");
            state->owner->update();
        }
    });
}
#endif
const int valueMultiplier = 10000000;
FSMFIJoystickDeviceManager::FSMFIJoystickDeviceManager()
{

    // MFI controller

    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][A_BUTTON_MFI_EID] = ButtonA;
    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][B_BUTTON_MFI_EID] = ButtonB;
    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][X_BUTTON_MFI_EID] = ButtonX;
    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][Y_BUTTON_MFI_EID] = ButtonY;

    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][LEFT_SHOULDER_BUTTON_MFI_EID] = LeftShoulder;//L1 sholder button
    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][RIGHT_SHOULDER_BUTTON_MFI_EID] = RightShoulder;//R2 sholder button

    _usageMapToInputRangeEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][LTRIGGER_MFI_EID].push_back(FSUSBElementInfoMap(0,1,Trigger1,FSInputChanged));//L1 trigger
    _usageMapToInputRangeEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][RTRIGGER_MFI_EID].push_back(FSUSBElementInfoMap(0,1,Trigger2,FSInputChanged));//R1 trigger

    _usageMapToInputRangeEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][LTRIGGER_MFI_EID].push_back(FSUSBElementInfoMap(0,valueMultiplier,Trigger1,FSInputChanged));//L2 trigger
    _usageMapToInputRangeEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][RTRIGGER_MFI_EID].push_back(FSUSBElementInfoMap(0,valueMultiplier,Trigger2,FSInputChanged));//R2 trigger

    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][LEFT_AXIS_BUTTON_MFI_EID] = Axis1Button;//L3 left thumb down
    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][RIGHT_AXIS_BUTTON_MFI_EID] = Axis2Button;//R3 right thumb down

    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][MENU_BUTTON_MFI_EID] = ButtonSelect;//back
    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][OPTIONS_BUTTON_MFI_EID] = ButtonStart;
    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][HOME_BUTTON_MFI_EID] = ButtonCenter;

    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][UP_DPAD_MFI_EID] = DPadUp;
    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][DOWN_DPAD_MFI_EID] = DPadDown;
    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][LEFT_DPAD_MFI_EID] = DPadLeft;
    _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][RIGHT_DPAD_MFI_EID] = DPadRight;

    _usageMapToInputRangeEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][LEFT_XAXIS_MFI_EID].push_back(FSUSBElementInfoMap(-1,1,XAxis,FSInputChanged));//LXaxis stick trigger
    _usageMapToInputRangeEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][LEFT_YAXIS_MFI_EID].push_back(FSUSBElementInfoMap(-1,1,YAxis,FSInputChanged));//LYaxis stick trigger
    _usageMapToInputRangeEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][LEFT_XAXIS_MFI_EID].push_back(FSUSBElementInfoMap(valueMultiplier*-1,valueMultiplier,XAxis,FSInputChanged));//LXaxis stick trigger
    _usageMapToInputRangeEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][LEFT_YAXIS_MFI_EID].push_back(FSUSBElementInfoMap(valueMultiplier*-1,valueMultiplier,YAxis,FSInputChanged));//LXaxis stick trigger

    _usageMapToInputRangeEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][RIGHT_XAXIS_MFI_EID].push_back(FSUSBElementInfoMap(-1,1,XAxis2,FSInputChanged));//RXaxis stick trigger
    _usageMapToInputRangeEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][RIGHT_YAXIS_MFI_EID].push_back(FSUSBElementInfoMap(-1,1,YAxis2,FSInputChanged));//RYaxis stick trigger
    _usageMapToInputRangeEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][RIGHT_XAXIS_MFI_EID].push_back(FSUSBElementInfoMap(valueMultiplier*-1,valueMultiplier,XAxis2,FSInputChanged));//RXaxis stick trigger
    _usageMapToInputRangeEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][RIGHT_YAXIS_MFI_EID].push_back(FSUSBElementInfoMap(valueMultiplier*-1,valueMultiplier,YAxis2,FSInputChanged));//RYaxis stick trigger

}

FSMFIJoystickDeviceManager::~FSMFIJoystickDeviceManager() {
    auto close = [this]() {
        auto found = mfiLifetimes.find(this);
        if (found == mfiLifetimes.end()) return;
        auto state = found->second;
        state->owner = nullptr; // Already queued/copied callbacks become harmless.
        if (state->connectedObserver) [[NSNotificationCenter defaultCenter] removeObserver:state->connectedObserver];
        if (state->disconnectedObserver) [[NSNotificationCenter defaultCenter] removeObserver:state->disconnectedObserver];
        for (GCController * controller in state->controllers.allValues) clearMFIHandlers(controller);
        [state->controllers removeAllObjects];
        _wordToIDControllerMap.clear();
        mfiLifetimes.erase(found);
    };
    if ([NSThread isMainThread]) close();
    else dispatch_sync(dispatch_get_main_queue(), ^{ close(); });
}

void FSMFIJoystickDeviceManager::init() {
    if (![NSThread isMainThread]) {
        EE_ERROR << "FreeStick GameController init requires main thread; initialization skipped" << std::endl;
        return;
    }
    if (mfiLifetimes.count(this)) return;
    FSUSBDeviceManager::init();
    auto state = std::make_shared<MFILifetime>();
    state->owner = this;
    mfiLifetimes.emplace(this, state);
    std::weak_ptr<MFILifetime> weak = state;
    state->connectedObserver = [[NSNotificationCenter defaultCenter]
        addObserverForName:GCControllerDidConnectNotification object:nil
        queue:[NSOperationQueue mainQueue] usingBlock:^(NSNotification * note) {
            GCController * controller = note.object;
#if TARGET_OS_OSX
            freestickDiag("GCControllerDidConnectNotification received");
            freestickDiagLogGameControllers("GC connect notification");
#endif
            withMFIOwner(weak, [controller](FSMFIJoystickDeviceManager * owner) {
                if (controller.extendedGamepad) owner->addMFIDevice(CFBridgingRetain(controller));
            });
        }];
    state->disconnectedObserver = [[NSNotificationCenter defaultCenter]
        addObserverForName:GCControllerDidDisconnectNotification object:nil
        queue:[NSOperationQueue mainQueue] usingBlock:^(NSNotification * note) {
            GCController * controller = note.object;
#if TARGET_OS_OSX
            freestickDiag("GCControllerDidDisconnectNotification received");
#endif
            withMFIOwner(weak, [controller](FSMFIJoystickDeviceManager * owner) {
                owner->removeMFIDevice((__bridge const void *)controller);
            });
        }];
#if TARGET_OS_OSX
    freestickDiag("MFI init(): initial updateConnectedControllers()");
    freestickDiagLogGameControllers("MFI init()");
#endif
    updateConnectedControllers();
}

void FSMFIJoystickDeviceManager::update() {
    if (![NSThread isMainThread]) {
        EE_ERROR << "FreeStick GameController update requires main thread; update skipped" << std::endl;
        return;
    }
    if (mfiLifetimes.count(this)) updateConnectedControllers();
}

void FSMFIJoystickDeviceManager::updateConnectedControllers() {
    NSArray<GCController *> * current = [GCController controllers];
    for (GCController * controller in current) {
        if (controller.extendedGamepad) addMFIDevice(CFBridgingRetain(controller));
    }
    std::vector<const void *> removed;
    for (const auto & entry : _wordToIDControllerMap) {
        if (![current containsObject:(__bridge GCController *)entry.first]) removed.push_back(entry.first);
    }
    for (const void * key : removed) removeMFIDevice(key);
}

void FSMFIJoystickDeviceManager::removeMFIDevice(const void * device) {
    auto state = mfiLifetimes.find(this);
    if (state != mfiLifetimes.end()) {
        NSValue * key = [NSValue valueWithPointer:device];
        GCController * controller = state->second->controllers[key];
        clearMFIHandlers(controller);
        [state->second->controllers removeObjectForKey:key];
    }
    auto found = _wordToIDControllerMap.find(device);
    if (found != _wordToIDControllerMap.end()) {
        const FSBaseDevice * joystick = getDevice(found->second);
        _wordToIDControllerMap.erase(found);
        removeDevice(const_cast<FSBaseDevice *>(joystick));
    }
}

void FSMFIJoystickDeviceManager::addMFIDevice(const void * device)
{
    // Consume the caller's retained reference even when registration is rejected.
    GCController * controller = static_cast<GCController *>(CFBridgingRelease(device));
    if (!controller || !controller.extendedGamepad) return;
    const void * controllerKey = (__bridge const void *)controller;
#if TARGET_OS_OSX
    // The legacy MFi category filter is intentionally disabled.
    if (@available(macOS 12.0, *))
    {
        //if (![controller.productCategory isEqualToString:GCProductCategoryMFi])
            //return;
    }
#endif
    if( _wordToIDControllerMap.find(device) == _wordToIDControllerMap.end())
    {
        unsigned int numberOfButtons = 5;
        unsigned int numberOfAnlogSticks =2;
        unsigned int numberOfDigitalSticks=1;
        bool  forceFeedbackSupported =false;
        device = nullptr;
        #if TARGET_OS_OSX
        if(@available(macOS 11, *))
        #elif TARGET_OS_IOS
        if(@available(iOS 14, *))
        #elif TARGET_OS_TV
        if(@available(tvOS 14, *))
        #endif
        {
          forceFeedbackSupported = [controller haptics] != nil;
        }
        uint16_t vendorID = APPLE_VENDER_ID;
        uint16_t productID = MFI_PRODUCT_ID;
        std::string pairedHIDIdentifier;
       // controller.playerIndex = static_cast<GCControllerPlayerIndex>(contorllerCount++);

#if TARGET_OS_OSX
        // Restored: original direct identity lookup and backend handoff.
        std::pair<bool,uint32_t> vpId(false,0);
        GCController * gccontroller = controller;
        if(@available(macOS 11, *))
        {
             const char * identifier = [gccontroller respondsToSelector:@selector(identifier)]
                 ? [[gccontroller identifier] UTF8String] : nullptr;
             if (identifier) vpId = getVendorAndProductFromUniqueID(identifier);
             if (identifier && vpId.first) pairedHIDIdentifier = normalizeControllerIdentifier(identifier);
        }
        else if(@available(macOS 10.9, *))
        {
             vpId = getVendroAndProductID(static_cast<void const *>(CFBridgingRetain(gccontroller)));
        }
        // Diagnostics only (FREESTICK_DIAG=1).
        {
            NSString * diagCategory = nil;
            if (@available(macOS 10.15, *)) diagCategory = controller.productCategory;
            NSString * diagIdentifier = [controller respondsToSelector:@selector(identifier)] ? [controller identifier] : nil;
            freestickDiag("MFI addMFIDevice: vendorName=%s category=%s identifier=%s mapLookup=%s",
                          freestickDiagCString(controller.vendorName),
                          freestickDiagCString(diagCategory),
                          freestickDiagCString(diagIdentifier),
                          vpId.first ? "found (GameController-owned)" : "NOT FOUND (HID-owned, or HID has not seen it yet)");
        }
        // Altered: GameController's generic HID profile (GCProductCategoryHID) is not a
        // dedicated layout; native HID owns these devices regardless of lookup order.
        if (@available(macOS 13.0, *))
        {
            if ([controller.productCategory isEqualToString:GCProductCategoryHID])
            {
                if (vpId.first)
                {
                    // Altered: HID skipped it before GameController had set up its
                    // generic profile (hot plug). Forget that ownership record and
                    // let HID check the device again; it now keeps it.
                    freestickDiag("generic-HID GameController was recorded as GameController-owned; returning it to native HID");
                    if (const char * identifier = [controller respondsToSelector:@selector(identifier)]
                            ? [[controller identifier] UTF8String] : nullptr)
                        dissconnectUniqueIDControllers(identifier);
                    requestHIDReconcile();
                }
                freestickDiag("MFI addMFIDevice: REJECTED (generic HID profile; native HID owns it)");
                return;
            }
        }
        if(vpId.first)
        {
            FSUSBJoystickDeviceManager::getUsageFromIdForElement(vpId.second,vendorID,productID);
            freestickDiag("MFI addMFIDevice: matched vid=0x%04x pid=0x%04x; removing any native HID device with that VID/PID, then adding as GameController",
                          (unsigned)vendorID, (unsigned)productID);
            removeDeviceFromManagers(vendorID,productID);
        }
        else
        {
            // Altered: not rejected permanently. If HID later records this device as
            // GameController-owned it calls requestGameControllerReconcile().
            freestickDiag("MFI addMFIDevice: PENDING (not GameController-owned yet); ignored until HID records it");
            return;
        }
#endif
        // Altered: take the connection index only after platform validation succeeds,
        // so pending/rejected attempts do not consume IDs.
        unsigned int newId = getNextID();

      FSMFIJoystick * mfidevice =  new FSMFIJoystick(static_cast<const void * >(CFBridgingRetain(controller)),
                                                                newId,
                                                                numberOfButtons,
                                                                numberOfAnlogSticks,
                                                                numberOfDigitalSticks,
                                                                forceFeedbackSupported,
                                                                vendorID,
                                                                productID);
        mfidevice->createEngine(static_cast<const void * >(CFBridgingRetain(controller)));
        mfidevice->setPairedHIDIdentifier(pairedHIDIdentifier);
        _wordToIDControllerMap[controllerKey] = newId;
        FSUSBDeviceManager::addDevice(mfidevice);
        connectControlesToController(static_cast<const void * >(CFBridgingRetain(controller)),newId);

    }

}


void FSMFIJoystickDeviceManager::updateJoystickButtons(idNumber joyStickID,idNumber elementID, bool pressed,float value)
{
    //TODO create new templated USBJoystick to support FSUSBNormlizedJoyStickInputElement
    FSMFIJoystick * contorller = nullptr;
    if(deviceMap.find(joyStickID) != deviceMap.end())
    {
         contorller = static_cast<FSMFIJoystick *>(deviceMap[joyStickID]);
    }
    if(contorller)
    {
        contorller->setElementValue(elementID,value*valueMultiplier);
    }
    if (!contorller) return; // A queued event may outlive disconnection.
    FSEventAction buttonEvent = FSEventAction::FSInputRest;
    if(pressed)
    {
          auto element = contorller->findInputElement(elementID);
          if(element && element->getOldValue() == 0)
          {
             buttonEvent =  FSEventAction::FSInputPressed;
          }
          else
          {
             buttonEvent =  FSEventAction::FSInputChanged;
          }
    }

    auto map = _usageMapToInputEvent[createVPId(APPLE_VENDER_ID,MFI_PRODUCT_ID)][elementID];
    setSourceTimestamp(gameControllerTime(_wordToIDControllerMap,joyStickID));
    inputOnDeviceChangedWithNormilzedValues(FreeStickEventType::FS_BUTTON_EVENT
                                            ,buttonEvent
                                            ,map
                                            ,joyStickID
                                            ,elementID,
                                            value,
                                           value );
    setSourceTimestamp(FSTimestamp());

}

void FSMFIJoystickDeviceManager::updateJoystickAnalog(idNumber joyStickID,idNumber elementID,float value)
{
    FSMFIJoystick * contorller = nullptr;
    if(deviceMap.find(joyStickID) != deviceMap.end())
    {
         contorller = static_cast<FSMFIJoystick *>(deviceMap[joyStickID]);
    }
    if(contorller)
    {
        contorller->setElementValue(elementID,value*valueMultiplier);
    }
    if (!contorller) return;
    bool forceAnalog = elementID == LTRIGGER_MFI_EID || elementID == RTRIGGER_MFI_EID;
    //TODO get old value form elemement
    auto map = lookUpDeviceInputFromUSBID(APPLE_VENDER_ID,MFI_PRODUCT_ID,elementID,forceAnalog ? 0 :-1,1,value,forceAnalog);
    setSourceTimestamp(gameControllerTime(_wordToIDControllerMap,joyStickID));
    inputOnDeviceChangedWithNormilzedValues(FreeStickEventType::FS_AXIS_EVENT
                                            ,FSEventAction::FSInputChanged
                                            ,map.getDeviceInput()
                                            ,joyStickID
                                            ,elementID
                                            ,value
                                            ,value
                                            );
    setSourceTimestamp(FSTimestamp());

}

void FSMFIJoystickDeviceManager::connectControlesToController(const void * contorllerToConnect,idNumber joyStickID )
{
    #if TARGET_OS_IPHONE
    if (@available(iOS 7.0, *) )
    #elif TARGET_OS_TV
    if (@available(tvOS 9.0, *) )
    #else
    if (@available(macOS 10.9, *))
    #endif
    {
    GCController * controller = static_cast<GCController*>(CFBridgingRelease(contorllerToConnect));
    contorllerToConnect = nullptr;
    auto lifetime = mfiLifetimes.find(this);
    if (lifetime == mfiLifetimes.end()) return;
    lifetime->second->controllers[[NSValue valueWithPointer:(__bridge const void *)controller]] = controller;
    std::weak_ptr<MFILifetime> weak = lifetime->second;
    if (@available(macOS 11, iOS 14, tvOS 14, *)) controller.handlerQueue = dispatch_get_main_queue();
        if([controller extendedGamepad])
        {
            [controller extendedGamepad].buttonA.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,A_BUTTON_MFI_EID,pressed,value); }); };
            [controller extendedGamepad].buttonB.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,B_BUTTON_MFI_EID,pressed,value); }); };
            [controller extendedGamepad].buttonX.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,X_BUTTON_MFI_EID,pressed,value); }); };

            [controller extendedGamepad].buttonY.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,Y_BUTTON_MFI_EID,pressed,value); }); };
            #if TARGET_OS_IPHONE
            if (@available(iOS 13.0, *) )
            #elif TARGET_OS_TV
            if (@available(tvOS 13.0, *) )
            #else
            if (@available(macOS 10.15, *))
            #endif
            {
                idNumber optionsID = OPTIONS_BUTTON_MFI_EID;
                idNumber menutID = MENU_BUTTON_MFI_EID;
                if([controller extendedGamepad].buttonMenu != nil && [controller extendedGamepad].buttonOptions != nil)
                {
                     //Switch to standard xbox layout
                     menutID = OPTIONS_BUTTON_MFI_EID;
                     optionsID = MENU_BUTTON_MFI_EID ;
                }
                [controller extendedGamepad].buttonMenu.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
                { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,menutID,pressed,value); }); };
                if([controller extendedGamepad].buttonOptions != nil)
                {
                    [controller extendedGamepad].buttonOptions.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
                    { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,optionsID,pressed,value); }); };
                }


            }
            #if TARGET_OS_IPHONE
            if (@available(iOS 14.0, *) )
            #elif TARGET_OS_TV
            if (@available(tvOS 14.0, *) )
            #else
            if (@available(macOS 11.0, *))
            #endif
            {
                if([controller extendedGamepad].buttonHome != nil)
                {
                    // Ask the system to pass the Home button to the app instead of
                    // handling it (it may still keep it on some systems).
                    [controller extendedGamepad].buttonHome.preferredSystemGestureState = GCSystemGestureStateDisabled;
                    [controller extendedGamepad].buttonHome.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
                    { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,HOME_BUTTON_MFI_EID,pressed,value); }); };
                }
            }
            [controller extendedGamepad].dpad.up.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,UP_DPAD_MFI_EID,pressed,value); }); };
            [controller extendedGamepad].dpad.down.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,DOWN_DPAD_MFI_EID,pressed,value); }); };
            [controller extendedGamepad].dpad.left.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,LEFT_DPAD_MFI_EID,pressed,value); }); };
            [controller extendedGamepad].dpad.right.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,RIGHT_DPAD_MFI_EID,pressed,value); }); };

            [controller extendedGamepad].leftShoulder.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,LEFT_SHOULDER_BUTTON_MFI_EID,pressed,value); }); };
            [controller extendedGamepad].rightShoulder.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,RIGHT_SHOULDER_BUTTON_MFI_EID,pressed,value); }); };

            [controller extendedGamepad].leftTrigger.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL /*pressed*/)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickAnalog(joyStickID,LTRIGGER_MFI_EID,value); }); };
            [controller extendedGamepad].rightTrigger.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL /*pressed*/)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickAnalog(joyStickID,RTRIGGER_MFI_EID,value); }); };

            [controller extendedGamepad].leftThumbstick.xAxis.valueChangedHandler = ^(GCControllerAxisInput * /*axis*/,float value)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickAnalog(joyStickID,LEFT_XAXIS_MFI_EID,value); }); };
            [controller extendedGamepad].leftThumbstick.yAxis.valueChangedHandler = ^(GCControllerAxisInput */*axis*/,float value)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickAnalog(joyStickID,LEFT_YAXIS_MFI_EID,value*-1); }); };

            [controller extendedGamepad].rightThumbstick.xAxis.valueChangedHandler = ^(GCControllerAxisInput */*axis*/,float value)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickAnalog(joyStickID,RIGHT_XAXIS_MFI_EID,value); }); };
            [controller extendedGamepad].rightThumbstick.yAxis.valueChangedHandler = ^(GCControllerAxisInput */*axis*/,float value)
            { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickAnalog(joyStickID,RIGHT_YAXIS_MFI_EID,value*-1); }); };



            //Add check for IOS
            #if TARGET_OS_IPHONE
            if (@available(iOS 12.1, *) )
            #elif TARGET_OS_TV
            if (@available(tvOS 12.1, *) )
            #else
            if (@available(macOS 10.14.1, *))
            #endif
            {
              [controller extendedGamepad].leftThumbstickButton.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
              { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,LEFT_AXIS_BUTTON_MFI_EID,pressed,value); }); };

              [controller extendedGamepad].rightThumbstickButton.valueChangedHandler = ^(GCControllerButtonInput * /*button*/,float value, BOOL pressed)
              { withMFIOwner(weak, [=](FSMFIJoystickDeviceManager * owner) { owner->updateJoystickButtons(joyStickID,RIGHT_AXIS_BUTTON_MFI_EID,pressed,value); }); };
            }

        }
        else if([controller microGamepad])
        {
            // TODO add support
        }
    }
}



FSUSBElementInfoMap FSMFIJoystickDeviceManager::lookUpDeviceInputFromUSBID( vendorIDType vendorUSBID, productIDType productUSBID , unsigned int controlID,minMaxNumber min,minMaxNumber max,int value,bool forceAnalogLookup)
{
    return FSUpdatableJoystickDeviceManager::lookUpDeviceInputFromUSBID(APPLE_VENDER_ID,MFI_PRODUCT_ID, controlID,min,max,value,forceAnalogLookup);
}

bool FSMFIJoystickDeviceManager::doesDeviceHaveDeviceInput(vendorIDType vendorUSBID, productIDType productUSBID ,FSDeviceInput inputToLookFor)
{
    return FSUpdatableJoystickDeviceManager::doesDeviceHaveDeviceInput(APPLE_VENDER_ID, MFI_PRODUCT_ID, inputToLookFor);
}

bool FSMFIJoystickDeviceManager::doesDeviceHaveDeviceInputForValue(vendorIDType vendorUSBID, productIDType productUSBID ,FSDeviceInput inputToLookFor,physicalValueNumber value )
{
   return FSUpdatableJoystickDeviceManager::doesDeviceHaveDeviceInputForValue(APPLE_VENDER_ID, MFI_PRODUCT_ID, inputToLookFor, value );
}

bool FSMFIJoystickDeviceManager::doesDeviceHaveDeviceInput(idNumber deviceID,FSDeviceInput inputToLookFor)
{
    if(inputToLookFor == FSDeviceInput::Axis1Button ||
       inputToLookFor == FSDeviceInput::Axis2Button ||
       inputToLookFor == FSDeviceInput::ButtonStart ||
       inputToLookFor == FSDeviceInput::ButtonCenter)
    {
       bool hasInput = false;
       auto device =  getDevice(deviceID);
       if(device && device->getClassType() == FSMFIJoystickType)
       {
           auto mfiDevice = static_cast<const FSMFIJoystick *>(device);

           switch(inputToLookFor)
           {
               case FSDeviceInput::Axis1Button:
                   hasInput = mfiDevice->hasL3Button();
               break;
               case FSDeviceInput::Axis2Button:
                  hasInput = mfiDevice->hasR3Button();
               break;
                case FSDeviceInput::ButtonStart:
                   hasInput = mfiDevice->hasOptionButton();
               break;
               case FSDeviceInput::ButtonCenter:
                   hasInput =  mfiDevice->hasHomeButton();
               break;
               default:
               break;
           }

       }
       return hasInput;
    }
    else
    {
       return  FSUpdatableJoystickDeviceManager::doesDeviceHaveDeviceInput(deviceID,inputToLookFor);
    }
}

