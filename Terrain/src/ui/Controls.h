// Terrain - the panel's controls (as Mist's)
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <functional>
#include <string>
#include <cmath>
#include <algorithm>
#include "IControl.h"
#include "IGraphicsPopupMenu.h"
#include "Theme.h"

namespace terrainplug { namespace ui {
using namespace iplug;
using namespace iplug::igraphics;

// The text made smaller, if need be, so that s fits in maxW (the 75% size draws text larger than the layout).
inline IText Fit(IGraphics& g, IText t, const char* s, float maxW)
{
  IRECT b;
  const float w = g.MeasureText(t, s, b);
  if (w > maxW && w > 0) t.mSize *= maxW / w;
  return t;
}

// Text with extra space between the letters (the panel's headings), aligned as t.mAlign says within r.
// Each letter goes where the whole string up to it ends (so kerning is kept), plus the extra space.
inline void DrawSpaced(IGraphics& g, const IText& t, const char* s, const IRECT& r, float spacing)
{
  IText one = t; one.mAlign = EAlign::Near;
  if (TextBoost(g) > 1.f) spacing *= 0.5f;   // larger letters at 75%: less space between them
  const std::string str(s);
  // Split into letters (UTF-8: a letter can be several bytes, such as the dot in "RESONATOR \u00B7 MODEL").
  std::vector<size_t> at;
  for (size_t i = 0; i < str.size(); ++i) if ((static_cast<unsigned char>(str[i]) & 0xC0) != 0x80) at.push_back(i);
  const size_t n = at.size();
  at.push_back(str.size());
  // NanoVG measures ink, not advance: a marker after each prefix turns ink width into advance (spaces count).
  std::vector<float> pre(n + 1, 0.f);
  IRECT b0; const float bar = g.MeasureText(one, "|", b0);
  for (size_t i = 1; i <= n; ++i) { IRECT b; pre[i] = g.MeasureText(one, (str.substr(0, at[i]) + "|").c_str(), b) - bar; }
  float total = pre[n] + spacing * (n ? n - 1 : 0);
  if (total > r.W() && n > 1) {          // too wide: less space between letters, then smaller letters
    spacing = std::max(0.f, (r.W() - pre[n]) / (n - 1));
    total = pre[n] + spacing * (n - 1);
    if (total > r.W()) {
      IText smaller = t; smaller.mSize *= r.W() / total;
      DrawSpaced(g, smaller, s, r, 0.f);
      return;
    }
  }
  const float x0 = t.mAlign == EAlign::Near ? r.L : (t.mAlign == EAlign::Far ? r.R - total : r.MW() - total / 2);
  for (size_t i = 0; i < n; ++i) {
    const std::string letter = str.substr(at[i], at[i + 1] - at[i]);
    if (letter == " ") continue;
    const float x = x0 + pre[i] + spacing * i;
    g.DrawText(one, letter.c_str(), IRECT(x, r.T, x + (pre[i + 1] - pre[i]) + 8, r.B));
  }
}

// Draws whatever the function draws; redrawn when the key function's answer changes.
class DrawFn : public IControl {
public:
  DrawFn(const IRECT& r, std::function<void(IGraphics&, const IRECT&)> draw, std::function<std::string()> key = nullptr)
  : IControl(r), mDraw(std::move(draw)), mKey(std::move(key)) { mIgnoreMouse = true; }
  void Draw(IGraphics& g) override { mDraw(g, mRECT); }
  bool IsDirty() override {
    if (mKey) { std::string k = mKey(); if (k != mLast) { mLast = std::move(k); return true; } }
    return IControl::IsDirty();
  }
private:
  std::function<void(IGraphics&, const IRECT&)> mDraw;
  std::function<std::string()> mKey;
  std::string mLast;
};

// The dice drawn on every randomize button.
inline void DrawDice(IGraphics& g, const IRECT& r, const IColor& c)
{
  const float s = std::min(r.W(), r.H());
  const IRECT d = r.GetCentredInside(s, s);
  g.DrawRoundRect(c, d.GetPadded(-s * 0.1f), s * 0.2f, nullptr, 2.f);
  const float dot = s * 0.085f;
  g.FillCircle(c, d.L + s * 0.325f, d.T + s * 0.325f, dot);
  g.FillCircle(c, d.MW(), d.MH(), dot);
  g.FillCircle(c, d.R - s * 0.325f, d.B - s * 0.325f, dot);
}

// A button with an action. Looks: outlined white, or dark when "on". Optional dice icon before the label.
class Button : public IControl {
public:
  Button(const IRECT& r, const char* label, std::function<void()> action, std::function<bool()> isOn = nullptr,
         float size = 17.f, bool dice = false, const IColor& border = kDark)
  : IControl(r), mLabel(label ? label : ""), mAction(std::move(action)), mIsOn(std::move(isOn)), mSize(size), mDice(dice), mBorder(border) {}
  void Draw(IGraphics& g) override {
    const bool on = mIsOn && mIsOn();
    g.FillRoundRect(on ? kDark : (mMouseIsOver ? IColor(255, 246, 244, 239) : kWhite), mRECT, 8.f);
    g.DrawRoundRect(on ? kDark : mBorder, mRECT.GetPadded(-1.f), 8.f, nullptr, 2.f);
    IRECT tr = mRECT;
    if (mDice) {
      const float s = std::min(22.f, mRECT.H() - 12.f);
      const IRECT ir = mLabel.empty() ? mRECT.GetCentredInside(s, s) : IRECT(mRECT.L + 12, mRECT.MH() - s / 2, mRECT.L + 12 + s, mRECT.MH() + s / 2);
      DrawDice(g, ir, on ? kWhite : kDark);
      tr.L = ir.R + 4;
    }
    if (!mLabel.empty()) g.DrawText(Fit(g, Txt(g, mSize, on ? kWhite : kDark, kSemi), mLabel.c_str(), tr.W() - 10), mLabel.c_str(), tr);
  }
  bool IsDirty() override { const bool on = mIsOn && mIsOn(); if (on != mWasOn) { mWasOn = on; return true; } return IControl::IsDirty(); }
  void OnMouseDown(float, float, const IMouseMod&) override { if (mAction) mAction(); SetDirty(false); }
  void OnMouseOver(float x, float y, const IMouseMod& m) override { IControl::OnMouseOver(x, y, m); SetDirty(false); }
  void OnMouseOut() override { IControl::OnMouseOut(); SetDirty(false); }
private:
  std::string mLabel; std::function<void()> mAction; std::function<bool()> mIsOn; float mSize; bool mDice; IColor mBorder; bool mWasOn = false;
};

// Knob bound to a parameter, in the MPC panel's two looks: Main (dark body, track and value arc around it, white
// pointer; arc from the left, or from noon for bipolar knobs) and Atten (white cap, coloured pointer, arc from noon).
// A knob an LFO reaches can show the modulation live (SetMod): a faint band for how far the LFOs reach, and a
// light dot riding the ring where they push it now (both 0..1 on the knob's travel).
using ModFn = std::function<bool(float& now, float& lo, float& hi)>;
inline const IColor kLiveBand(64, 18, 128, 111);
inline const IColor kLiveDot(255, 35, 40, 43);     // the dot's outline: dark, to stand out on coloured arcs too

class Knob : public IKnobControlBase {
public:
  enum class Style { Main, Centre, Atten };
  Knob* SetMod(ModFn fn) { mMod = std::move(fn); return this; }
  bool IsDirty() override {
    if (mMod) {
      float now = -1.f, lo = 0.f, hi = 0.f;
      if (!mMod(now, lo, hi)) now = lo = hi = -1.f;
      if (std::fabs(now - mShown[0]) > 0.0015f || std::fabs(lo - mShown[1]) > 0.0015f || std::fabs(hi - mShown[2]) > 0.0015f) {
        mShown[0] = now; mShown[1] = lo; mShown[2] = hi;
        return true;
      }
    }
    return IKnobControlBase::IsDirty();
  }
  Knob(const IRECT& r, int paramIdx, Style style, const IColor& arc = kDark)
  : IKnobControlBase(r, paramIdx, EDirection::Vertical, 2.0), mStyle(style), mArc(arc) {}
  void Draw(IGraphics& g) override {
    const float cx = mRECT.MW(), cy = mRECT.MH(), size = std::min(mRECT.W(), mRECT.H());
    const double v = GetValue();
    const float a = -135.f + 270.f * (float)v;
    const float ar = a * (float)M_PI / 180.f;
    if (mStyle == Style::Atten) {              // drawn in a 64 box
      const float s = size / 64.f, rr = 29 * s, sw = 5 * s;
      g.DrawArc(kTrack, cx, cy, rr, -135.f, 135.f, nullptr, sw);
      if (std::fabs(a) > 0.5f) g.DrawArc(mArc, cx, cy, rr, std::min(0.f, a), std::max(0.f, a), nullptr, sw);
      g.FillCircle(kWhite, cx, cy, 22 * s);
      g.DrawCircle(kDark, cx, cy, 22 * s, nullptr, 2.5f * s);
      g.DrawLine(mArc, cx + std::sin(ar) * 5 * s, cy - std::cos(ar) * 5 * s, cx + std::sin(ar) * 19 * s, cy - std::cos(ar) * 19 * s, nullptr, 4 * s);
      return;
    }
    const float s = size / 96.f, rr = 44 * s, sw = 7 * s;   // drawn in a 96 box
    g.DrawArc(kTrack, cx, cy, rr, -135.f, 135.f, nullptr, sw);
    float now = -1.f, lo = 0.f, hi = 0.f;
    const bool live = mMod && mMod(now, lo, hi);
    if (live && hi - lo > 0.002f) g.DrawArc(kLiveBand, cx, cy, rr, -135.f + 270.f * lo, -135.f + 270.f * hi, nullptr, sw + 5.f * s);
    if (mStyle == Style::Centre) { if (std::fabs(a) > 0.5f) g.DrawArc(mArc, cx, cy, rr, std::min(0.f, a), std::max(0.f, a), nullptr, sw); }
    else if (a > -134.5f) g.DrawArc(mArc, cx, cy, rr, -135.f, a, nullptr, sw);
    g.FillCircle(kDark, cx, cy, 35 * s);
    g.DrawLine(kWhite, cx + std::sin(ar) * 8 * s, cy - std::cos(ar) * 8 * s, cx + std::sin(ar) * 30 * s, cy - std::cos(ar) * 30 * s, nullptr, 5.5f * s);
    if (live) {
      const float an = (-135.f + 270.f * now) * (float)M_PI / 180.f, dr = std::max(5.5f, 7.f * s);
      g.FillCircle(kWhite, cx + std::sin(an) * rr, cy - std::cos(an) * rr, dr);
      g.DrawCircle(kLiveDot, cx + std::sin(an) * rr, cy - std::cos(an) * rr, dr, nullptr, 2.5f);
    }
  }
  void OnMouseDblClick(float, float, const IMouseMod&) override { SetValueToDefault(); }
private:
  Style mStyle; IColor mArc;
  ModFn mMod;
  float mShown[3] = { -2.f, -2.f, -2.f };
};

// One choice of an option parameter (model, voices, LFO shape, LFO mode): dark when chosen.
class OptionButton : public IControl {
public:
  using IconFn = std::function<void(IGraphics&, const IRECT&, const IColor&)>;
  OptionButton(const IRECT& r, int paramIdx, int option, const char* label, float size = 19.f, EAlign align = EAlign::Center, IconFn icon = nullptr)
  : IControl(r, paramIdx), mOption(option), mLabel(label ? label : ""), mSize(size), mAlign(align), mIcon(std::move(icon)) {}
  void Draw(IGraphics& g) override {
    const bool on = GetParam() && GetParam()->Int() == mOption;
    g.FillRoundRect(on ? kDark : (mMouseIsOver ? IColor(255, 246, 244, 239) : kWhite), mRECT, 7.f);
    g.DrawRoundRect(kDark, mRECT.GetPadded(-1.f), 7.f, nullptr, 2.f);
    const IColor fg = on ? kWhite : kDark;
    if (mIcon) mIcon(g, mRECT, fg);
    else g.DrawText(Fit(g, Txt(g, mSize, fg, kSemi, mAlign), mLabel.c_str(), mRECT.W() - (mAlign == EAlign::Near ? 24 : 6)), mLabel.c_str(), mAlign == EAlign::Near ? mRECT.GetPadded(-16.f, 0, 0, 0) : mRECT);
  }
  void OnMouseDown(float, float, const IMouseMod&) override {
    if (!GetParam()) return;
    SetValue(GetParam()->ToNormalized(mOption));
    SetDirty(true);
  }
  void OnMouseOver(float x, float y, const IMouseMod& m) override { IControl::OnMouseOver(x, y, m); SetDirty(false); }
  void OnMouseOut() override { IControl::OnMouseOut(); SetDirty(false); }
private:
  int mOption; std::string mLabel; float mSize; EAlign mAlign; IconFn mIcon;
};

// A list parameter: shows the choice, opens the list. Names can come from a function (the LFO destinations are
// named after the mode); otherwise the parameter's own.
class Dropdown : public IControl {
public:
  using NameFn = std::function<std::string(int)>;
  Dropdown(const IRECT& r, int paramIdx, NameFn name = nullptr, float size = 17.f) : IControl(r, paramIdx), mName(std::move(name)), mSize(size) {}
  void Draw(IGraphics& g) override {
    g.FillRoundRect(mMouseIsOver ? IColor(255, 246, 244, 239) : kWhite, mRECT, 8.f);
    g.DrawRoundRect(kDark, mRECT.GetPadded(-1.f), 8.f, nullptr, 2.f);
    const std::string s = Name(GetParam() ? GetParam()->Int() : 0);
    g.DrawText(Fit(g, Txt(g, mSize, kInk, kBold, EAlign::Near), s.c_str(), mRECT.W() - 36), s.c_str(), mRECT.GetPadded(-10.f, 0, -24.f, 0));
    const float x = mRECT.R - 16, y = mRECT.MH();
    g.FillTriangle(kDark, x - 6, y - 3, x + 6, y - 3, x, y + 4);
  }
  bool IsDirty() override {
    const std::string s = Name(GetParam() ? GetParam()->Int() : 0);
    if (s != mLast) { mLast = s; return true; }
    return IControl::IsDirty();
  }
  void OnMouseDown(float, float, const IMouseMod&) override {
    if (!GetParam()) return;
    mMenu.Clear();
    for (int i = 0; i < GetParam()->NDisplayTexts(); i++) {
      auto* it = mMenu.AddItem(Name(i).c_str());
      if (i == GetParam()->Int()) it->SetChecked(true);
    }
    GetUI()->CreatePopupMenu(*this, mMenu, mRECT);
  }
  void OnPopupMenuSelection(IPopupMenu* menu, int) override {
    if (menu && menu->GetChosenItemIdx() >= 0 && GetParam()) {
      SetValue(GetParam()->ToNormalized(menu->GetChosenItemIdx()));
      SetDirty(true);
    }
  }
  void OnMouseOver(float x, float y, const IMouseMod& m) override { IControl::OnMouseOver(x, y, m); SetDirty(false); }
  void OnMouseOut() override { IControl::OnMouseOut(); SetDirty(false); }
private:
  std::string Name(int i) const {
    if (mName) return mName(i);
    return GetParam() && i < GetParam()->NDisplayTexts() ? GetParam()->GetDisplayText(i) : "";
  }
  IPopupMenu mMenu;
  NameFn mName;
  float mSize;
  std::string mLast;
};

}} // namespace terrainplug::ui
