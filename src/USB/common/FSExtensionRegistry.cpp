/**************************************************************************
Created by Alan Uthoff on 12/19/2026
Copyright (C) 2026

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

#include "USB/common/FSExtensionRegistry.h"
#include "Interfaces/IFSExtension.h"
#include "common/FreeStickLog.h"
#include <algorithm>
using namespace freestick;

bool FSExtensionRegistry::contains(const IFSExtension & extension) const
{
    return std::find(_extensions.begin(), _extensions.end(), &extension) != _extensions.end();
}

bool FSExtensionRegistry::add(IFSExtension & extension, IFSDeviceManager & manager)
{
    if(contains(extension))
        return true;
    const uint32_t version = extension.getInterfaceVersion();
    if((version >> 16) != (FREESTICK_EXTENSION_INTERFACE_VERSION >> 16))
    {
        EE_WARNING<<"FreeStick: extension "<<extension.getName()<<" was built for extension interface version "
                  <<(version >> 16)<<", this FreeStick has "<<(FREESTICK_EXTENSION_INTERFACE_VERSION >> 16)<<"; not added"<<std::endl;
        return false;
    }
    if(!extension.attach(manager))
    {
        EE_WARNING<<"FreeStick: extension "<<extension.getName()<<" declined to attach; not added"<<std::endl;
        return false;
    }
    _extensions.push_back(&extension);
    return true;
}

void FSExtensionRegistry::remove(IFSExtension & extension, IFSDeviceManager & manager)
{
    std::vector<IFSExtension *>::iterator found = std::find(_extensions.begin(), _extensions.end(), &extension);
    if(found == _extensions.end())
        return;
    _extensions.erase(found);
    extension.detach(manager);
}

void FSExtensionRegistry::removeAll(IFSDeviceManager & manager)
{
    while(!_extensions.empty())
    {
        IFSExtension * extension = _extensions.back();
        _extensions.pop_back();
        extension->detach(manager);
    }
}
