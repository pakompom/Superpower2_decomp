#include "golem_pch.hpp"

#include "includes/GFX/golem_gfx_helper.h"

CGFX_Helper::CGFX_Helper(CGFX_Renderer_Itf* in_pRenderer)
   : m_GolemImporter(in_pRenderer), m_GFXImporter(in_pRenderer)
{
   m_pRenderer = in_pRenderer;
}
