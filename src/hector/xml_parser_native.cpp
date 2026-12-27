#include "golem_pch.hpp"
#include "xercesc/parsers/XercesDOMParser.hpp"

extern "C" GTree<GXMLNode>* ParseXMLFile(GXMLParser& in_Parser, GFile& in_File);

GXMLParser::~GXMLParser()
{
    if (m_parser)
    {
        delete m_parser;
        m_parser = NULL;
    }
}

GTree<GXMLNode>* GXMLParser::Parse(GFile& in_File)
{
    return ParseXMLFile(*this, in_File);
}
