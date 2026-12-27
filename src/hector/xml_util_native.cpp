#include "golem_pch.hpp"

bool CXML_Util::Get_XML_Node_Value(const CTreeXMLNode* in_pNode, GString in_sName,
                                 GString& out_sValue)
{
    if(!in_pNode)
        return false;

    const CTreeXMLNode* l_pNode = Search_Const_Node(in_pNode, in_sName, GString(), NULL, 2);
    if(!l_pNode)
        return false;

    out_sValue = l_pNode->Data().m_value;
    return true;
}
