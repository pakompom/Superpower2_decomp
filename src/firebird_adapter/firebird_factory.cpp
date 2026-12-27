#include "firebird.h"

extern "C" __declspec(dllexport) DB::GDatabase* Get_Database_Object()
{
   return new DB::GFirebird;
}
