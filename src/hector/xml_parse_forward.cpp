#include "golem_pch.hpp"

extern "C" GTree<GXMLNode>* ParseXMLFile(GXMLParser& in_Parser, GFile& in_File)
{
    return in_Parser.Parse(in_File);
}
