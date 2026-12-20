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
// Runs the tests whose names start with the prefix given on the command
// line (all tests without one). --list prints their names.
#include "FSTestSupport.h"
#include <cstring>
#include <iostream>

namespace
{
    struct TestCase
    {
        const char * name;
        fstest::TestFunction function;
    };
    std::vector<TestCase> & tests()
    {
        static std::vector<TestCase> registered;
        return registered;
    }
}

fstest::TestRegistrar::TestRegistrar(const char * name, TestFunction function)
{
    TestCase test = {name, function};
    tests().push_back(test);
}

void fstest::fail(const char * file, int line, const char * expression)
{
    std::ostringstream message;
    message << file << ":" << line << ": " << expression;
    throw std::runtime_error(message.str());
}

int main(int argc, char * argv[])
{
    const char * prefix = argc > 1 ? argv[1] : "";
    if (std::strcmp(prefix, "--list") == 0)
    {
        for (const TestCase & test : tests())
            std::cout << test.name << "\n";
        return 0;
    }
    int run = 0;
    int failed = 0;
    for (const TestCase & test : tests())
    {
        if (std::strncmp(test.name, prefix, std::strlen(prefix)) != 0)
            continue;
        ++run;
        try
        {
            test.function();
            std::cout << "PASS " << test.name << "\n";
        }
        catch (const std::exception & error)
        {
            ++failed;
            std::cout << "FAIL " << test.name << ": " << error.what() << "\n";
        }
    }
    std::cout << run - failed << " of " << run << " tests passed\n";
    return (failed == 0 && run > 0) ? 0 : 1;
}
