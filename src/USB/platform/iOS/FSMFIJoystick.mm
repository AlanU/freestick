#include "USB/platform/iOS/FSMFIJoystick.h"
#include <sstream>
// Altered: include complete gamepad types with current Apple SDKs.
#import <GameController/GameController.h>
#import <CoreHaptics/CHHapticEngine.h>
#import <GameController/GCDeviceHaptics.h>
#import <CoreHaptics/CoreHaptics.h>
#import <Foundation/Foundation.h>
#include <algorithm>
#if  ! __has_feature(objc_arc)
    #error This file must be compiled with ARC. Use -fobjc-arc flag (or convert project to ARC).
#endif

NSDictionary* gethapticDict(){
static NSDictionary* hapticDict = nil;
#if TARGET_OS_IPHONE
if (@available(iOS 13, *) )
#elif TARGET_OS_TV
if (@available(tvOS 14.0, *) )
#else
if (@available(macOS 10.15, *))
#endif
{
hapticDict =
@{
 CHHapticPatternKeyPattern:
       @[ // Start of array
         @{  // Start of first dictionary entry in the array
             CHHapticPatternKeyEvent: @{ // Start of first item
                     CHHapticPatternKeyEventType:CHHapticEventTypeHapticContinuous,
                     CHHapticPatternKeyTime:@0.010f,
                     CHHapticPatternKeyEventDuration:@2.0,
                     CHHapticPatternKeyEventParameters: @[
                        @{ @"ParameterID": @"HapticIntensity", @"ParameterValue":@0.9852941176470589},
                        @{ @"ParameterID": @"HapticSharpness", @"ParameterValue":@0.9852941176470589}
                     ]
                     },  // End of first item
           }, // End of first dictionary entry in the array
        ], // End of array
 };
}
return hapticDict;

}

class EngineWrapper
{
public:
    EngineWrapper(CHHapticEngine * newEngine):engine(newEngine){}
    ~EngineWrapper(){ engine= nullptr;}
    CHHapticEngine * getEngine()
    {
        return engine;
    }
    // Altered: the handles' engines, when the controller has one actuator in
    // each (the left one is the strong, low-frequency motor), and the players
    // of the vibration running, so it can be stopped.
    CHHapticEngine * strongEngine = nil;
    CHHapticEngine * weakEngine = nil;
    id<CHHapticPatternPlayer> players[2] = {nil, nil};
    void stopPlayers()
    {
        for (auto & player : players)
        {
            [player stopAtTime:0 error:nil];
            player = nil;
        }
    }
private:

    CHHapticEngine * engine;
};

namespace
{
    // Altered: CoreHaptics plays a continuous event for at most 30 seconds.
    const unsigned int longestHapticMilliseconds = 30000;

    API_AVAILABLE(macos(10.15), ios(13.0), tvos(14.0))
    id<CHHapticPatternPlayer> playContinuous(CHHapticEngine * engine, float intensity, unsigned int milliseconds)
    {
        if (engine == nil || intensity <= 0.0f)
            return nil;
        NSError * error = nil;
        if (![engine startAndReturnError:&error])
            return nil;
        CHHapticEventParameter * strength =
            [[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticIntensity
                                                          value:intensity];
        CHHapticEvent * event = [[CHHapticEvent alloc] initWithEventType:CHHapticEventTypeHapticContinuous
                                                              parameters:@[strength]
                                                            relativeTime:0
                                                                duration:milliseconds / 1000.0];
        CHHapticPattern * pattern = [[CHHapticPattern alloc] initWithEvents:@[event] parameters:@[] error:&error];
        if (pattern == nil)
            return nil;
        id<CHHapticPatternPlayer> player = [engine createPlayerWithPattern:pattern error:&error];
        if (player == nil || ![player startAtTime:CHHapticTimeImmediate error:&error])
            return nil;
        return player;
    }
}


using namespace freestick;

FSMFIJoystick::FSMFIJoystick()
{

}

FSMFIJoystick::~FSMFIJoystick()
{
    if(hapticEngineWrapper)
    {
        delete hapticEngineWrapper;
    }
}

FSMFIJoystick::FSMFIJoystick(const void * controller,idNumber joyStickID,
              unsigned int numberOfButtons,
              unsigned int numberOfAnlogSticks,
              unsigned int numberOfDigitalSticks,
              bool  forceFeedBackSupported,
              vendorIDType vendorID,
              productIDType productID):
              FSUSBJoystick(joyStickID,
                            numberOfButtons,
                            numberOfAnlogSticks,
                            numberOfDigitalSticks,
                            forceFeedBackSupported,
                            vendorID,
                            productID)
{
    GCController * gccontroller = static_cast<GCController*>(CFBridgingRelease(controller));
#if TARGET_OS_IPHONE
if (@available(iOS 12.1, *) )
#elif TARGET_OS_TV
if (@available(tvOS 12.1, *) )
#else
if (@available(macOS 10.14.1, *))
#endif
{
    if([gccontroller extendedGamepad].leftThumbstickButton != nil)
    {
        addButtonElement(LEFT_AXIS_BUTTON_MFI_EID);
        _hasL3Button = true;
    }
    if([gccontroller extendedGamepad].rightThumbstickButton != nil)
    {
        addButtonElement(RIGHT_AXIS_BUTTON_MFI_EID);
        _hasR3Button = true;
    }

}
#if TARGET_OS_IPHONE
if (@available(iOS 13.0, *) )
#elif TARGET_OS_TV
if (@available(tvOS 13.0, *) )
#else
if (@available(macOS 10.15, *))
#endif
{
    if([gccontroller extendedGamepad].buttonOptions != nil)
    {
        addButtonElement(OPTIONS_BUTTON_MFI_EID);
        _hasOptionButton = true;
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
    if([gccontroller extendedGamepad].buttonHome != nil)
    {
        addButtonElement(HOME_BUTTON_MFI_EID);
        _hasHomeButton = true;
    }
}
    addMFIElements();
    controller = nullptr;
    // Altered: platform names are optional; constructing std::string(nullptr) is invalid.
    const char * vendorName = [[gccontroller vendorName] UTF8String];
    _vendorIDFriendlyName = vendorName ? vendorName : "";
    #if TARGET_OS_IPHONE
    if (@available(iOS 13.0, *) )
    #elif TARGET_OS_TV
    if (@available(tvOS 13.0, *) )
    #else
    if (@available(macOS 10.15, *))
    #endif
    {
        const char * category = [[gccontroller productCategory] UTF8String];
        _productIDFriendlyName = category ? category : "";
    }
    _friendlyName = _vendorIDFriendlyName + " "+ _productIDFriendlyName;
   // _friendlyName = [[gccontroller vendorName] UTF8String];
}

bool FSMFIJoystick::setElementValue(elementID element,float value)
{
    for (auto &itr : _inputElementMap)
    {
        if (itr.first == element)
        {
            (itr.second).setValue(value);
            return true;
        }
    }
    return false;
}

void FSMFIJoystick::addMFIElements()
{
    addButtonElement(UP_DPAD_MFI_EID);
    addButtonElement(DOWN_DPAD_MFI_EID);
    addButtonElement(LEFT_DPAD_MFI_EID);
    addButtonElement(RIGHT_DPAD_MFI_EID);

    addButtonElement(A_BUTTON_MFI_EID);
    addButtonElement(B_BUTTON_MFI_EID);
    addButtonElement(X_BUTTON_MFI_EID);
    addButtonElement(Y_BUTTON_MFI_EID);

    addButtonElement(MENU_BUTTON_MFI_EID);

    addButtonElement(LEFT_SHOULDER_BUTTON_MFI_EID);
    addButtonElement(RIGHT_SHOULDER_BUTTON_MFI_EID);

    addElement(LEFT_XAXIS_MFI_EID,-1,1,0);
    addElement(LEFT_YAXIS_MFI_EID,-1,1,0);

    addElement(RIGHT_XAXIS_MFI_EID,-1,1,0);
    addElement(RIGHT_YAXIS_MFI_EID,-1,1,0);

    addElement(LTRIGGER_MFI_EID,-1,1,0);
    addElement(RTRIGGER_MFI_EID,-1,1,0);
}

void FSMFIJoystick::addButtonElement(unsigned int buttonID)
{

   addElement(buttonID,0,1,0);
}

void FSMFIJoystick::addElement(unsigned int buttonID,minMaxNumber min,minMaxNumber max,physicalValueNumber currentValue)
{
    FSUSBJoyStickInputElement newElement (buttonID,
                                          getJoystickID() ,
                                          min,
                                          max,
                                          APPLE_VENDER_ID,
                                          MFI_PRODUCT_ID,
                                          nullptr,
                                          currentValue,
                                          ++_totalButtonNumber);
    if(min == 0)
    {
        newElement.setValue(0); //since all buttons are pressure sensitive they need to be initlized to zero for manager to fire events correctly
    }
    this->addInputElement(newElement);

}

void FSMFIJoystick::createEngine(const void * contollerToCreateEngine){
    // Altered: consume the caller's retained argument on every path.
    GCController * controller = static_cast<GCController*>(CFBridgingRelease(contollerToCreateEngine));
    #if TARGET_OS_IPHONE
    if (@available(iOS 13, *) )
    #elif TARGET_OS_TV
    if (@available(tvOS 14.0, *) )
    #else
    if (@available(macOS 11.0, *))
    #endif
    {
        if(hapticEngineWrapper == nullptr && getForceFeedbackSupport())
        {
            CHHapticEngine * engine = [controller.haptics createEngineWithLocality:GCHapticsLocalityDefault];
            hapticEngineWrapper = new EngineWrapper(engine);
            // Altered: one engine per handle sets the two motors separately.
            NSSet<GCHapticsLocality> * localities = controller.haptics.supportedLocalities;
            if ([localities containsObject:GCHapticsLocalityLeftHandle] &&
                [localities containsObject:GCHapticsLocalityRightHandle])
            {
                hapticEngineWrapper->strongEngine = [controller.haptics createEngineWithLocality:GCHapticsLocalityLeftHandle];
                hapticEngineWrapper->weakEngine = [controller.haptics createEngineWithLocality:GCHapticsLocalityRightHandle];
                if (hapticEngineWrapper->strongEngine == nil || hapticEngineWrapper->weakEngine == nil)
                {
                    hapticEngineWrapper->strongEngine = nil;
                    hapticEngineWrapper->weakEngine = nil;
                }
            }
        }
    }
}

void FSMFIJoystick::vibrate() const
{
    if(hapticEngineWrapper)
    {
        CHHapticEngine * engine = hapticEngineWrapper->getEngine();
        [engine startAndReturnError:nil];
        NSError * error = nil;
        CHHapticPattern* pattern = [[CHHapticPattern alloc] initWithDictionary:gethapticDict() error:&error];
        if(error)
            return;
        error = nil;
        id<CHHapticPatternPlayer> hapticPlayer = [engine createPlayerWithPattern:pattern error:&error];
        if(error)
           return;
        // Altered: replace a vibration still running, and keep the player so it can be stopped.
        hapticEngineWrapper->stopPlayers();
        [hapticPlayer startAtTime:0.0f error:&error];
        hapticEngineWrapper->players[0] = hapticPlayer;
    }
}

// Altered: stops the vibration running.
void FSMFIJoystick::stopVibrate() const
{
    if(hapticEngineWrapper)
    {
        hapticEngineWrapper->stopPlayers();
    }
}

// Altered: motor strengths and a duration through CoreHaptics.
unsigned int FSMFIJoystick::getVibrationSupport() const
{
    if(hapticEngineWrapper == nullptr)
    {
        return FSVibrationNone;
    }
    const unsigned int separate = hapticEngineWrapper->strongEngine != nil ? FSVibrationSeparateMotors : FSVibrationNone;
    return FSVibrationStrength | FSVibrationDuration | FSVibrationStop | separate;
}

bool FSMFIJoystick::vibrateMotors(float weakMotor, float strongMotor, unsigned int durationMilliseconds) const
{
    if(hapticEngineWrapper == nullptr || durationMilliseconds == 0)
    {
        return false;
    }
#if TARGET_OS_IPHONE
    if (@available(iOS 13, *) )
#elif TARGET_OS_TV
    if (@available(tvOS 14.0, *) )
#else
    if (@available(macOS 11.0, *))
#endif
    {
        const float weak = std::min(1.0f, std::max(0.0f, weakMotor));
        const float strong = std::min(1.0f, std::max(0.0f, strongMotor));
        const unsigned int milliseconds = std::min(durationMilliseconds, longestHapticMilliseconds);
        hapticEngineWrapper->stopPlayers();
        if (weak == 0.0f && strong == 0.0f)
        {
            return true;
        }
        if (hapticEngineWrapper->strongEngine != nil)
        {
            hapticEngineWrapper->players[0] = playContinuous(hapticEngineWrapper->strongEngine, strong, milliseconds);
            hapticEngineWrapper->players[1] = playContinuous(hapticEngineWrapper->weakEngine, weak, milliseconds);
        }
        else
        {
            hapticEngineWrapper->players[0] =
                playContinuous(hapticEngineWrapper->getEngine(), std::max(weak, strong), milliseconds);
        }
        return hapticEngineWrapper->players[0] != nil || hapticEngineWrapper->players[1] != nil;
    }
    return false;
}






