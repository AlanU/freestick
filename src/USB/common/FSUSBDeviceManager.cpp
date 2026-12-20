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

#include "USB/common/FSUSBDeviceManager.h"
#include "USB/common/FSAutomaticMapping.h"
#include "baseClasses/FSBaseManager.h"
#include "USB/common/FSUSBDevice.h"
#include "USB/common/FSUSBJoystick.h"
#include "Interfaces/IFSDevice.h"
#include <algorithm>
#include <cstdint>
#include <array>
#include "Interfaces/IFSExtension.h"
#include "common/FreeStickLog.h"
using namespace freestick;
//const uint32_t VMSVenderUSBID = 1212;
//const uint32_t VMSProductUSBID = 49153;

FSUSBDeviceManager::FSUSBDeviceManager()
{
    /** \todo
    * populate map _usageMapToInputEvent
    */
    //_usageMapToInputRangeEvent[createVPId(VMSVenderUSBID,VMSProductUSBID)][589872].push_back(FSUSBElementInfoMap(0,255,XAxis,FSInputChanged));
    //_usageMapToInputRangeEvent[createVPId(VMSVenderUSBID,VMSProductUSBID)][589873].push_back(FSUSBElementInfoMap(0,255,YAxis,FSInputChanged));


    /*_usageMapToInputEvent[createVPId(VMSVenderUSBID,VMSProductUSBID)][589835] = ButtonB;
    _usageMapToInputEvent[createVPId(VMSVenderUSBID,VMSProductUSBID)][589836] = ButtonA;
    _usageMapToInputEvent[createVPId(VMSVenderUSBID,VMSProductUSBID)][589837] = ButtonY;
    _usageMapToInputEvent[createVPId(VMSVenderUSBID,VMSProductUSBID)][589838] = ButtonX;
    _usageMapToInputEvent[createVPId(VMSVenderUSBID,VMSProductUSBID)][589839] = ButtonSelect;
    */

    _usageMapToInputEvent[createVPId(PCUSBSNESVendorID,PCUSBSNESID)][589826] = ButtonB;
    _usageMapToInputEvent[createVPId(PCUSBSNESVendorID,PCUSBSNESID)][589827] = ButtonA;
    _usageMapToInputEvent[createVPId(PCUSBSNESVendorID,PCUSBSNESID)][589825] = ButtonY;
    _usageMapToInputEvent[createVPId(PCUSBSNESVendorID,PCUSBSNESID)][589828] = ButtonX;


    _usageMapToInputEvent[createVPId(PCUSBSNESVendorID,PCUSBSNESID)][589832] = RightShoulder;
    _usageMapToInputEvent[createVPId(PCUSBSNESVendorID,PCUSBSNESID)][589831] = LeftShoulder;


    _usageMapToInputEvent[createVPId(PCUSBSNESVendorID,PCUSBSNESID)][589833] = ButtonSelect;
    _usageMapToInputEvent[createVPId(PCUSBSNESVendorID,PCUSBSNESID)][589834] = ButtonStart;


    _usageMapToInputRangeEvent[createVPId(PCUSBSNESVendorID,PCUSBSNESID)][65585].push_back(FSUSBElementInfoMap(0,0,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(PCUSBSNESVendorID,PCUSBSNESID)][65585].push_back(FSUSBElementInfoMap(255,255,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(PCUSBSNESVendorID,PCUSBSNESID)][65585].push_back(FSUSBElementInfoMap(128,128,LastValueUp,FSInputRest));

    _usageMapToInputRangeEvent[createVPId(PCUSBSNESVendorID,PCUSBSNESID)][65584].push_back(FSUSBElementInfoMap(0,0,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(PCUSBSNESVendorID,PCUSBSNESID)][65584].push_back(FSUSBElementInfoMap(255,255,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(PCUSBSNESVendorID,PCUSBSNESID)][65584].push_back(FSUSBElementInfoMap(128,128,LastValueUp,FSInputRest));


    _usageMapToInputEvent[createVPId(TomeeVendorID2,TomeeNesUSBControllerID)][589825] = ButtonB;
    _usageMapToInputEvent[createVPId(TomeeVendorID2,TomeeNesUSBControllerID)][589826] = ButtonA;

    _usageMapToInputEvent[createVPId(TomeeVendorID2,TomeeNesUSBControllerID)][589834] = ButtonStart;
    _usageMapToInputEvent[createVPId(TomeeVendorID2,TomeeNesUSBControllerID)][589833] = ButtonSelect;


    _usageMapToInputRangeEvent[createVPId(TomeeVendorID2,TomeeNesUSBControllerID)][65585].push_back(FSUSBElementInfoMap(0,0,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(TomeeVendorID2,TomeeNesUSBControllerID)][65585].push_back(FSUSBElementInfoMap(255,255,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(TomeeVendorID2,TomeeNesUSBControllerID)][65585].push_back(FSUSBElementInfoMap(127,127,LastValueUp,FSInputRest));

    _usageMapToInputRangeEvent[createVPId(TomeeVendorID2,TomeeNesUSBControllerID)][65584].push_back(FSUSBElementInfoMap(0,0,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(TomeeVendorID2,TomeeNesUSBControllerID)][65584].push_back(FSUSBElementInfoMap(255,255,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(TomeeVendorID2,TomeeNesUSBControllerID)][65584].push_back(FSUSBElementInfoMap(127,127,LastValueUp,FSInputRest));



    _usageMapToInputEvent[createVPId(TomeeVendorID,TomeeNesUSBID)][589825] = ButtonB;
    _usageMapToInputEvent[createVPId(TomeeVendorID,TomeeNesUSBID)][589826] = ButtonA;

    _usageMapToInputEvent[createVPId(TomeeVendorID,TomeeNesUSBID)][589827] = ButtonSelect;
    _usageMapToInputEvent[createVPId(TomeeVendorID,TomeeNesUSBID)][589828] = ButtonStart;


    _usageMapToInputRangeEvent[createVPId(TomeeVendorID,TomeeNesUSBID)][65585].push_back(FSUSBElementInfoMap(0,0,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(TomeeVendorID,TomeeNesUSBID)][65585].push_back(FSUSBElementInfoMap(255,255,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(TomeeVendorID,TomeeNesUSBID)][65585].push_back(FSUSBElementInfoMap(127,127,LastValueUp,FSInputRest));

    _usageMapToInputRangeEvent[createVPId(TomeeVendorID,TomeeNesUSBID)][65584].push_back(FSUSBElementInfoMap(0,0,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(TomeeVendorID,TomeeNesUSBID)][65584].push_back(FSUSBElementInfoMap(255,255,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(TomeeVendorID,TomeeNesUSBID)][65584].push_back(FSUSBElementInfoMap(127,127,LastValueUp,FSInputRest));

    // SteelSeries ("Gtron") Gtron Retro Classic FC SNES Controller
    //has the same vendor id as DragonRise
    //TODO add in start and select
    _usageMapToInputEvent[createVPId(Gtron,GtronRetroSNES)][589826] = ButtonB ;
    _usageMapToInputEvent[createVPId(Gtron,GtronRetroSNES)][589827] = ButtonA ;
    _usageMapToInputEvent[createVPId(Gtron,GtronRetroSNES)][589825] = ButtonY;
    _usageMapToInputEvent[createVPId(Gtron,GtronRetroSNES)][589828] = ButtonX;

    _usageMapToInputEvent[createVPId(Gtron,GtronRetroSNES)][589830] = RightShoulder;
    _usageMapToInputEvent[createVPId(Gtron,GtronRetroSNES)][589829] = LeftShoulder;


    _usageMapToInputEvent[createVPId(Gtron,GtronRetroSNES)][589833] = ButtonSelect;
    _usageMapToInputEvent[createVPId(Gtron,GtronRetroSNES)][589834] = ButtonStart;


    _usageMapToInputRangeEvent[createVPId(Gtron,GtronRetroSNES)][65585].push_back(FSUSBElementInfoMap(0,0,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(Gtron,GtronRetroSNES)][65585].push_back(FSUSBElementInfoMap(255,255,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(Gtron,GtronRetroSNES)][65585].push_back(FSUSBElementInfoMap(127,127,LastValueUp,FSInputRest));

    _usageMapToInputRangeEvent[createVPId(Gtron,GtronRetroSNES)][65584].push_back(FSUSBElementInfoMap(0,0,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(Gtron,GtronRetroSNES)][65584].push_back(FSUSBElementInfoMap(255,255,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(Gtron,GtronRetroSNES)][65584].push_back(FSUSBElementInfoMap(127,127,LastValueUp,FSInputRest));


    //First ps2 port
    _usageMapToInputEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][589827] =  ButtonA;
    _usageMapToInputEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][589826] =  ButtonB;
    // Square sends button 4 and Triangle button 1 (checked on hardware).
    _usageMapToInputEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][589828] =  ButtonX;
    _usageMapToInputEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][589825] =  ButtonY;

    _usageMapToInputEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][589831] =  LeftShoulder;
    _usageMapToInputEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][589832] =  RightShoulder;
    _usageMapToInputEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][589829] =  LeftShoulder2;
    _usageMapToInputEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][589830] =  RightShoulder2;

    _usageMapToInputEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][589835] = Axis1Button;
    _usageMapToInputEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][589836] = Axis2Button;

    _usageMapToInputEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][589833] =  ButtonSelect;
    _usageMapToInputEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][589834] =  ButtonStart;

    _usageMapToInputRangeEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][65593].push_back(FSUSBElementInfoMap(0,0,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][65593].push_back(FSUSBElementInfoMap(1,1,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][65593].push_back(FSUSBElementInfoMap(2,2,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][65593].push_back(FSUSBElementInfoMap(3,3,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][65593].push_back(FSUSBElementInfoMap(4,4,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][65593].push_back(FSUSBElementInfoMap(5,5,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][65593].push_back(FSUSBElementInfoMap(6,6,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][65593].push_back(FSUSBElementInfoMap(7,7,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][65593].push_back(FSUSBElementInfoMap(15,15,LastValueUp,FSInputRest));

    _usageMapToInputRangeEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][65584].push_back(FSUSBElementInfoMap(0,255,XAxis,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][65585].push_back(FSUSBElementInfoMap(0,255,YAxis,FSInputChanged));

    _usageMapToInputRangeEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][65589].push_back(FSUSBElementInfoMap(0,255,XAxis2,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(HVG2VendorID,HVG2TwinPS2)][65586].push_back(FSUSBElementInfoMap(0,255,YAxis2,FSInputChanged));


    // SteelSeries ("DragonRise") 3GC controller
    // Has a very "noisy" analog axis ID 65586.

    _usageMapToInputEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][589827] = ButtonA;
    _usageMapToInputEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][589826] = ButtonB;
    _usageMapToInputEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][589828] = ButtonX;
    _usageMapToInputEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][589825] = ButtonY;

    _usageMapToInputEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][589831] = LeftShoulder;
    _usageMapToInputEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][589832] = RightShoulder;
    _usageMapToInputEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][589829] = LeftShoulder2;
    _usageMapToInputEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][589830] = RightShoulder2;

    _usageMapToInputEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][589835] = Axis1Button;
    _usageMapToInputEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][589836] = Axis2Button;

    _usageMapToInputEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][589833] = ButtonSelect;
    // No center button
    _usageMapToInputEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][589834] = ButtonStart;

    //D-pad in red LED mode. In green LED mode, D-pad mimicks left stick axes.
    _usageMapToInputRangeEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][65593].push_back(FSUSBElementInfoMap(0,0,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][65593].push_back(FSUSBElementInfoMap(1,1,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][65593].push_back(FSUSBElementInfoMap(2,2,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][65593].push_back(FSUSBElementInfoMap(3,3,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][65593].push_back(FSUSBElementInfoMap(4,4,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][65593].push_back(FSUSBElementInfoMap(5,5,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][65593].push_back(FSUSBElementInfoMap(6,6,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][65593].push_back(FSUSBElementInfoMap(7,7,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][65593].push_back(FSUSBElementInfoMap(15,15,LastValueUp,FSInputRest));

    //Left analog stick in red LED mode. In green LED mode, stick
    //mimicks digital signals & send only 0, 127, 255.
    _usageMapToInputRangeEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][65584].push_back(FSUSBElementInfoMap(0,255,XAxis,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][65585].push_back(FSUSBElementInfoMap(0,255,YAxis,FSInputChanged));

    //Right analog stick in red LED mode. In green LED mode, stick
    //mimicks 1, 2, 3, & 4 buttons (Y, B, A, & X, respectively),
    //sending their IDs at up, down, left, and right.
    _usageMapToInputRangeEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][65586].push_back(FSUSBElementInfoMap(0,255,XAxis2,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(DragonRiseID,SteelSeries3GCControllerID)][65589].push_back(FSUSBElementInfoMap(0,255,YAxis2,FSInputChanged));


    // Amazon Fire Game Controller

    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][589825] = ButtonA;
    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][589826] = ButtonB;
    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][589828] = ButtonX;
    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][589829] = ButtonY;

    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][589832] = LeftShoulder;
    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][589831] = RightShoulder;
 
    _usageMapToInputRangeEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][131269].push_back(FSUSBElementInfoMap(-1,0,Trigger1,FSInputChanged));//L2 trigger
    _usageMapToInputRangeEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][131268].push_back(FSUSBElementInfoMap(-1,0,Trigger2,FSInputChanged));//R2 trigger

    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][589838] = Axis1Button;//L3
    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][589839] = Axis2Button;//R3

    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][589835] = ButtonSelect;//Android Back Button
    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][589837] = ButtonCenter;//GameCircle
    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][786979] = ButtonHome;//HomeButton
    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][589836] = ButtonStart;//Android Menu Button

    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][786612] = Button19;//Rewind button
    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][786637] = Button20;//Play Pause button
    _usageMapToInputEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][786611] = Button21;//Fast Forward button

    _usageMapToInputRangeEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][65593].push_back(FSUSBElementInfoMap(1,1,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][65593].push_back(FSUSBElementInfoMap(2,2,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][65593].push_back(FSUSBElementInfoMap(3,3,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][65593].push_back(FSUSBElementInfoMap(4,4,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][65593].push_back(FSUSBElementInfoMap(5,5,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][65593].push_back(FSUSBElementInfoMap(6,6,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][65593].push_back(FSUSBElementInfoMap(7,7,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][65593].push_back(FSUSBElementInfoMap(8,8,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(AmazonVendorID,AmazonFireGameControllerID)][65593].push_back(FSUSBElementInfoMap(0,0,LastValueUp,FSInputRest));

    // TODO: New mapping system for Fire TV controller anolog stick and trigger min and max of -1 to 0 is a lie.
    //_usageMapToInputRangeEvent[createId(AmazonVendorID,AmazonFireGameControllerID)][65584].push_back(FSUSBElementInfoMap(-1,0,XAxis,FSInputChanged));
    //_usageMapToInputRangeEvent[createId(AmazonVendorID,AmazonFireGameControllerID)][65585].push_back(FSUSBElementInfoMap(-1,0,YAxis,FSInputChanged));

    //_usageMapToInputRangeEvent[createId(AmazonVendorID,AmazonFireGameControllerID)][65586].push_back(FSUSBElementInfoMap(-1,0,XAxis2,FSInputChanged));
    //_usageMapToInputRangeEvent[createId(AmazonVendorID,AmazonFireGameControllerID)][65589].push_back(FSUSBElementInfoMap(-1,0,YAxis2,FSInputChanged));


    // Game Elements Recoil controller

    _usageMapToInputEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][589827] = ButtonA;
    _usageMapToInputEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][589826] = ButtonB;
    _usageMapToInputEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][589828] = ButtonX;
    _usageMapToInputEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][589825] = ButtonY;

    _usageMapToInputEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][589829] = LeftShoulder;
    _usageMapToInputEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][589830] = RightShoulder;
    _usageMapToInputEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][589831] = LeftShoulder2;
    _usageMapToInputEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][589832] = RightShoulder2;

    _usageMapToInputEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][589835] = Axis1Button;
    _usageMapToInputEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][589836] = Axis2Button;

    _usageMapToInputEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][589833] = ButtonSelect;
    // No center button
    _usageMapToInputEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][589834] = ButtonStart;

    _usageMapToInputRangeEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][65593].push_back(FSUSBElementInfoMap(0,0,LastValueUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][65593].push_back(FSUSBElementInfoMap(1,1,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][65593].push_back(FSUSBElementInfoMap(2,2,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][65593].push_back(FSUSBElementInfoMap(3,3,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][65593].push_back(FSUSBElementInfoMap(4,4,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][65593].push_back(FSUSBElementInfoMap(5,5,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][65593].push_back(FSUSBElementInfoMap(6,6,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][65593].push_back(FSUSBElementInfoMap(7,7,DPadLeft,FSInputPressed));
    //_usageMapToInputRangeEvent[createId(GameElementsVendorID,GameElementsRecoilID)][65593].push_back(FSUSBElementInfoMap(15,15,LastValueUp,FSInputRest));

    _usageMapToInputRangeEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][65584].push_back(FSUSBElementInfoMap(0,255,XAxis,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][65585].push_back(FSUSBElementInfoMap(0,255,YAxis,FSInputChanged));

    _usageMapToInputRangeEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][65586].push_back(FSUSBElementInfoMap(0,255,YAxis2,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(GameElementsVendorID,GameElementsRecoilID)][65589].push_back(FSUSBElementInfoMap(0,255,XAxis2,FSInputChanged));


    // SteelSeries Free controller

    _usageMapToInputEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][589825] = ButtonA;
    _usageMapToInputEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][589826] = ButtonB;
    _usageMapToInputEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][589828] = ButtonX;
    _usageMapToInputEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][589829] = ButtonY;

    _usageMapToInputEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][589831] = LeftShoulder;
    _usageMapToInputEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][589832] = RightShoulder;

    _usageMapToInputEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][589837] = ButtonSelect;//Labeled as "a"
    // No center button
    _usageMapToInputEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][589836] = ButtonStart;//Labeled as "b"

    _usageMapToInputRangeEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][65593].push_back(FSUSBElementInfoMap(0,0,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][65593].push_back(FSUSBElementInfoMap(1,1,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][65593].push_back(FSUSBElementInfoMap(2,2,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][65593].push_back(FSUSBElementInfoMap(3,3,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][65593].push_back(FSUSBElementInfoMap(5,5,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][65593].push_back(FSUSBElementInfoMap(4,4,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][65593].push_back(FSUSBElementInfoMap(6,6,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][65593].push_back(FSUSBElementInfoMap(7,7,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][65593].push_back(FSUSBElementInfoMap(15,15,LastValueUp,FSInputRest));

    _usageMapToInputRangeEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][65584].push_back(FSUSBElementInfoMap(-128,127,XAxis,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][65585].push_back(FSUSBElementInfoMap(-128,127,YAxis,FSInputChanged));

    _usageMapToInputRangeEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][65586].push_back(FSUSBElementInfoMap(-128,127,XAxis2,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(SteelSeriesVendorID,SteelSeriesFreeControllerID)][65589].push_back(FSUSBElementInfoMap(-128,127,YAxis2,FSInputChanged));


    // DualShock 3 Controller using macOS HIDIcookies

    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][21] = ButtonA;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][20] = ButtonB;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][19] = ButtonY;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][22] = ButtonX;

    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][17] = LeftShoulder;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][18] = RightShoulder;

    _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation3ControllerID)][39].push_back(FSUSBElementInfoMap(0,255,Trigger1,FSInputChanged));//L2 trigger
    _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation3ControllerID)][40].push_back(FSUSBElementInfoMap(0,255,Trigger2,FSInputChanged));//R2 trigger

    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][10] = ButtonStart;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][23] = ButtonCenter;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][7] = ButtonSelect;

    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][8] = Axis1Button;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][9] = Axis2Button;

    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][11] = DPadUp;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][12] = DPadRight;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][13] = DPadDown;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][14] = DPadLeft;

    _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation3ControllerID)][27].push_back(FSUSBElementInfoMap(0,255,YAxis,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation3ControllerID)][26].push_back(FSUSBElementInfoMap(0,255,XAxis,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation3ControllerID)][28].push_back(FSUSBElementInfoMap(0,255,XAxis2,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation3ControllerID)][29].push_back(FSUSBElementInfoMap(0,255,YAxis2,FSInputChanged));

    // DualShock 3 Controller

    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589839] = ButtonA;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589838] = ButtonB;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589837] = ButtonY;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589840] = ButtonX;

    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589835] = LeftShoulder;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589836] = RightShoulder;

    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589834] = LeftShoulder2;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589833] = RightShoulder2;
   // _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589834].push_back(FSUSBElementInfoMap(0,255,Trigger1,FSInputChanged));//L2 trigger
    //_usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589833].push_back(FSUSBElementInfoMap(0,255,Trigger2,FSInputChanged));//R2 trigger

    _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589834].push_back(FSUSBElementInfoMap(0,255,Trigger1,FSInputChanged));//L2 trigger
    _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589833].push_back(FSUSBElementInfoMap(0,255,Trigger2,FSInputChanged));//R2 trigger


    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589828] = ButtonStart;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589841] = ButtonCenter;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589825] = ButtonSelect;

    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589826] = Axis1Button;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589827] = Axis2Button;

    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589829] = DPadUp;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589830] = DPadRight;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589831] = DPadDown;
    _usageMapToInputEvent[createVPId(SonyVendorID,Playstation3ControllerID)][589832] = DPadLeft;

    _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation3ControllerID)][65589].push_back(FSUSBElementInfoMap(0,255,YAxis2,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation3ControllerID)][65586].push_back(FSUSBElementInfoMap(0,255,XAxis2,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation3ControllerID)][65584].push_back(FSUSBElementInfoMap(0,255,XAxis,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation3ControllerID)][65585].push_back(FSUSBElementInfoMap(0,255,YAxis,FSInputChanged));

    // DualShock 4 Controller

    std::array<uint32_t,2> sonyProductIds{Playstation4ControllerIDV1,Playstation4ControllerIDV2};

    for ( auto Playstation4ControllerID : sonyProductIds)
    {
        _usageMapToInputEvent[createVPId(SonyVendorID,Playstation4ControllerID)][589826] = ButtonA;
        _usageMapToInputEvent[createVPId(SonyVendorID,Playstation4ControllerID)][589827] = ButtonB;
        _usageMapToInputEvent[createVPId(SonyVendorID,Playstation4ControllerID)][589828] = ButtonY;
        _usageMapToInputEvent[createVPId(SonyVendorID,Playstation4ControllerID)][589825] = ButtonX;

        _usageMapToInputEvent[createVPId(SonyVendorID,Playstation4ControllerID)][589829] = LeftShoulder;
        _usageMapToInputEvent[createVPId(SonyVendorID,Playstation4ControllerID)][589830] = RightShoulder;
        _usageMapToInputEvent[createVPId(SonyVendorID,Playstation4ControllerID)][589831] = LeftShoulder2;
        _usageMapToInputEvent[createVPId(SonyVendorID,Playstation4ControllerID)][589832] = RightShoulder2;

        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65587].push_back(FSUSBElementInfoMap(0,255,Trigger1,FSInputChanged));//L2 trigger
        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65588].push_back(FSUSBElementInfoMap(0,255,Trigger2,FSInputChanged));//R2 trigger

        _usageMapToInputEvent[createVPId(SonyVendorID,Playstation4ControllerID)][589835] = Axis1Button;
        _usageMapToInputEvent[createVPId(SonyVendorID,Playstation4ControllerID)][589836] = Axis2Button;

        _usageMapToInputEvent[createVPId(SonyVendorID,Playstation4ControllerID)][589833] = ButtonSelect;
        _usageMapToInputEvent[createVPId(SonyVendorID,Playstation4ControllerID)][589837] = ButtonCenter;
        _usageMapToInputEvent[createVPId(SonyVendorID,Playstation4ControllerID)][589838] = ButtonCenter;//button under touch pad

        _usageMapToInputEvent[createVPId(SonyVendorID,Playstation4ControllerID)][589834] = ButtonStart;

        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65593].push_back(FSUSBElementInfoMap(0,0,DPadUp,FSInputPressed));
        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65593].push_back(FSUSBElementInfoMap(1,1,DPadUp,FSInputPressed));
        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65593].push_back(FSUSBElementInfoMap(2,2,DPadRight,FSInputPressed));
        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65593].push_back(FSUSBElementInfoMap(3,3,DPadDown,FSInputPressed));
        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65593].push_back(FSUSBElementInfoMap(4,4,DPadDown,FSInputPressed));
        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65593].push_back(FSUSBElementInfoMap(5,5,DPadDown,FSInputPressed));
        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65593].push_back(FSUSBElementInfoMap(6,6,DPadLeft,FSInputPressed));
        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65593].push_back(FSUSBElementInfoMap(7,7,DPadLeft,FSInputPressed));
        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65593].push_back(FSUSBElementInfoMap(8,8,LastValueUp,FSInputRest));

        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65584].push_back(FSUSBElementInfoMap(0,255,XAxis,FSInputChanged));//LXaxis stick
        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65585].push_back(FSUSBElementInfoMap(0,255,YAxis,FSInputChanged));//LYaxis stick
        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65589].push_back(FSUSBElementInfoMap(0,255,YAxis2,FSInputChanged));//RXaxis stick
        _usageMapToInputRangeEvent[createVPId(SonyVendorID,Playstation4ControllerID)][65586].push_back(FSUSBElementInfoMap(0,255,XAxis2,FSInputChanged));//RYaxis stick
    }

    // DualSense (PS5) Controller, USB; recorded from the controller's HID reports (2026-12-14).
    // Diagonals: up-left and up-right are DPadUp, down-left and down-right DPadDown.
    {
        const deviceID dualSense = createVPId(SonyVendorID,Playstation5Controller);
        _usageMapToInputEvent[dualSense][589825] = ButtonX;//Square
        _usageMapToInputEvent[dualSense][589826] = ButtonA;//Cross
        _usageMapToInputEvent[dualSense][589827] = ButtonB;//Circle
        _usageMapToInputEvent[dualSense][589828] = ButtonY;//Triangle
        _usageMapToInputEvent[dualSense][589829] = LeftShoulder;//L1
        _usageMapToInputEvent[dualSense][589830] = RightShoulder;//R1
        _usageMapToInputEvent[dualSense][589831] = LeftShoulder2;//L2 button
        _usageMapToInputEvent[dualSense][589832] = RightShoulder2;//R2 button
        _usageMapToInputEvent[dualSense][589833] = ButtonSelect;//Create
        _usageMapToInputEvent[dualSense][589834] = ButtonStart;//Options
        _usageMapToInputEvent[dualSense][589835] = Axis1Button;//L3
        _usageMapToInputEvent[dualSense][589836] = Axis2Button;//R3
        _usageMapToInputEvent[dualSense][589837] = ButtonCenter;//PS
        _usageMapToInputEvent[dualSense][589838] = ButtonHome;//touch pad button

        _usageMapToInputRangeEvent[dualSense][65587].push_back(FSUSBElementInfoMap(0,255,Trigger1,FSInputChanged));//L2 trigger
        _usageMapToInputRangeEvent[dualSense][65588].push_back(FSUSBElementInfoMap(0,255,Trigger2,FSInputChanged));//R2 trigger

        _usageMapToInputRangeEvent[dualSense][65593].push_back(FSUSBElementInfoMap(0,0,DPadUp,FSInputPressed));
        _usageMapToInputRangeEvent[dualSense][65593].push_back(FSUSBElementInfoMap(1,1,DPadUp,FSInputPressed));
        _usageMapToInputRangeEvent[dualSense][65593].push_back(FSUSBElementInfoMap(2,2,DPadRight,FSInputPressed));
        _usageMapToInputRangeEvent[dualSense][65593].push_back(FSUSBElementInfoMap(3,3,DPadDown,FSInputPressed));
        _usageMapToInputRangeEvent[dualSense][65593].push_back(FSUSBElementInfoMap(4,4,DPadDown,FSInputPressed));
        _usageMapToInputRangeEvent[dualSense][65593].push_back(FSUSBElementInfoMap(5,5,DPadDown,FSInputPressed));
        _usageMapToInputRangeEvent[dualSense][65593].push_back(FSUSBElementInfoMap(6,6,DPadLeft,FSInputPressed));
        _usageMapToInputRangeEvent[dualSense][65593].push_back(FSUSBElementInfoMap(7,7,DPadUp,FSInputPressed));
        _usageMapToInputRangeEvent[dualSense][65593].push_back(FSUSBElementInfoMap(8,8,LastValueUp,FSInputRest));

        _usageMapToInputRangeEvent[dualSense][65584].push_back(FSUSBElementInfoMap(0,255,XAxis,FSInputChanged));//left stick X
        _usageMapToInputRangeEvent[dualSense][65585].push_back(FSUSBElementInfoMap(0,255,YAxis,FSInputChanged));//left stick Y
        _usageMapToInputRangeEvent[dualSense][65586].push_back(FSUSBElementInfoMap(0,255,XAxis2,FSInputChanged));//right stick X
        _usageMapToInputRangeEvent[dualSense][65589].push_back(FSUSBElementInfoMap(0,255,YAxis2,FSInputChanged));//right stick Y
    }

    // Xbox Wireless Controller (Xbox Series), Bluetooth: the controller's own HID reports, as macOS
    // and browsers outside Windows show them; recorded 2026-12-16. Buttons 3, 6, 9 and 10 are unused.
    // Hat 1-8 clockwise from up, 0 at rest; diagonals: up-left and up-right are DPadUp, down-left and
    // down-right DPadDown.
    {
        const deviceID xboxSeries = createVPId(MicrosoftVendorID,MicrosoftXboxSeriesBluetoothControllerID);
        _usageMapToInputEvent[xboxSeries][589825] = ButtonA;
        _usageMapToInputEvent[xboxSeries][589826] = ButtonB;
        _usageMapToInputEvent[xboxSeries][589828] = ButtonX;
        _usageMapToInputEvent[xboxSeries][589829] = ButtonY;
        _usageMapToInputEvent[xboxSeries][589831] = LeftShoulder;//LB
        _usageMapToInputEvent[xboxSeries][589832] = RightShoulder;//RB
        _usageMapToInputEvent[xboxSeries][589835] = ButtonSelect;//View
        _usageMapToInputEvent[xboxSeries][589836] = ButtonStart;//Menu
        _usageMapToInputEvent[xboxSeries][589837] = ButtonCenter;//Xbox
        _usageMapToInputEvent[xboxSeries][589838] = Axis1Button;//LS
        _usageMapToInputEvent[xboxSeries][589839] = Axis2Button;//RS
        _usageMapToInputEvent[xboxSeries][786610] = ButtonMisc1;//Share (Consumer page, Record)

        _usageMapToInputRangeEvent[xboxSeries][131269].push_back(FSUSBElementInfoMap(0,1023,Trigger1,FSInputChanged));//LT (Brake)
        _usageMapToInputRangeEvent[xboxSeries][131268].push_back(FSUSBElementInfoMap(0,1023,Trigger2,FSInputChanged));//RT (Accelerator)

        _usageMapToInputRangeEvent[xboxSeries][65593].push_back(FSUSBElementInfoMap(1,1,DPadUp,FSInputPressed));
        _usageMapToInputRangeEvent[xboxSeries][65593].push_back(FSUSBElementInfoMap(2,2,DPadUp,FSInputPressed));
        _usageMapToInputRangeEvent[xboxSeries][65593].push_back(FSUSBElementInfoMap(3,3,DPadRight,FSInputPressed));
        _usageMapToInputRangeEvent[xboxSeries][65593].push_back(FSUSBElementInfoMap(4,4,DPadDown,FSInputPressed));
        _usageMapToInputRangeEvent[xboxSeries][65593].push_back(FSUSBElementInfoMap(5,5,DPadDown,FSInputPressed));
        _usageMapToInputRangeEvent[xboxSeries][65593].push_back(FSUSBElementInfoMap(6,6,DPadDown,FSInputPressed));
        _usageMapToInputRangeEvent[xboxSeries][65593].push_back(FSUSBElementInfoMap(7,7,DPadLeft,FSInputPressed));
        _usageMapToInputRangeEvent[xboxSeries][65593].push_back(FSUSBElementInfoMap(8,8,DPadUp,FSInputPressed));
        _usageMapToInputRangeEvent[xboxSeries][65593].push_back(FSUSBElementInfoMap(0,0,LastValueUp,FSInputRest));

        _usageMapToInputRangeEvent[xboxSeries][65584].push_back(FSUSBElementInfoMap(0,65535,XAxis,FSInputChanged));//left stick X
        _usageMapToInputRangeEvent[xboxSeries][65585].push_back(FSUSBElementInfoMap(0,65535,YAxis,FSInputChanged));//left stick Y
        _usageMapToInputRangeEvent[xboxSeries][65586].push_back(FSUSBElementInfoMap(0,65535,XAxis2,FSInputChanged));//right stick X (Z)
        _usageMapToInputRangeEvent[xboxSeries][65589].push_back(FSUSBElementInfoMap(0,65535,YAxis2,FSInputChanged));//right stick Y (Rz)
    }
    //Logitech F710

    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][589826] = ButtonA;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][589827] = ButtonB;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][589825] = ButtonX;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][589828] = ButtonY;

    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][589829]= LeftShoulder;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][589830] = RightShoulder;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][589831] = LeftShoulder2;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][589832] = RightShoulder2;

    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][589835] = Axis1Button;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][589836] = Axis2Button;

    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][589833] = ButtonSelect;
    // No center button not accessible
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][589834] = ButtonStart;

    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][65593].push_back(FSUSBElementInfoMap(0,0,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][65593].push_back(FSUSBElementInfoMap(1,1,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][65593].push_back(FSUSBElementInfoMap(2,2,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][65593].push_back(FSUSBElementInfoMap(3,3,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][65593].push_back(FSUSBElementInfoMap(4,4,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][65593].push_back(FSUSBElementInfoMap(5,5,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][65593].push_back(FSUSBElementInfoMap(6,6,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][65593].push_back(FSUSBElementInfoMap(7,7,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][65593].push_back(FSUSBElementInfoMap(8,8,LastValueUp,FSInputRest));

    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][65584].push_back(FSUSBElementInfoMap(0,255,XAxis,FSInputChanged));//LXaxis stick
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][65585].push_back(FSUSBElementInfoMap(0,255,YAxis,FSInputChanged));//LYaxis stick

    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][65589].push_back(FSUSBElementInfoMap(0,255,YAxis2,FSInputChanged));//RXaxis stick
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF710)][65586].push_back(FSUSBElementInfoMap(0,255,XAxis2,FSInputChanged));//RYaxis stick


    // Logitech Dual Action

    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechDualActionID)][589826] = ButtonA;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechDualActionID)][589827] = ButtonB;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechDualActionID)][589825] = ButtonX;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechDualActionID)][589828] = ButtonY;

    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechDualActionID)][589829]= LeftShoulder;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechDualActionID)][589830] = RightShoulder;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechDualActionID)][589831] = LeftShoulder2;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechDualActionID)][589832] = RightShoulder2;

    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechDualActionID)][589835] = Axis1Button;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechDualActionID)][589836] = Axis2Button;

    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechDualActionID)][589833] = ButtonSelect;
    // No center button
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechDualActionID)][589834] = ButtonStart;

    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechDualActionID)][65593].push_back(FSUSBElementInfoMap(0,0,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechDualActionID)][65593].push_back(FSUSBElementInfoMap(1,1,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechDualActionID)][65593].push_back(FSUSBElementInfoMap(2,2,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechDualActionID)][65593].push_back(FSUSBElementInfoMap(3,3,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechDualActionID)][65593].push_back(FSUSBElementInfoMap(4,4,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechDualActionID)][65593].push_back(FSUSBElementInfoMap(5,5,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechDualActionID)][65593].push_back(FSUSBElementInfoMap(6,6,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechDualActionID)][65593].push_back(FSUSBElementInfoMap(7,7,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechDualActionID)][65593].push_back(FSUSBElementInfoMap(8,8,LastValueUp,FSInputRest));

    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechDualActionID)][65584].push_back(FSUSBElementInfoMap(0,255,XAxis,FSInputChanged));//LXaxis stick
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechDualActionID)][65585].push_back(FSUSBElementInfoMap(0,255,YAxis,FSInputChanged));//LYaxis stick

    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechDualActionID)][65589].push_back(FSUSBElementInfoMap(0,255,YAxis2,FSInputChanged));//RXaxis stick
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechDualActionID)][65586].push_back(FSUSBElementInfoMap(0,255,XAxis2,FSInputChanged));//RYaxis stick

    // Logitech Gamepad F310 in x mode

    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589825] = ButtonA;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589826] = ButtonB;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589827] = ButtonX;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589828] = ButtonY;

    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589829] = LeftShoulder;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589830] = RightShoulder;

    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][65586].push_back(FSUSBElementInfoMap(0,255,Trigger1,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][65589].push_back(FSUSBElementInfoMap(0,255,Trigger2,FSInputChanged));

    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589831] = Axis1Button;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589832] = Axis2Button;

    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589834] = ButtonSelect;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589835] = ButtonCenter;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589833] = ButtonStart;

    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589836] = DPadUp;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589839] = DPadRight;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589837] = DPadDown;
    _usageMapToInputEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][589838] = DPadLeft;

    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][65584].push_back(FSUSBElementInfoMap(-32768,32767,XAxis,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][65585].push_back(FSUSBElementInfoMap(-32768,32767,YAxis,FSInputChanged));

    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][65587].push_back(FSUSBElementInfoMap(-32768,32767,XAxis2,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(LogitechVendorID,LogitechGamepadF310)][65588].push_back(FSUSBElementInfoMap(-32768,32767,YAxis2,FSInputChanged));

    // OUYA controller

    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589825] = ButtonA;
    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589828] = ButtonB;
    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589826] = ButtonX;
    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589827] = ButtonY;

    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589829] = LeftShoulder;
    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589830] = RightShoulder;
    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589837] = LeftShoulder2;
    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589838] = RightShoulder2;

    //_usageMapToInputRangeEvent[createId(OUYAVendorID,OUYAControllerID)][65586].push_back(FSUSBElementInfoMap(-1,0,Trigger1,FSInputChanged));
   // _usageMapToInputRangeEvent[createId(OUYAVendorID,OUYAControllerID)][65589].push_back(FSUSBElementInfoMap(-1,0,Trigger2,FSInputChanged));

    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589831] = Axis1Button;
    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589832] = Axis2Button;

    // No SELECT button
    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589839] = ButtonCenter;
    // No START button
    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589831] = Axis1Button;//L3 left thumb down
    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589832] = Axis2Button;//R3 right thumb down

    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589833] = DPadUp;
    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589836] = DPadRight;
    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589834] = DPadDown;
    _usageMapToInputEvent[createVPId(OUYAVendorID,OUYAControllerID)][589835] = DPadLeft;

    //_usageMapToInputRangeEvent[createId(OUYAVendorID,OUYAControllerID)][65584].push_back(FSUSBElementInfoMap(-1,0,XAxis,FSInputChanged));
    //_usageMapToInputRangeEvent[createId(OUYAVendorID,OUYAControllerID)][65585].push_back(FSUSBElementInfoMap(-1,0,YAxis,FSInputChanged));

    //_usageMapToInputRangeEvent[createId(OUYAVendorID,OUYAControllerID)][65587].push_back(FSUSBElementInfoMap(-1,0,XAxis2,FSInputChanged));
    //_usageMapToInputRangeEvent[createId(OUYAVendorID,OUYAControllerID)][65588].push_back(FSUSBElementInfoMap(-1,0,YAxis2,FSInputChanged));

    //gives back deltas instead of values
    //_usageMapToInputRangeEvent[createId(OUYAVendorID,OUYAControllerID)][65584].push_back(FSUSBElementInfoMap(-127,127,XAxis3,FSInputChanged));
   // _usageMapToInputRangeEvent[createId(OUYAVendorID,OUYAControllerID)][65585].push_back(FSUSBElementInfoMap(-127,127,YAxis3,FSInputChanged));

    // Microsoft Xbox 360 Windows controller
    std::array<uint32_t,2> microsoftProductIds{MicrosoftXbox360WindowsControllerID,MicrosoftXboxOneWindowsControllerID};

    for ( auto xboxControllerID : microsoftProductIds)
    {
        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589825] = ButtonA;
        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589826] = ButtonB;
        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589827] = ButtonX;
        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589828] = ButtonY;

        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589829] = LeftShoulder;//L1 sholder button
        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589830] = RightShoulder;//R2 sholder button

        //xbox 360 is for 0 - 255 but xbox one is for 0 - 1023 and the xbox one driver pretends it is a xbox 360 with the 1023 value
        _usageMapToInputRangeEvent[createVPId(MicrosoftVendorID,xboxControllerID)][65586].push_back(FSUSBElementInfoMap(0,1023,Trigger1,FSInputChanged));//L2 trigger
        _usageMapToInputRangeEvent[createVPId(MicrosoftVendorID,xboxControllerID)][65589].push_back(FSUSBElementInfoMap(0,1023,Trigger2,FSInputChanged));//R2 trigger

        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589831] = Axis1Button;//L3 left thumb down
        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589832] = Axis2Button;//R3 right thumb down

        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589834] = ButtonSelect;//back
        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589835] = ButtonCenter;//Microsoft xbox button
        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589840] = ButtonCenter;//Microsoft xbox one button

        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589833] = ButtonStart;//start

        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589836] = DPadUp;
        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589837] = DPadDown;
        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589838] = DPadLeft;
        _usageMapToInputEvent[createVPId(MicrosoftVendorID,xboxControllerID)][589839] = DPadRight;

        _usageMapToInputRangeEvent[createVPId(MicrosoftVendorID,xboxControllerID)][65584].push_back(FSUSBElementInfoMap(-32768,32767,XAxis,FSInputChanged));//LXaxis stick trigger
        _usageMapToInputRangeEvent[createVPId(MicrosoftVendorID,xboxControllerID)][65585].push_back(FSUSBElementInfoMap(-32768,32767,YAxis,FSInputChanged));//LYaxis stick trigger

        _usageMapToInputRangeEvent[createVPId(MicrosoftVendorID,xboxControllerID)][65587].push_back(FSUSBElementInfoMap(-32768,32767,XAxis2,FSInputChanged));//RXaxis stick trigger
        _usageMapToInputRangeEvent[createVPId(MicrosoftVendorID,xboxControllerID)][65588].push_back(FSUSBElementInfoMap(-32768,32767,YAxis2,FSInputChanged));//RYaxis stick trigger
    }

     //Rock candy xbox360 controller

    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589825] = ButtonA;
    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589826] = ButtonB;
    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589827] = ButtonX;
    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589828] = ButtonY;

    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589829] = LeftShoulder;//L1 sholder button
    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589830] = RightShoulder;//R2 sholder button
   //xbox 360 is for 0 - 255 but xbox one is for 0 - 1023 and the xbox one driver pretends it is a xbox 360 with the 1023 value
    _usageMapToInputRangeEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][65586].push_back(FSUSBElementInfoMap(0,1023,Trigger1,FSInputChanged));//L2 trigger
    _usageMapToInputRangeEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][65589].push_back(FSUSBElementInfoMap(0,1023,Trigger2,FSInputChanged));//R2 trigger

    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589831] = Axis1Button;//L3 left thumb down
    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589832] = Axis2Button;//R3 right thumb down

    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589834] = ButtonSelect;//back
    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589835] = ButtonCenter;//Microsoft xbox button
    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589840] = ButtonCenter;//Microsoft xbox one button

    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589833] = ButtonStart;//start

    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589836] = DPadUp;
    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589837] = DPadDown;
    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589838] = DPadLeft;
    _usageMapToInputEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][589839] = DPadRight;

    _usageMapToInputRangeEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][65584].push_back(FSUSBElementInfoMap(-32768,32767,XAxis,FSInputChanged));//LXaxis stick trigger
    _usageMapToInputRangeEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][65585].push_back(FSUSBElementInfoMap(-32768,32767,YAxis,FSInputChanged));//LYaxis stick trigger

    _usageMapToInputRangeEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][65587].push_back(FSUSBElementInfoMap(-32768,32767,XAxis2,FSInputChanged));//RXaxis stick trigger
    _usageMapToInputRangeEvent[createVPId(RockCandyVendorID,RockCandyXbox360ControlllerID)][65588].push_back(FSUSBElementInfoMap(-32768,32767,YAxis2,FSInputChanged));//RYaxis stick trigger

    //Gravis GamePad Pro

    _usageMapToInputEvent[createVPId(GravisVendorID,GamePadProID)][589826] = ButtonA;
    _usageMapToInputEvent[createVPId(GravisVendorID,GamePadProID)][589827] = ButtonB ;
    _usageMapToInputEvent[createVPId(GravisVendorID,GamePadProID)][589825] = ButtonX;
    _usageMapToInputEvent[createVPId(GravisVendorID,GamePadProID)][589828] = ButtonY;

    _usageMapToInputEvent[createVPId(GravisVendorID,GamePadProID)][589829] = LeftShoulder;
    _usageMapToInputEvent[createVPId(GravisVendorID,GamePadProID)][589830] = RightShoulder;

    _usageMapToInputEvent[createVPId(GravisVendorID,GamePadProID)][589831] = LeftShoulder2;
    _usageMapToInputEvent[createVPId(GravisVendorID,GamePadProID)][589832] = RightShoulder2;

    _usageMapToInputEvent[createVPId(GravisVendorID,GamePadProID)][589833] = ButtonSelect;
    _usageMapToInputEvent[createVPId(GravisVendorID,GamePadProID)][589834] = ButtonStart;

    _usageMapToInputRangeEvent[createVPId(GravisVendorID,GamePadProID)][65585].push_back(FSUSBElementInfoMap(0,0,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(GravisVendorID,GamePadProID)][65585].push_back(FSUSBElementInfoMap(255,255,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(GravisVendorID,GamePadProID)][65585].push_back(FSUSBElementInfoMap(127,127,LastValueUp,FSInputRest));

    _usageMapToInputRangeEvent[createVPId(GravisVendorID,GamePadProID)][65584].push_back(FSUSBElementInfoMap(0,0,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(GravisVendorID,GamePadProID)][65584].push_back(FSUSBElementInfoMap(255,255,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(GravisVendorID,GamePadProID)][65584].push_back(FSUSBElementInfoMap(127,127,LastValueUp,FSInputRest));

    //ZD-V V Wired GamePad
    _usageMapToInputRangeEvent[createVPId(ZDVVendorID,VWiredGamePadID)][65593].push_back(FSUSBElementInfoMap(0,0,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(ZDVVendorID,VWiredGamePadID)][65593].push_back(FSUSBElementInfoMap(1,1,DPadUp,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(ZDVVendorID,VWiredGamePadID)][65593].push_back(FSUSBElementInfoMap(2,2,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(ZDVVendorID,VWiredGamePadID)][65593].push_back(FSUSBElementInfoMap(3,3,DPadRight,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(ZDVVendorID,VWiredGamePadID)][65593].push_back(FSUSBElementInfoMap(4,4,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(ZDVVendorID,VWiredGamePadID)][65593].push_back(FSUSBElementInfoMap(5,5,DPadDown,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(ZDVVendorID,VWiredGamePadID)][65593].push_back(FSUSBElementInfoMap(6,6,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(ZDVVendorID,VWiredGamePadID)][65593].push_back(FSUSBElementInfoMap(7,7,DPadLeft,FSInputPressed));
    _usageMapToInputRangeEvent[createVPId(ZDVVendorID,VWiredGamePadID)][65593].push_back(FSUSBElementInfoMap(15,15,LastValueUp,FSInputRest));

    _usageMapToInputEvent[createVPId(ZDVVendorID,VWiredGamePadID)][589827] =  ButtonA;
    _usageMapToInputEvent[createVPId(ZDVVendorID,VWiredGamePadID)][589826] =  ButtonB;
    _usageMapToInputEvent[createVPId(ZDVVendorID,VWiredGamePadID)][589828] =  ButtonX;
    _usageMapToInputEvent[createVPId(ZDVVendorID,VWiredGamePadID)][589825] =  ButtonY;

    _usageMapToInputEvent[createVPId(ZDVVendorID,VWiredGamePadID)][589831] =  LeftShoulder2;
    _usageMapToInputEvent[createVPId(ZDVVendorID,VWiredGamePadID)][589832] =  RightShoulder2;
    _usageMapToInputEvent[createVPId(ZDVVendorID,VWiredGamePadID)][589829] =  LeftShoulder;
    _usageMapToInputEvent[createVPId(ZDVVendorID,VWiredGamePadID)][589830] =  RightShoulder;

    _usageMapToInputEvent[createVPId(ZDVVendorID,VWiredGamePadID)][589835] = Axis1Button;
    _usageMapToInputEvent[createVPId(ZDVVendorID,VWiredGamePadID)][589836] = Axis2Button;

    _usageMapToInputEvent[createVPId(ZDVVendorID,VWiredGamePadID)][589833] =  ButtonSelect;
    _usageMapToInputEvent[createVPId(ZDVVendorID,VWiredGamePadID)][589834] =  ButtonStart;

    _usageMapToInputRangeEvent[createVPId(ZDVVendorID,VWiredGamePadID)][65584].push_back(FSUSBElementInfoMap(0,255,XAxis,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(ZDVVendorID,VWiredGamePadID)][65585].push_back(FSUSBElementInfoMap(0,255,YAxis,FSInputChanged));

    _usageMapToInputRangeEvent[createVPId(ZDVVendorID,VWiredGamePadID)][65589].push_back(FSUSBElementInfoMap(0,255,YAxis2,FSInputChanged));
    _usageMapToInputRangeEvent[createVPId(ZDVVendorID,VWiredGamePadID)][65586].push_back(FSUSBElementInfoMap(0,255,XAxis2,FSInputChanged));

}

void FSUSBDeviceManager::init( )
{
    FSBaseManager::init();
}

FSUSBDeviceManager::~FSUSBDeviceManager()
{
    _extensions.removeAll(*this);
}

void FSUSBDeviceManager::addMapping(unsigned int deviceID,unsigned int controlID,FSDeviceInput deviceInput)
{
    const FSUSBDevice * usbDeice = (const FSUSBDevice *)getDevice(deviceID);
    if(usbDeice != NULL)
    {
        vendorIDType vendorUSBID = static_cast<vendorIDType>(usbDeice->getVendorID());
        productIDType productUSBID = static_cast<productIDType>(usbDeice->getProductID());
        addMapping(vendorUSBID,productUSBID,controlID,deviceInput);
    }
}

void FSUSBDeviceManager::addMapping(unsigned int vendorUSBID,unsigned int productUSBID,unsigned int controlUSBID,FSDeviceInput deviceInput)
{
    /** \todo
     *need to put into correct map based on min max
     */
    _usageMapToInputEvent[createVPId(vendorUSBID,productUSBID)][controlUSBID] = deviceInput;
    _mappingSources[createVPId(vendorUSBID,productUSBID)] = FSMappingApplication;
    updateDevicesForMappingChange(vendorUSBID,productUSBID);
}


void FSUSBDeviceManager::addMapping(vendorIDType vendorUSBID, productIDType productUSBID, idNumber controlUSBID, minMaxNumber min, minMaxNumber max, FSDeviceInput deviceInput, FSEventAction action)
{
    std::vector<FSUSBElementInfoMap> & ranges = _usageMapToInputRangeEvent[createVPId(vendorUSBID,productUSBID)][controlUSBID];
    _mappingSources[createVPId(vendorUSBID,productUSBID)] = FSMappingApplication;
    for(FSUSBElementInfoMap & range : ranges)
    {
        if(range.getMin() == min && range.getMax() == max)
        {
            range = FSUSBElementInfoMap(min,max,deviceInput,action);
            updateDevicesForMappingChange(vendorUSBID,productUSBID);
            return;
        }
    }
    ranges.push_back(FSUSBElementInfoMap(min,max,deviceInput,action));
    updateDevicesForMappingChange(vendorUSBID,productUSBID);
}

void FSUSBDeviceManager::removeMappings(vendorIDType vendorUSBID, productIDType productUSBID)
{
    const deviceID vendorProductID = createVPId(vendorUSBID,productUSBID);
    _usageMapToInputEvent.erase(vendorProductID);
    _usageMapToInputRangeEvent.erase(vendorProductID);
    _mappingSources.erase(vendorProductID);
    updateDevicesForMappingChange(vendorUSBID,productUSBID);
}

void FSUSBDeviceManager::updateDevicesForMappingChange(vendorIDType vendorUSBID, productIDType productUSBID)
{
    for(auto & device : deviceMap)
    {
        FSUSBJoystick * joystick = dynamic_cast<FSUSBJoystick *>(device.second);
        if(joystick != NULL && joystick->getVendorID() == vendorUSBID && joystick->getProductID() == productUSBID)
        {
            for(auto & element : *joystick)
            {
                FSUSBJoyStickInputElement & input = element.second;
                input.updateUsesLastValueStack();
                // An element's dead zone is set from its mapping when it is created.
                // Set it again when the new mapping makes it an axis, or no longer one,
                // from its last value (the middle of its range before it reports one).
                const minMaxNumber min = input.getMinValue();
                const minMaxNumber max = input.getMaxValue();
                const physicalValueNumber value = input.isIntialized() ? input.getValue()
                    : static_cast<physicalValueNumber>((static_cast<int64_t>(min) + max) / 2);
                const FSDeviceInput mapped = lookUpDeviceInputFromUSBID(vendorUSBID,productUSBID,input.getJoystickID(),min,max,value).getDeviceInput();
                if((FS_isAxis(mapped) || FS_isCombinedTriggers(mapped)) != input.getNeedsDeadZone())
                {
                    input.recalibrate(value,min,max);
                }
            }
        }
    }
}

/*FSUSBElementInfoMap  FSUSBDeviceManager::lookUpDeviceInputFromID(unsigned int deviceID, unsigned int controlID)
{
    return FSUSBElementInfoMap(0,1,LastInput,FSInputChanged);
}*/


FSUSBElementInfoMap  FSUSBDeviceManager::lookUpDeviceInputFromID(idNumber deviceID, idNumber controlID, minMaxNumber min, minMaxNumber max, physicalValueNumber value)
{
    const FSUSBDevice * usbDeice = static_cast<const FSUSBDevice *>(getDevice(deviceID));
    if(usbDeice != NULL)
    {
        vendorIDType vendorUSBID = static_cast<vendorIDType>(usbDeice->getVendorID());
        productIDType productUSBID =static_cast<productIDType>(usbDeice->getProductID());
        return lookUpDeviceInputFromUSBID(vendorUSBID,
                                productUSBID ,
                                controlID,
                                min,
                                max,
                                value);

    }
    return FSUSBElementInfoMap(0,1,LastInput,FSInputChanged);
}

FSUSBElementInfoMap  FSUSBDeviceManager::lookUpDeviceInputFromUSBID( vendorIDType vendorUSBID, productIDType productUSBID , unsigned int controlID,minMaxNumber min,minMaxNumber max,int value,bool forceAnalogLookup)
 {
    deviceID vendorProductID = createVPId(vendorUSBID,productUSBID);
     if(min==0 && max == 1 && !forceAnalogLookup)
     {
         if(_usageMapToInputEvent.find(vendorProductID) != _usageMapToInputEvent.end() &&
                 _usageMapToInputEvent[vendorProductID].find(controlID) != _usageMapToInputEvent[vendorProductID].end())
         {
             FSEventAction isPressed = FSInputPressed;
             (value == 0 ) ? isPressed = FSInputRest: NULL;
             return FSUSBElementInfoMap(0,1,_usageMapToInputEvent[vendorProductID][controlID],isPressed);
         }
     }
     else
    {
         if(_usageMapToInputRangeEvent.find(vendorProductID) != _usageMapToInputRangeEvent.end() &&
                 _usageMapToInputRangeEvent[vendorProductID].find(controlID) != _usageMapToInputRangeEvent[vendorProductID].end())
        {
             for(std::vector<FSUSBElementInfoMap>::iterator rangeUsageList = _usageMapToInputRangeEvent[vendorProductID][controlID].begin(); rangeUsageList != _usageMapToInputRangeEvent[vendorProductID][controlID].end();++rangeUsageList)
             {
                 FSUSBElementInfoMap * item  = &(*rangeUsageList);
                 if(value >= item->getMin()  && value <= item->getMax())
                 {
                     return *item;
                 }
             }
         }
     }
     FSDeviceInput type = Unknown;
     if(min == 0 && max == 1)
     {
        type = Unknown_Button;
     }
     else if(controlID == 65593)
     {
         type = Unknown_Dpad;
     }
     else if((min == 0 && max == 255) || (min == (max *-1)))
     {
         type = Unknown_Axis;
     }
     return FSUSBElementInfoMap(min,max,type,FSInputChanged);
 }


bool FSUSBDeviceManager::doesElementHaveDeviceInputForValue(unsigned int vendorUSBID, unsigned int productUSBID ,unsigned int elementID,FSDeviceInput inputToLookFor )
{
   deviceID vendorProductID = createVPId(vendorUSBID,productUSBID);

   std::vector<FSUSBElementInfoMap> ::iterator itr =  _usageMapToInputRangeEvent[vendorProductID][elementID].begin();
   for(itr;itr !=  _usageMapToInputRangeEvent[vendorProductID][elementID].end(); ++itr)
   {
      FSUSBElementInfoMap infoMapToLookThrough = *itr;
      FSDeviceInput deviceInput = infoMapToLookThrough.getDeviceInput();
      if(deviceInput == inputToLookFor)
      {
          return true;
      }
   }
      return false;
}



bool FSUSBDeviceManager::doesDeviceHaveDeviceInputForValue(unsigned int deviceID,FSDeviceInput inputToLookFor,  int value )
{
    const FSUSBDevice * usbDeice = (const FSUSBDevice *)getDevice(deviceID);
    if(usbDeice != NULL)
    {
        vendorIDType vendorUSBID =static_cast<vendorIDType>(usbDeice->getVendorID());
        productIDType productUSBID = static_cast<productIDType>(usbDeice->getProductID());
        return  doesDeviceHaveDeviceInputForValue(vendorUSBID,productUSBID,inputToLookFor,value);
    }
    return false;
}


FSUSBElementInfoMap FSUSBDeviceManager::infoMapForInputType(vendorIDType vendorUSBID, productIDType productUSBID , FSDeviceInput inputToLookFor )
{
    deviceID vendorProductID = createVPId(vendorUSBID,productUSBID);
    std::unordered_map<idNumber,std::vector<FSUSBElementInfoMap> >::iterator itRange = _usageMapToInputRangeEvent[vendorProductID].begin();
    for(itRange;itRange != _usageMapToInputRangeEvent[vendorProductID].end();++itRange)
    {
       std::vector<FSUSBElementInfoMap>::iterator vItr = itRange->second.begin();
       for(vItr;vItr !=  itRange->second.end(); ++vItr)
       {
          FSUSBElementInfoMap infoMapToLookThrough = *vItr;
          if(infoMapToLookThrough.getDeviceInput() == inputToLookFor)
          {
              return infoMapToLookThrough;
          }
       }
    }

    FSUSBElementInfoMap temp(0,0,LastInput,FSLastEventAction);
    return temp;
}

bool FSUSBDeviceManager::doesDeviceHaveDeviceInputForValue(unsigned int vendorUSBID, unsigned int productUSBID ,FSDeviceInput inputToLookFor,  int value )
{
    deviceID vendorProductID = createVPId(vendorUSBID,productUSBID);
    std::unordered_map<idNumber,std::vector<FSUSBElementInfoMap> >::iterator itRange = _usageMapToInputRangeEvent[vendorProductID].begin();
    for(itRange;itRange != _usageMapToInputRangeEvent[vendorProductID].end();++itRange)
    {
       std::vector<FSUSBElementInfoMap>::iterator vItr = itRange->second.begin();
       for(vItr;vItr !=  itRange->second.end(); ++vItr)
       {
          FSUSBElementInfoMap infoMapToLookThrough = *vItr;
          if(infoMapToLookThrough.getDeviceInput() == inputToLookFor && value >= infoMapToLookThrough.getMin() && value <= infoMapToLookThrough.getMax())
          {
              return true;
          }
       }
    }
    return false;
}


bool FSUSBDeviceManager::doesDeviceHaveDeviceInput(unsigned int deviceID,FSDeviceInput inputToLookFor)
{
    const FSUSBDevice * usbDeice = (const FSUSBDevice *)getDevice(deviceID);
    if(usbDeice != NULL)
    {
        vendorIDType vendorUSBID = static_cast<vendorIDType>(usbDeice->getVendorID());
        productIDType productUSBID = static_cast<productIDType>(usbDeice->getProductID());
      return  doesDeviceHaveDeviceInput(vendorUSBID,productUSBID,inputToLookFor);
    }
    return false;
}

bool FSUSBDeviceManager::findInputInRangeMap(deviceID vendorProductID ,FSDeviceInput inputToLookFor)
{
    bool result = false;
    std::unordered_map<idNumber,std::vector<FSUSBElementInfoMap> >::iterator itRange = _usageMapToInputRangeEvent[vendorProductID].begin();
    for(itRange;itRange != _usageMapToInputRangeEvent[vendorProductID].end();++itRange)
    {
       std::vector<FSUSBElementInfoMap>::iterator vItr = itRange->second.begin();
       for(vItr;vItr !=  itRange->second.end(); ++vItr)
       {
          FSUSBElementInfoMap infoMapToLookThrough = *vItr;
          const FSDeviceInput found = infoMapToLookThrough.getDeviceInput();
          // Combined triggers are reported as Trigger1 and Trigger2.
          if(found == inputToLookFor || (FS_isTrigger(inputToLookFor) && FS_isCombinedTriggers(found)))
          {
              result = true;
          }
       }
    }
    return result;
}


bool FSUSBDeviceManager::doesDeviceHaveDeviceInput(unsigned int vendorUSBID, unsigned int productUSBID ,FSDeviceInput inputToLookFor)
{
    deviceID vendorProductID = createVPId(vendorUSBID,productUSBID);
    //TODO add this however right now there are no digital devices that use
    if(FS_isButtion(inputToLookFor) || FS_isDpad(inputToLookFor))
    {
        std::unordered_map<idNumber,FSDeviceInput>::iterator itDigital = _usageMapToInputEvent[vendorProductID].begin();
        for(itDigital; itDigital != _usageMapToInputEvent[vendorProductID].end() ; ++itDigital)
        {
            FSDeviceInput deviceInputFound = itDigital->second;
            if(deviceInputFound == inputToLookFor)
            {
                return true;
            }
        }
        if(FS_isDpad(inputToLookFor))
        {
            return findInputInRangeMap(vendorProductID,inputToLookFor);
        }
    }
    else
    {
        return findInputInRangeMap(vendorProductID,inputToLookFor);
    }

    return false;
}

void FSUSBDeviceManager::vibrateController(idNumber deviceID)
{

}

void FSUSBDeviceManager::getDeviceIDs(std::vector<idNumber> & deviceIDs)
{
    deviceIDs.clear();
    deviceIDs.reserve(deviceMap.size());
    for(const auto & device : deviceMap)
        deviceIDs.push_back(device.first);
    std::sort(deviceIDs.begin(), deviceIDs.end());
}

bool FSUSBDeviceManager::vibrateControllerMotors(idNumber deviceID, float weakMotor, float strongMotor, unsigned int durationMilliseconds)
{
    const FSUSBJoystick * joystick = dynamic_cast<const FSUSBJoystick *>(getDevice(deviceID));
    return joystick != NULL && joystick->vibrateMotors(weakMotor, strongMotor, durationMilliseconds);
}

void FSUSBDeviceManager::stopVibratingController(idNumber deviceID)
{
    const FSUSBJoystick * joystick = dynamic_cast<const FSUSBJoystick *>(getDevice(deviceID));
    if(joystick != NULL)
        joystick->stopVibrate();
}

FSMappingSource FSUSBDeviceManager::getMappingSource(vendorIDType vendorUSBID, productIDType productUSBID)
{
    const deviceID vendorProductID = createVPId(vendorUSBID,productUSBID);
    const auto source = _mappingSources.find(vendorProductID);
    if(source != _mappingSources.end())
        return source->second;
    // Lookups can leave empty entries behind: only entries with a mapping count.
    const auto buttons = _usageMapToInputEvent.find(vendorProductID);
    if(buttons != _usageMapToInputEvent.end() && !buttons->second.empty())
        return FSMappingBuiltIn;
    const auto ranges = _usageMapToInputRangeEvent.find(vendorProductID);
    if(ranges != _usageMapToInputRangeEvent.end())
    {
        for(const auto & element : ranges->second)
        {
            if(!element.second.empty())
                return FSMappingBuiltIn;
        }
    }
    return FSMappingNone;
}

void FSUSBDeviceManager::addMappingProvider(IFSMappingProvider & provider)
{
    if(std::find(_mappingProviders.begin(), _mappingProviders.end(), &provider) == _mappingProviders.end())
        _mappingProviders.push_back(&provider);
}

void FSUSBDeviceManager::removeMappingProvider(IFSMappingProvider & provider)
{
    _mappingProviders.erase(std::remove(_mappingProviders.begin(), _mappingProviders.end(), &provider), _mappingProviders.end());
}

void FSUSBDeviceManager::setFallbackMappings(unsigned int fallbacks)
{
    if(fallbacks == _fallbackMappings)
        return;
    _fallbackMappings = fallbacks;
    resolveFallbackMappingsAgain();
}

size_t FSUSBDeviceManager::loadCommunityMappings(const char * text, size_t length)
{
    if(!_communityMappings.load(text, length))
        return 0;
    resolveFallbackMappingsAgain();
    return _communityMappings.size();
}

void FSUSBDeviceManager::willAddDevice(FSBaseDevice * device)
{
    FSUSBJoystick * joystick = dynamic_cast<FSUSBJoystick *>(device);
    if(joystick == NULL)
        return;
    const FSMappingSource source = getMappingSource(joystick->getVendorID(), joystick->getProductID());
    if(source == FSMappingCommunity || source == FSMappingAutomatic)
    {
        // Made for the elements of an earlier controller. Another one with
        // the same IDs can have others, so make it again unless one is in use.
        for(const auto & other : deviceMap)
        {
            const FSUSBJoystick * connected = dynamic_cast<const FSUSBJoystick *>(other.second);
            if(connected != NULL && connected != joystick && connected->getVendorID() == joystick->getVendorID() &&
               connected->getProductID() == joystick->getProductID())
                return;
        }
        removeMappings(joystick->getVendorID(), joystick->getProductID());
    }
    resolveMapping(*joystick);
}

namespace
{
    bool isLogicalInput(FSDeviceInput input)
    {
        return input != Unknown && input != Unknown_Axis && input != Unknown_Dpad && input != Unknown_Button &&
               input != LastValueUp && input != LastInput && input != AllInputs &&
               input != LastAxis && input != LastDPad && input != LastButton && input != LastTrigger;
    }

    bool isValidMappingInput(FSDeviceInput input)
    {
        return (input >= XAxis && input <= ButtonMisc1) && input != AllInputs && input != LastInput;
    }

    void addInput(std::vector<FSDeviceInput> & inputs, FSDeviceInput input)
    {
        if(FS_isCombinedTriggers(input))
        {
            addInput(inputs, Trigger1);
            addInput(inputs, Trigger2);
            return;
        }
        if(isLogicalInput(input) && std::find(inputs.begin(), inputs.end(), input) == inputs.end())
            inputs.push_back(input);
    }
}

// Finds a mapping for a controller with none: the mapping providers, then the
// community list, then what the controller's description makes clear. Only for
// controllers with known vendor and product IDs, which FreeStick's mapping
// tables are keyed by, and that use those tables.
void FSUSBDeviceManager::resolveMapping(FSUSBJoystick & joystick)
{
    if((_mappingProviders.empty() && _fallbackMappings == FSFallbackNone) || joystick.hasPlatformMapping() ||
       getMappingSource(joystick.getVendorID(), joystick.getProductID()) != FSMappingNone)
        return;
    FSMappingRequest request;
    joystick.describe(request.device);
    const bool identified = (request.device.vendorIDSource == FSInfoHardware || request.device.vendorIDSource == FSInfoPlatform) &&
                            (request.device.productIDSource == FSInfoHardware || request.device.productIDSource == FSInfoPlatform);
    if(!identified)
        return;
    request.vendorID = joystick.getVendorID();
    request.productID = joystick.getProductID();
    for(auto & element : joystick)
    {
        FSElementCapabilities capabilities;
        joystick.describeElement(element.second, capabilities);
        request.elements.push_back(capabilities);
    }
    if(askMappingProviders(request))
        return;

    // DirectInput renames and renumbers axes: the list's order and the HID
    // usages do not describe its elements.
    if(request.device.api == FSInputAPIDirectInput)
        return;
    std::vector<FSMappingEntry> entries;
    if((_fallbackMappings & FSFallbackCommunity) != 0 && _communityMappings.provideMapping(request, entries))
    {
        useMapping(request, entries, FSMappingCommunity);
        return;
    }
    entries.clear();
    // A browser also gives the controller through its Gamepad API, which
    // already has these controls.
    if((_fallbackMappings & FSFallbackAutomatic) != 0 && request.device.api != FSInputAPIWebHID &&
       FSProvideAutomaticMapping(request, entries))
        useMapping(request, entries, FSMappingAutomatic);
}

// After the fallbacks or the community list changed: connected controllers
// that have no mapping, or one of these, get theirs again.
void FSUSBDeviceManager::resolveFallbackMappingsAgain()
{
    for(auto & mapping : std::unordered_map<deviceID,FSMappingSource>(_mappingSources))
    {
        if(mapping.second == FSMappingCommunity || mapping.second == FSMappingAutomatic)
            removeMappings(static_cast<vendorIDType>(mapping.first & 0xffffffff), static_cast<productIDType>(mapping.first >> 32));
    }
    for(auto & device : deviceMap)
    {
        FSUSBJoystick * joystick = dynamic_cast<FSUSBJoystick *>(device.second);
        if(joystick != NULL)
            resolveMapping(*joystick);
    }
}

void FSUSBDeviceManager::useMapping(const FSMappingRequest & request, const std::vector<FSMappingEntry> & entries,
                                    FSMappingSource source)
{
    for(const FSMappingEntry & entry : entries)
    {
        if(entry.isRange)
            addMapping(request.vendorID, request.productID, entry.elementID, entry.minimum, entry.maximum, entry.input, entry.action);
        else
            addMapping(request.vendorID, request.productID, entry.elementID, entry.input);
    }
    _mappingSources[createVPId(request.vendorID, request.productID)] = source;
}

bool FSUSBDeviceManager::askMappingProviders(const FSMappingRequest & request)
{
    std::vector<FSMappingEntry> entries;
    for(size_t index = 0; index < _mappingProviders.size(); ++index)
    {
        IFSMappingProvider * provider = _mappingProviders[index];
        entries.clear();
        if(!provider->provideMapping(request, entries))
            continue;
        bool valid = !entries.empty();
        for(const FSMappingEntry & entry : entries)
        {
            if(!isValidMappingInput(entry.input) || (entry.isRange && entry.minimum > entry.maximum))
                valid = false;
        }
        if(!valid)
        {
            EE_WARNING<<"FreeStick: mapping provider "<<provider->getName()<<" gave an empty or invalid mapping for "
                      <<request.vendorID<<":"<<request.productID<<"; trying the next one"<<std::endl;
            continue;
        }
        useMapping(request, entries, FSMappingProvider);
        EE_INFO<<"FreeStick: mapping for "<<request.vendorID<<":"<<request.productID<<" from provider "<<provider->getName()<<std::endl;
        return true;
    }
    return false;
}

void FSUSBDeviceManager::collectElementInputs(const FSUSBJoystick & joystick, const FSUSBJoyStickInputElement & element,
                                              std::vector<FSDeviceInput> & inputs)
{
    const deviceID vendorProductID = createVPId(joystick.getVendorID(), joystick.getProductID());
    const idNumber elementID = element.getJoystickID();
    const auto buttons = _usageMapToInputEvent.find(vendorProductID);
    if(buttons != _usageMapToInputEvent.end())
    {
        const auto entry = buttons->second.find(elementID);
        if(entry != buttons->second.end())
            addInput(inputs, entry->second);
    }
    const auto ranges = _usageMapToInputRangeEvent.find(vendorProductID);
    if(ranges != _usageMapToInputRangeEvent.end())
    {
        const auto entry = ranges->second.find(elementID);
        if(entry != ranges->second.end())
            for(const FSUSBElementInfoMap & range : entry->second)
                addInput(inputs, range.getDeviceInput());
    }
    if(!inputs.empty())
        return;
    // Backends that map in code (or key their tables differently) answer
    // through the lookup: a button pressed, an axis at the middle.
    const minMaxNumber min = element.getMinValue();
    const minMaxNumber max = element.getMaxValue();
    const physicalValueNumber probe = (min == 0 && max == 1) ? 1
        : static_cast<physicalValueNumber>((static_cast<int64_t>(min) + max) / 2);
    addInput(inputs, lookUpDeviceInputFromID(joystick.getJoystickID(), elementID, min, max, probe).getDeviceInput());
}

bool FSUSBDeviceManager::getElementCapabilities(idNumber deviceID, std::vector<FSElementCapabilities> & elements)
{
    elements.clear();
    const FSUSBJoystick * joystick = dynamic_cast<const FSUSBJoystick *>(getDevice(deviceID));
    if(joystick == NULL)
        return false;
    const bool platformMapping = joystick->hasPlatformMapping();
    const FSMappingSource tableSource = platformMapping ? FSMappingPlatform
                                                        : getMappingSource(joystick->getVendorID(), joystick->getProductID());
    for(const auto & entry : *joystick)
    {
        FSElementCapabilities capabilities;
        joystick->describeElement(entry.second, capabilities);
        collectElementInputs(*joystick, entry.second, capabilities.inputs);
        if(!capabilities.inputs.empty())
            capabilities.mappingSource = tableSource == FSMappingNone ? FSMappingBuiltIn : tableSource;
        // A platform that names its controls says which axes are triggers.
        if(platformMapping && capabilities.inputs.size() == 1 && FS_isTrigger(capabilities.inputs[0]) &&
           (capabilities.kind == FSElementAxis || capabilities.kind == FSElementUnknown))
        {
            capabilities.kind = FSElementTrigger;
            capabilities.kindSource = FSInfoPlatform;
        }
        elements.push_back(capabilities);
    }
    return true;
}

bool FSUSBDeviceManager::getDeviceCapabilities(idNumber deviceID, FSDeviceCapabilities & capabilities)
{
    capabilities = FSDeviceCapabilities();
    const FSUSBJoystick * joystick = dynamic_cast<const FSUSBJoystick *>(getDevice(deviceID));
    if(joystick == NULL)
        return false;
    joystick->describe(capabilities);
    if(capabilities.mappingSource == FSMappingNone && !joystick->hasPlatformMapping())
        capabilities.mappingSource = getMappingSource(joystick->getVendorID(), joystick->getProductID());

    std::vector<FSElementCapabilities> elements;
    getElementCapabilities(deviceID, elements);
    for(const FSElementCapabilities & element : elements)
    {
        switch(element.kind)
        {
        case FSElementButton: ++capabilities.buttonCount; break;
        case FSElementAxis: ++capabilities.axisCount; break;
        case FSElementHat: ++capabilities.hatCount; break;
        case FSElementTrigger: ++capabilities.triggerCount; break;
        default: ++capabilities.unknownCount; break;
        }
        for(FSDeviceInput input : element.inputs)
            addInput(capabilities.inputs, input);
    }
    // Platform-mapped backends answer for inputs that are not tied to one
    // element. Mapping tables answer for a vendor and product ID, not for the
    // elements this controller has, so they are not asked.
    for(int input = XAxis; joystick->hasPlatformMapping() && input <= ButtonMisc1; ++input)
    {
        const FSDeviceInput logical = static_cast<FSDeviceInput>(input);
        if(isLogicalInput(logical) && !FS_isCombinedTriggers(logical) && doesDeviceHaveDeviceInput(deviceID, logical))
            addInput(capabilities.inputs, logical);
    }
    std::sort(capabilities.inputs.begin(), capabilities.inputs.end());
    if(capabilities.mappingSource == FSMappingNone && !capabilities.inputs.empty())
        capabilities.mappingSource = FSMappingBuiltIn;
    return true;
}

void FSUSBDeviceManager::reportElementValue(idNumber deviceID, const FSUSBJoyStickInputElement & element, physicalValueNumber value)
{
    const FSUSBJoystick * joystick = dynamic_cast<const FSUSBJoystick *>(getDevice(deviceID));
    FSRawInputEvent event;
    event.deviceID = deviceID;
    event.elementID = element.getJoystickID();
    event.value = value;
    event.minimum = element.getMinValue();
    event.maximum = element.getMaxValue();
    event.valueSource = joystick != NULL ? joystick->getRawValueSource() : FSInfoUnknown;
    reportRawInput(event);
}

