/**************************************************************************
Created by Alan Uthoff on 12/20/2026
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
// Writes src/USB/common/FSCommunityMappingData.cpp from a gamecontrollerdb.txt
// (see README.md). The list is read by the code FreeStick uses at run time.
#include "USB/common/FSCommunityMappings.h"
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

using namespace freestick;

int main(int argc, char ** argv)
{
    if (argc != 4)
    {
        std::cerr << "usage: " << argv[0] << " gamecontrollerdb.txt revision output.cpp" << std::endl;
        return 2;
    }
    std::ifstream input(argv[1], std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    std::vector<FSCommunityMapping> mappings;
    FSCommunityMappings::parse(text.data(), text.size(), mappings);
    if (mappings.empty())
    {
        std::cerr << "no usable entries in " << argv[1] << std::endl;
        return 1;
    }

    std::ofstream output(argv[3], std::ios::binary);
    output << R"(/**************************************************************************
Controller mappings from SDL_GameControllerDB
https://github.com/mdqinc/SDL_GameControllerDB (revision )" << argv[2] << R"()

THIS IS AN ALTERED VERSION, not the original list: written by FreeStick's
tools/community-mappings, which filters and merges the entries and converts
them to FreeStick's form. Do not edit it; run the tool again.

The original list is under this licence:

Copyright (C) 1997-2025 Sam Lantinga <slouken@libsdl.org>

This software is provided 'as-is', without any express or implied
warranty.  In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
**************************************************************************/
#include "USB/common/FSCommunityMappings.h"
#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#if defined(FREESTICK_NO_COMMUNITY_MAPPINGS) || defined(__ANDROID__) || (defined(__APPLE__) && TARGET_OS_IPHONE)

const freestick::FSCommunityMapping freestick::FSBundledCommunityMappings[] = {{0, 0, 0, {}}};
const size_t freestick::FSBundledCommunityMappingCount = 0;

#else

const size_t freestick::FSBundledCommunityMappingCount = )" << mappings.size() << R"(;
const freestick::FSCommunityMapping freestick::FSBundledCommunityMappings[] = {
)";
    for (const FSCommunityMapping & mapping : mappings)
    {
        char ids[32];
        std::snprintf(ids, sizeof(ids), "{0x%04x,0x%04x,%u,{", mapping.vendorID, mapping.productID, mapping.partial);
        output << ids;
        for (int control = 0; control < FSCommunityControlCount; ++control)
            output << (control == 0 ? "" : ",") << static_cast<unsigned int>(mapping.controls[control]);
        output << "}},\n";
    }
    output << "};\n\n#endif\n";
    output.close();
    if (!output)
    {
        std::cerr << "could not write " << argv[3] << std::endl;
        return 1;
    }
    std::cout << mappings.size() << " controllers" << std::endl;
    return 0;
}
