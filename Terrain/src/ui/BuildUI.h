// Terrain - builds the panel
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "IGraphics.h"
class Terrain;
namespace terrainplug { namespace ui {
void BuildUI(iplug::igraphics::IGraphics* g, Terrain& p);
void ShowDrawer(iplug::igraphics::IGraphics* g, bool open);
}}
