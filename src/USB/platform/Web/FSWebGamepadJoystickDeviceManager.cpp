/**************************************************************************
   Created by Alan Uthoff on 12/13/2026
   Copyright (C) 2026.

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
#include "USB/platform/Web/FSWebGamepadJoystickDeviceManager.h"
#include "USB/platform/Web/FSWebHIDJoystickDeviceManager.h"
#include "USB/common/FSUSBJoyStickInputElement.h"
#include "../src/3rdParty/EELog/src/EELog.h"
#include <cmath>
#include <ctime>
#include <emscripten.h>

using namespace freestick;

namespace
{
    FSWebGamepadJoystickDeviceManager * activeManager = nullptr;

    // The browser's standard gamepad layout (W3C Gamepad, "standard"
    // mapping): buttons 0-16, then axes 0-3.
    const FSDeviceInput standardButtons[] = {
        ButtonA, ButtonB, ButtonX, ButtonY,
        LeftShoulder, RightShoulder, Trigger1, Trigger2,
        ButtonSelect, ButtonStart, Axis1Button, Axis2Button,
        DPadUp, DPadDown, DPadLeft, DPadRight,
        ButtonCenter,
    };
    const int standardButtonCount = sizeof(standardButtons) / sizeof(standardButtons[0]);
    const FSDeviceInput standardAxes[] = { XAxis, YAxis, XAxis2, YAxis2 };
    const int standardAxisCount = sizeof(standardAxes) / sizeof(standardAxes[0]);

    physicalValueNumber scaled(float value)
    {
        if (!std::isfinite(value))
            return 0;
        if (value > 1.0f)
            value = 1.0f;
        if (value < -1.0f)
            value = -1.0f;
        return static_cast<physicalValueNumber>(
            std::lround(value * FSWebGamepadJoystickDeviceManager::valueScale));
    }
}

FSWebGamepadJoystickDeviceManager::FSWebGamepadJoystickDeviceManager()
{
}

FSWebGamepadJoystickDeviceManager::~FSWebGamepadJoystickDeviceManager()
{
    if (activeManager == this)
        activeManager = nullptr;
}

void FSWebGamepadJoystickDeviceManager::init()
{
    FSUpdatableJoystickDeviceManager::init();
    activeManager = this;
    // The browser may have reported controllers to an earlier manager.
    EM_ASM({
        if (Module['freestickGamepad']) Module['freestickGamepad']['announceAll']();
    });
}

void FSWebGamepadJoystickDeviceManager::update()
{
    // The Gamepad API has no input events: poll the browser. The glue
    // reports through the entry points below.
    EM_ASM({
        if (Module['freestickGamepad']) Module['freestickGamepad']['poll']();
    });
    pair();
    reconcile();
}

FSWebGamepadJoystickDeviceManager * FSWebGamepadJoystickDeviceManager::active()
{
    return activeManager;
}

uint8_t * FSWebGamepadJoystickDeviceManager::buffer(int size)
{
    if (size <= 0)
        return nullptr;
    if (_buffer.size() < static_cast<size_t>(size))
        _buffer.resize(static_cast<size_t>(size));
    return _buffer.data();
}

FSDeviceInput FSWebGamepadJoystickDeviceManager::standardInput(idNumber elementID)
{
    if (elementID >= StandardButton && elementID < StandardButton + standardButtonCount)
        return standardButtons[elementID - StandardButton];
    if (elementID >= StandardAxis && elementID < StandardAxis + standardAxisCount)
        return standardAxes[elementID - StandardAxis];
    return LastInput;
}

FSUSBElementInfoMap FSWebGamepadJoystickDeviceManager::lookUpDeviceInputFromUSBID(
    vendorIDType vendorUSBID, productIDType productUSBID, idNumber controlID, minMaxNumber min,
    minMaxNumber max, physicalValueNumber value, bool forceAnalogLookup)
{
    const FSDeviceInput input = standardInput(controlID);
    if (input == LastInput)
    {
        // Not part of the standard layout: FreeStick's unknown button or axis.
        return FSUSBDeviceManager::lookUpDeviceInputFromUSBID(vendorUSBID, productUSBID, controlID, min,
                                                              max, value, forceAnalogLookup);
    }
    if (FS_isAxis(input) || FS_isTrigger(input))
        return FSUSBElementInfoMap(min, max, input, FSInputChanged);
    return FSUSBElementInfoMap(min, max, input, value != 0 ? FSInputPressed : FSInputRest);
}

bool FSWebGamepadJoystickDeviceManager::doesDeviceHaveDeviceInput(idNumber deviceID, FSDeviceInput inputToLookFor)
{
    const FSUSBJoystick * joystick = getUSBJoystickDevice(deviceID);
    const FSWebGamepadJoystick * pad = dynamic_cast<const FSWebGamepadJoystick *>(joystick);
    if (!pad || !pad->usesStandardMapping())
        return false;
    for (int index = 0; index < standardButtonCount; ++index)
        if (standardButtons[index] == inputToLookFor)
            return pad->findInputElement(StandardButton + index) != nullptr;
    for (int index = 0; index < standardAxisCount; ++index)
        if (standardAxes[index] == inputToLookFor)
            return pad->findInputElement(StandardAxis + index) != nullptr;
    return false;
}

void FSWebGamepadJoystickDeviceManager::gamepadConnected(int handle, bool identified, vendorIDType vendorID,
                                                         productIDType productID, const char * name,
                                                         bool standardMapping, int buttonCount,
                                                         int axisCount, bool forceFeedback, bool xinput)
{
    if (_pads.find(handle) != _pads.end())
        return;
    Pad pad;
    pad.xinput = xinput;
    pad.identified = identified;
    pad.vendorID = identified ? vendorID : 0;
    pad.productID = identified ? productID : 0;
    pad.name = name ? name : "";
    pad.standardMapping = standardMapping;
    pad.buttonCount = buttonCount < 0 ? 0 : buttonCount;
    pad.axisCount = axisCount < 0 ? 0 : axisCount;
    pad.forceFeedback = forceFeedback;
    pad.deviceID = 0;
    pad.listing = FSWebGamepadJoystick::NotListedThroughHID;
    pad.seen = false;
    _pads[handle] = pad;
    EE_DEBUG << "Browser gamepad added: " << pad.name << (standardMapping ? " (standard mapping)" : "")
             << std::endl;
    reconcile();
}

void FSWebGamepadJoystickDeviceManager::gamepadDisconnected(int handle)
{
    std::map<int, Pad>::iterator found = _pads.find(handle);
    if (found == _pads.end())
        return;
    if (found->second.rumbleHID != 0 && _hid)
        _hid->setRumbleGamepad(found->second.rumbleHID, 0);
    unlist(found->second);
    _pads.erase(found);
    reconcile();
}

void FSWebGamepadJoystickDeviceManager::list(int handle, Pad & pad)
{
    pad.deviceID = getNextID();
    FSWebGamepadJoystick * joystick =
        new FSWebGamepadJoystick(pad.deviceID, handle, pad.identified, pad.vendorID, pad.productID, pad.name,
                                 pad.standardMapping, static_cast<unsigned int>(pad.buttonCount),
                                 static_cast<unsigned int>(pad.axisCount), pad.forceFeedback);
    joystick->setHIDListing(pad.listing);
    joystick->setRumbleUnconfirmed(pad.forceFeedback && pad.xinput);
    applyPairedIDs(pad, joystick);
    applyReplacedView(pad, joystick);
    const idNumber buttonBase = pad.standardMapping ? StandardButton : OtherButton;
    const idNumber axisBase = pad.standardMapping ? StandardAxis : OtherAxis;
    for (int index = 0; index < pad.buttonCount; ++index)
    {
        const idNumber id = buttonBase + static_cast<idNumber>(index);
        const bool analogTrigger = FS_isTrigger(standardInput(id));
        const minMaxNumber low = analogTrigger ? -valueScale : 0;
        const minMaxNumber high = analogTrigger ? valueScale : 1;
        FSUSBJoyStickInputElement element(id, pad.deviceID, low, high, pad.vendorID, pad.productID, *this, 0,
                                          index);
        joystick->addInputElement(element);
    }
    for (int index = 0; index < pad.axisCount; ++index)
    {
        const idNumber id = axisBase + static_cast<idNumber>(index);
        FSUSBJoyStickInputElement element(id, pad.deviceID, -valueScale, valueScale, pad.vendorID,
                                          pad.productID, *this, 0, pad.buttonCount + index);
        joystick->addInputElement(element);
    }
    // Calibrate again from the next values, as a newly connected controller.
    pad.seen = false;
    addDevice(joystick);
    if (pad.lastValues.size() == static_cast<size_t>(pad.buttonCount * 2 + pad.axisCount))
        apply(pad, pad.lastValues.data(), pad.buttonCount, pad.axisCount);
}

void FSWebGamepadJoystickDeviceManager::unlist(Pad & pad)
{
    if (pad.deviceID == 0)
        return;
    const idNumber deviceID = pad.deviceID;
    pad.deviceID = 0;
    removeDevice(const_cast<FSBaseDevice *>(getDevice(deviceID)));
}

void FSWebGamepadJoystickDeviceManager::pair()
{
    // Runs on every poll: no allocation.
    if (!_hid)
        return;
    const double now = emscripten_get_now();
    for (auto & entry : _pads)
    {
        Pad & pad = entry.second;
        // Wait out the window: either copy may report the press first.
        if (pad.buttonChange == 0 || now - pad.buttonChange < pairWindow)
            continue;
        const int hid = _hid->buttonsChangedNear(pad.buttonChange, pairWindow);
        pad.buttonChange = 0;
        if (hid < 0)
            continue; // several WebHID controllers changed: no evidence
        // No WebHID controller changed: this gamepad is none of them.
        pad.misses = hid == 0 ? pad.misses + 1 : 0;
        if (pad.misses >= pairMatches && pad.pairing == 0 && !pad.distinct)
        {
            EE_DEBUG << "Browser gamepad is not an open WebHID controller: " << pad.name << std::endl;
            pad.distinct = true;
            pad.distinctOpened = _hid->openedCount();
        }
        // A name pairing: the first change confirms or undoes it.
        if (pad.namedHID != 0 && pad.pairedHID == 0)
        {
            if (hid == pad.namedHID)
            {
                EE_DEBUG << "Browser gamepad pairing by name confirmed: " << pad.name << std::endl;
                pad.pairedHID = hid;
                pad.mismatches = 0;
            }
            else
            {
                EE_DEBUG << "Browser gamepad pairing by name undone: " << pad.name << std::endl;
                pad.refusedHID = pad.namedHID;
            }
            pad.namedHID = 0;
        }
        if (hid != 0 && hid == pad.candidate)
            ++pad.matches;
        else
        {
            pad.candidate = hid;
            pad.matches = hid != 0 ? 1 : 0;
        }
        if (pad.pairedHID != 0)
        {
            if (hid == pad.pairedHID)
                pad.mismatches = 0;
            else if (++pad.mismatches >= pairMatches)
            {
                EE_DEBUG << "Browser gamepad unpaired: " << pad.name << std::endl;
                pad.refusedHID = pad.pairedHID; // not paired again by name
                pad.pairedHID = 0;
                pad.mismatches = 0;
            }
        }
        if (pad.pairedHID == 0 && pad.candidate != 0 && pad.matches >= pairMatches)
        {
            EE_DEBUG << "Browser gamepad paired with a WebHID controller: " << pad.name << std::endl;
            pad.pairedHID = pad.candidate;
            pad.mismatches = 0;
            pad.distinct = false;
        }
    }
}

int FSWebGamepadJoystickDeviceManager::onlyHIDWithIDs(const Pad & pad) const
{
    unsigned int sameIDs = 0;
    for (const auto & other : _pads)
        if (other.second.identified && other.second.vendorID == pad.vendorID &&
            other.second.productID == pad.productID)
            ++sameIDs;
    if (sameIDs != 1)
        return 0;
    int only = 0;
    for (int hid = _hid->nextHandle(0); hid != 0; hid = _hid->nextHandle(hid))
    {
        if (!_hid->hasIDs(hid, pad.vendorID, pad.productID))
            continue;
        if (only != 0)
            return 0;
        only = hid;
    }
    return only;
}

int FSWebGamepadJoystickDeviceManager::onlyHIDNamed(int handle, const Pad & pad) const
{
    for (const auto & other : _pads)
        if (other.first != handle && !other.second.identified && other.second.name == pad.name)
            return 0;
    int only = 0;
    for (int hid = _hid->nextHandle(0); hid != 0; hid = _hid->nextHandle(hid))
    {
        if (!_hid->hasName(hid, pad.name))
            continue;
        if (only != 0)
            return 0;
        only = hid;
    }
    if (only == 0 || only == pad.refusedHID)
        return 0;
    for (const auto & other : _pads)
        if (other.first != handle && (other.second.pairedHID == only || other.second.idHID == only))
            return 0;
    return only;
}

bool FSWebGamepadJoystickDeviceManager::unclaimedHID(int handle, const Pad & pad) const
{
    for (int hid = _hid->nextHandle(0); hid != 0; hid = _hid->nextHandle(hid))
    {
        if (pad.identified && !_hid->hasIDs(hid, pad.vendorID, pad.productID))
            continue;
        bool claimed = false;
        for (const auto & other : _pads)
            if (other.first != handle && other.second.pairing == hid)
                claimed = true;
        if (!claimed)
            return true;
    }
    return false;
}

void FSWebGamepadJoystickDeviceManager::linkRumble(int handle, Pad & pad)
{
    const int wanted = pad.forceFeedback ? pad.pairing : 0;
    if (wanted == pad.rumbleHID)
        return;
    if (pad.rumbleHID != 0)
        _hid->setRumbleGamepad(pad.rumbleHID, 0);
    if (wanted != 0)
        _hid->setRumbleGamepad(wanted, handle);
    pad.rumbleHID = wanted;
}

void FSWebGamepadJoystickDeviceManager::describeAgain(idNumber deviceID)
{
    // Listeners read a controller's description when it connects: a
    // disconnect and a connect with the same ID, while the controller stays,
    // make them read it again.
    FSBaseEvent gone(FS_JOYSTICK_DISCONNECT_EVENT, FSInputChanged, static_cast<unsigned int>(std::time(0)), deviceID);
    updateEvent(gone);
    FSBaseEvent back(FS_JOYSTICK_CONNECTED_EVENT, FSInputChanged, static_cast<unsigned int>(std::time(0)), deviceID);
    updateEvent(back);
}

void FSWebGamepadJoystickDeviceManager::reconcile()
{
    // Runs on every poll: no allocation. A few controllers at most, so the
    // pairwise loops are cheap.
    if (!_hid)
    {
        for (auto & entry : _pads)
            if (entry.second.deviceID == 0)
                list(entry.first, entry.second);
        return;
    }
    // Which WebHID controller each gamepad is, when known. Pairings end
    // when their WebHID controller closes.
    for (auto & entry : _pads)
    {
        Pad & pad = entry.second;
        if (pad.pairedHID != 0 && !_hid->isOpen(pad.pairedHID))
        {
            pad.pairedHID = 0;
            pad.candidate = 0;
            pad.matches = 0;
            pad.mismatches = 0;
        }
        if (pad.refusedHID != 0 && !_hid->isOpen(pad.refusedHID))
            pad.refusedHID = 0;
        // Another WebHID controller opened: changes counted before say
        // nothing about it, so the misses and the decision start again.
        if (pad.distinctOpened != _hid->openedCount())
        {
            pad.distinct = false;
            pad.misses = 0;
            pad.distinctOpened = _hid->openedCount();
        }
        pad.idHID = pad.identified && pad.pairedHID == 0 ? onlyHIDWithIDs(pad) : 0;
    }
    for (auto & entry : _pads)
    {
        Pad & pad = entry.second;
        pad.namedHID = !pad.identified && pad.pairedHID == 0 ? onlyHIDNamed(entry.first, pad) : 0;
        pad.pairing = pad.pairedHID != 0 ? pad.pairedHID : pad.idHID != 0 ? pad.idHID : pad.namedHID;
    }
    for (auto & entry : _pads)
    {
        Pad & pad = entry.second;
        linkRumble(entry.first, pad);
        if (pad.pairing != 0 && _hid->isMapped(pad.pairing))
        {
            unlist(pad);
            continue;
        }
        if (pad.pairing == 0 && pad.identified)
        {
            // Only a WebHID controller FreeStick maps replaces the gamepad;
            // an unmapped one leaves it usable through the browser's mapping.
            const unsigned int hidMapped = _hid->countDevices(pad.vendorID, pad.productID, true);
            unsigned int sameIDs = 0;
            for (const auto & other : _pads)
                if (other.second.identified && other.second.vendorID == pad.vendorID &&
                    other.second.productID == pad.productID)
                    ++sameIDs;
            if (hidMapped > 0 && hidMapped >= sameIDs)
            {
                unlist(pad);
                continue;
            }
        }
        FSWebGamepadJoystick::HIDListing listing = FSWebGamepadJoystick::NotListedThroughHID;
        if (pad.pairing != 0)
        {
            if (replacedHID(pad) == 0) // otherwise its WebHID copy is hidden
                listing = FSWebGamepadJoystick::ListedThroughHID;
        }
        else if (!pad.distinct && unclaimedHID(entry.first, pad))
            listing = FSWebGamepadJoystick::MayBeListedThroughHID;
        if (pad.deviceID == 0)
        {
            pad.listing = listing;
            list(entry.first, pad);
        }
        else
        {
            FSWebGamepadJoystick * joystick = dynamic_cast<FSWebGamepadJoystick *>(
                const_cast<FSUSBJoystick *>(getUSBJoystickDevice(pad.deviceID)));
            bool changed = applyPairedIDs(pad, joystick);
            changed = applyReplacedView(pad, joystick) || changed;
            if (pad.listing != listing)
            {
                pad.listing = listing;
                if (joystick)
                    joystick->setHIDListing(listing);
                changed = true;
            }
            if (changed)
                describeAgain(pad.deviceID);
        }
    }
    // Windows' XInput HID view of a paired controller is hidden: the
    // gamepad is the full controller. Listed again when the pairing ends.
    for (int hid = _hid->nextHandle(0); hid != 0; hid = _hid->nextHandle(hid))
    {
        if (!_hid->hasXInputLayout(hid))
            continue;
        bool replaced = false;
        for (const auto & entry : _pads)
            replaced = replaced || replacedHID(entry.second) == hid;
        _hid->setHidden(hid, replaced);
    }
}

bool FSWebGamepadJoystickDeviceManager::applyPairedIDs(const Pad & pad, FSWebGamepadJoystick * joystick) const
{
    // A gamepad without IDs, confirmed paired (by presses, or by name and a
    // press): the WebHID controller's IDs. Pad.identified, used for pairing
    // and listing, is unchanged.
    if (!joystick || pad.identified)
        return false;
    vendorIDType vendorID = 0;
    productIDType productID = 0;
    if (_hid && pad.pairedHID != 0 && _hid->getIDs(pad.pairedHID, vendorID, productID))
        return joystick->setPairedIDs(vendorID, productID);
    return joystick->clearPairedIDs();
}

bool FSWebGamepadJoystickDeviceManager::applyReplacedView(Pad & pad, FSWebGamepadJoystick * joystick)
{
    // Runs before the view is hidden (reconcile), so its listed device ID is
    // still known: a gamepad described now can take over its values.
    const int view = replacedHID(pad);
    if (view != pad.replacedView)
    {
        pad.replacedView = view;
        pad.replacedViewID = view != 0 ? _hid->listedDeviceID(view) : 0;
    }
    return joystick && joystick->setReplacedHIDView(view != 0 ? _hid : nullptr, view, pad.replacedViewID);
}

int FSWebGamepadJoystickDeviceManager::replacedHID(const Pad & pad) const
{
    // Pairings by presses or IDs only: a name pairing waits for a press.
    if (pad.pairedHID == 0 && pad.idHID == 0)
        return 0;
    // A mapped HID view is the full controller (see pair()): not hidden.
    return _hid->hasXInputLayout(pad.pairing) && !_hid->isMapped(pad.pairing) ? pad.pairing : 0;
}

void FSWebGamepadJoystickDeviceManager::gamepadState(int handle, const float * values, int buttonCount, int axisCount,
                                                     double timestamp)
{
    std::map<int, Pad>::iterator found = _pads.find(handle);
    if (found == _pads.end() || !values)
        return;
    Pad & pad = found->second;
    // A button press or release, for pairing (pair()).
    if (pad.buttonChange == 0 &&
        pad.lastValues.size() == static_cast<size_t>(buttonCount * 2 + axisCount))
    {
        for (int index = 0; index < buttonCount; ++index)
        {
            // Standard triggers and Home are not pairing evidence (see pair()).
            if (pad.standardMapping && (index == 6 || index == 7 || index == 16))
                continue;
            if (values[index * 2 + 1] != pad.lastValues[static_cast<size_t>(index * 2 + 1)])
            {
                pad.buttonChange = emscripten_get_now();
                break;
            }
        }
    }
    // Keep the latest values, so a controller listed later starts from them.
    const size_t count = static_cast<size_t>(buttonCount * 2 + axisCount);
    if (pad.lastValues.size() != count)
        pad.lastValues.resize(count);
    for (size_t index = 0; index < count; ++index)
        pad.lastValues[index] = values[index];
    if (pad.deviceID != 0)
    {
        // When the browser last updated the gamepad's state.
        setSourceTimestamp(browserTimestamp(timestamp, FSTimestampPolledSample));
        apply(pad, values, buttonCount, axisCount);
        setSourceTimestamp(FSTimestamp());
    }
}

void FSWebGamepadJoystickDeviceManager::apply(Pad & pad, const float * values, int buttonCount, int axisCount)
{
    const FSUSBJoystick * joystick = getUSBJoystickDevice(pad.deviceID);
    if (!joystick)
        return;
    const idNumber buttonBase = pad.standardMapping ? StandardButton : OtherButton;
    const idNumber axisBase = pad.standardMapping ? StandardAxis : OtherAxis;
    const bool first = !pad.seen;
    pad.seen = true;
    const int buttons = buttonCount < pad.buttonCount ? buttonCount : pad.buttonCount;
    const int axes = axisCount < pad.axisCount ? axisCount : pad.axisCount;
    for (int index = 0; index < buttons + axes; ++index)
    {
        const bool isButton = index < buttons;
        const idNumber id = isButton ? buttonBase + static_cast<idNumber>(index)
                                     : axisBase + static_cast<idNumber>(index - buttons);
        FSUSBJoyStickInputElement * element =
            const_cast<FSUSBJoyStickInputElement *>(joystick->findInputElement(id));
        if (!element)
            continue;
        physicalValueNumber current;
        if (!isButton)
            current = scaled(values[buttons * 2 + (index - buttons)]);
        else if (FS_isTrigger(standardInput(id)))
            current = scaled(values[index * 2]);
        else
            current = values[index * 2 + 1] != 0.0f ? 1 : 0; // the browser's pressed state
        if (first)
        {
            // As WebHID: the first values are the resting state. Calibrate
            // and store them quietly; report a button already pressed.
            element->recalibrate(current, element->getMinValue(), element->getMaxValue());
            const bool pressedButton = element->getMinValue() == 0 && element->getMaxValue() == 1 && current != 0;
            if (!pressedButton)
            {
                element->setValue(current);
                continue;
            }
        }
        if (element->getValue() != current)
            FSUSBJoystickDeviceManager::updateEvents(pad.deviceID, element, current);
    }
}

// C entry points for the browser glue (freestick_gamepad.js). They return -1
// when no manager is active.
extern "C"
{
    EMSCRIPTEN_KEEPALIVE uint8_t * freestick_gamepad_buffer(int size)
    {
        FSWebGamepadJoystickDeviceManager * manager = FSWebGamepadJoystickDeviceManager::active();
        return manager ? manager->buffer(size) : nullptr;
    }

    EMSCRIPTEN_KEEPALIVE int freestick_gamepad_connected(int handle, int identified, int vendorID, int productID,
                                                         const char * name, int standardMapping,
                                                         int buttonCount, int axisCount, int forceFeedback,
                                                         int xinput)
    {
        FSWebGamepadJoystickDeviceManager * manager = FSWebGamepadJoystickDeviceManager::active();
        if (!manager)
            return -1;
        manager->gamepadConnected(handle, identified != 0, static_cast<vendorIDType>(vendorID),
                                  static_cast<productIDType>(productID), name, standardMapping != 0,
                                  buttonCount, axisCount, forceFeedback != 0, xinput != 0);
        return 0;
    }

    EMSCRIPTEN_KEEPALIVE int freestick_gamepad_disconnected(int handle)
    {
        FSWebGamepadJoystickDeviceManager * manager = FSWebGamepadJoystickDeviceManager::active();
        if (!manager)
            return -1;
        manager->gamepadDisconnected(handle);
        return 0;
    }

    EMSCRIPTEN_KEEPALIVE int freestick_gamepad_state(int handle, const float * values, int buttonCount, int axisCount,
                                                     double timestamp)
    {
        FSWebGamepadJoystickDeviceManager * manager = FSWebGamepadJoystickDeviceManager::active();
        if (!manager)
            return -1;
        manager->gamepadState(handle, values, buttonCount, axisCount, timestamp);
        return 0;
    }
}
