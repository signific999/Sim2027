#include "Application.h"
#include <exception>
#include <string_view>
#include <iostream>
#include <windows.h>

int main(int argc, char **argv)
try
{
    return runSimulator(argc, argv);
}
catch (const std::exception &e)
{
    std::cerr << e.what() << std::endl;
    if (argc == 1 || (argc>1 && std::string_view(argv[1])=="--from-world-editor"))
        MessageBoxA(nullptr, e.what(), "Sim2027", MB_ICONERROR);
    return 1;
}
