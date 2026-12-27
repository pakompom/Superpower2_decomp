#include "golem_pch.hpp"

namespace Map
{

GMultiface::GMultiface(ID in_iID)
{
    m_iId = in_iID;
}

ID GMultiface::Id() const
{
    return m_iId;
}

UINT32 GMultiface::NbVertices() const
{
    UINT32 l_iVertices = 0;
    for (UINT32 i = 0; i < m_Faces.NbItems; ++i)
        l_iVertices += m_Faces[i]->NbVertices();
    return l_iVertices;
}

const GBox& GMultiface::BoundingBox() const
{
    return m_BoundingBox;
}

bool GMultiface::Contains(const GPoint& in_Point) const
{
    if (m_BoundingBox.Contains(in_Point))
    {
        for (UINT32 i = 0; i < m_Faces.NbItems; ++i)
        {
            if (m_Faces[i]->Contains(in_Point))
                return true;
        }
    }
    return false;
}

UINT32 GMultiface::NbFaces() const
{
    return m_Faces.NbItems;
}

const GFace* GMultiface::Face(UINT32 in_iIndex) const
{
    return in_iIndex < m_Faces.NbItems ? m_Faces[in_iIndex] : NULL;
}

void GMultiface::Neighbors(vector<const GMultiface*>& out_Multifaces) const
{
    hash_set<const GMultiface*> Multifaces;
    for (UINT32 i = 0; i < m_Faces.NbItems; ++i)
    {
        vector<const GFace*> Faces;
        m_Faces[i]->Neighbors(Faces);
        for (vector<const GFace*>::iterator it = Faces.begin(); it != Faces.end(); it++)
            Multifaces.insert((*it)->Multiface());
    }
    out_Multifaces.clear();
    out_Multifaces.insert(out_Multifaces.end(), Multifaces.begin(), Multifaces.end());
}

}
