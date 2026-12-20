/**************************************************************************
   Created by Alan Uthoff on 10/8/2013
   Copyright (C) 2015.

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
*/
#pragma once
#include "Interfaces/IFSDeviceIDCreator.h"
#include "Interfaces/IFSDeviceManager.h"
#include "USB/common/FSExtensionRegistry.h"
#include "USB/common/FSUpdatableJoystickDeviceManager.h"
#include "common/FSTypes.h"
#include <memory>
#include <functional>

typedef freestick::FSUpdatableJoystickDeviceManager managerType;
typedef std::unique_ptr<managerType> unique_ptr_of_managers;

namespace freestick {

    class FSMultJoystickDeviceManger : public IFSDeviceIDCreator, public IFSDeviceManager
    {
    public:
        FSMultJoystickDeviceManger();
        virtual ~FSMultJoystickDeviceManger() override;
        virtual void update() override;
        void init( ) override;
        elementID getNextID() override;
        const FSUSBJoystick * getUSBJoystickDevice(idNumber deviceID){return static_cast<const FSUSBJoystick *>(getDevice(deviceID));}
        const FSBaseDevice * getDevice(idNumber deviceID) override;
        void ListenForAllJoysticksForEventTypes(unsigned int eventFlags,IFSJoystickListener & listener) override;
        void UnListenForAllJoysticksForEventTypes(unsigned int eventFlags,IFSJoystickListener & listener) override;

        //add or replace mapping
         void addMapping(vendorIDType vendorUSBID,productIDType productUSBID, idNumber controlUSBID,FSDeviceInput deviceInput) override;
         void addMapping(idNumber deviceID, idNumber controlID,FSDeviceInput deviceInput);
         void addMapping(vendorIDType vendorUSBID,productIDType productUSBID, idNumber controlUSBID, minMaxNumber min, minMaxNumber max, FSDeviceInput deviceInput, FSEventAction action) override;
         void removeMappings(vendorIDType vendorUSBID,productIDType productUSBID) override;

         // IFSDeviceManager: each call goes to the backend that has the
         // device, or to every backend.
         void getDeviceIDs(std::vector<idNumber> & deviceIDs) override;
         bool getDeviceCapabilities(idNumber deviceID, FSDeviceCapabilities & capabilities) override;
         bool getElementCapabilities(idNumber deviceID, std::vector<FSElementCapabilities> & elements) override;
         void addRawInputListener(IFSRawInputListener & listener) override;
         void removeRawInputListener(IFSRawInputListener & listener) override;
         FSMappingSource getMappingSource(vendorIDType vendorUSBID, productIDType productUSBID) override;
         void addMappingProvider(IFSMappingProvider & provider) override;
         void removeMappingProvider(IFSMappingProvider & provider) override;
         void setFallbackMappings(unsigned int fallbacks) override;
         size_t loadCommunityMappings(const char * text, size_t length) override;
         bool vibrateControllerMotors(idNumber deviceID, float weakMotor, float strongMotor, unsigned int durationMilliseconds) override;
         bool addExtension(IFSExtension & extension) override {return _extensions.add(extension, *this);}
         void removeExtension(IFSExtension & extension) override {_extensions.remove(extension, *this);}
         FSUSBElementInfoMap lookUpDeviceInputFromID(idNumber deviceID, idNumber controlID, minMaxNumber min, minMaxNumber max,physicalValueNumber value);
         FSUSBElementInfoMap infoMapForInputType(vendorIDType vendorUSBID, productIDType productUSBID ,FSDeviceInput inputToLookFor );

         bool doesDeviceHaveDeviceInput(idNumber deviceID,FSDeviceInput inputToLookFor);
         bool doesElementHaveDeviceInputForValue(vendorIDType vendorUSBID, productIDType productUSBID , idNumber elementID, FSDeviceInput inputToLookFor );

         managerType * findManagerForDevice(idNumber deviceID);

         virtual void vibrateController(idNumber deviceID) override;
         virtual void stopVibratingController(idNumber deviceID) override;
    private:
         FSExtensionRegistry _extensions;
    protected:
         bool _listeningForEvents;
         std::vector<unique_ptr_of_managers> managers;
         bool DoesDeviceHaveInput(std::function<bool(unique_ptr_of_managers&)>const &func);
         FSUSBElementInfoMap lookUpDeviceInputFromUSBID( vendorIDType vendorUSBID, productIDType productUSBID , idNumber controlID,minMaxNumber min,minMaxNumber max,physicalValueNumber value);
    };

}
