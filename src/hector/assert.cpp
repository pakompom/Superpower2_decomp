#include "golem_pch.hpp"

// Recovered from the March 2006 SDK's hector.lib, golem_utils.obj,
// ?GOLEM_DEBUG_Assert@Hector@@YAXPAXPADHVGString@1@@Z (334-byte COMDAT).
// The 2020 common library references this helper, but its Hector library omits
// it. Recompile the recovered behavior with VC10's current GString/CRT ABI.
namespace Hector
{
void GOLEM_DEBUG_Assert(void* expression, char* filename, int line, GString message)
{
    if (!expression)
    {
        FILE* file = fopen("assert", "a+");
        GString text = Hector::Util::TimeStamp();
        GString sourceFile(filename);
        GString sourceLine(line);
        text += sourceFile;
        text += L" ";
        text += sourceLine;
        text += L" ";
        text += message;
        text += L"\n";
        fputws(text.c_str(), file);
        fclose(file);
        DebugBreak();
    }
}
}
