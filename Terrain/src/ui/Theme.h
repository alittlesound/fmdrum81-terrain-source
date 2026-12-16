// Terrain - colours and text (the family's panel colours, the module's three drum colours, Titillium Web)
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "IControl.h"

namespace terrainplug { namespace ui {
using namespace iplug::igraphics;

inline const IColor kBgTop(255, 244, 242, 237);     // window: a soft gradient
inline const IColor kBg(255, 230, 227, 220);
inline const IColor kCardBg(255, 250, 249, 246);    // the cards
inline const IColor kCardEdge(255, 225, 223, 216);
inline const IColor kPanel(255, 243, 241, 236);     // the LFO drawer
inline const IColor kPanelLine(255, 214, 210, 200);
inline const IColor kCard(255, 251, 250, 247);      // one LFO in the drawer
inline const IColor kCardLine(255, 221, 217, 207);
inline const IColor kInk(255, 32, 36, 39);          // labels
inline const IColor kInkSoft(255, 74, 80, 85);      // hints and small captions
inline const IColor kInkDim(255, 94, 98, 95);
inline const IColor kGrey(255, 138, 141, 139);      // switched off, not in use
inline const IColor kDark(255, 35, 40, 43);         // knob bodies, selected buttons
inline const IColor kWhite(255, 255, 255, 255);
inline const IColor kTeal(255, 15, 106, 95);        // values, LFO tags
inline const IColor kArc(255, 18, 128, 111);        // knob arcs
inline const IColor kRed(255, 168, 50, 31);         // LFO amount, accent velocity
inline const IColor kTrack(255, 207, 203, 193);     // knob tracks and dividers
inline const IColor kSoftLine(255, 201, 196, 185);  // dice button borders
inline const IColor kStepOff(255, 255, 255, 255);   // pattern view
inline const IColor kStepBeat(255, 240, 238, 232);
inline const IColor kStepLine(255, 220, 216, 206);
inline const IColor kStepOut(255, 233, 230, 223);   // past a Euclidean loop's end

// The three outputs: the module's drum colours, and lighter versions for hits that aren't accents.
inline const IColor kPart[3] = { IColor(255, 0, 128, 140), IColor(255, 196, 36, 79), IColor(255, 184, 110, 0) };
inline const IColor kPartTint[3] = { IColor(255, 191, 223, 226), IColor(255, 240, 200, 211), IColor(255, 237, 217, 184) };

// Font names, loaded in BuildUI.
inline const char* const kRegular = "Regular";
inline const char* const kSemi = "SemiBold";
inline const char* const kBold = "Bold";

// Sizes are CSS pixels (the em size), as in the mockup. NanoVG sizes text by its full line height
// (ascender + descender), which for Titillium Web is 1.521 em.
constexpr float kEmToNvg = 1.521f;

// Window sizes, as drawing scales of the 1600-wide layout: 75%, 100%, 150%, 200%. "100%" is 1200 points wide.
constexpr float kScales[4] = { 0.5625f, 0.75f, 1.125f, 1.5f };
inline const char* const kScaleNames[4] = { "75%", "100%", "150%", "200%" };
constexpr float kDefaultScale = 0.75f;
// At 75% the text is drawn this much larger than the layout, so it stays readable on laptop screens.
constexpr float kSmallTextBoost = 1.25f;
inline float TextBoost(const IGraphics& g) { return g.GetDrawScale() < 0.6f ? kSmallTextBoost : 1.f; }

inline IText Txt(const IGraphics& g, float size, const IColor& c, const char* font = kBold, EAlign a = EAlign::Center, EVAlign v = EVAlign::Middle)
{ return IText(size * kEmToNvg * TextBoost(g), c, font, a, v); }

}} // namespace terrainplug::ui
