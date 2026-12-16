// Terrain - builds the panel (layout from the approved mockup, "Terrain panel mockups", in 1600-wide layout units)
// SPDX-License-Identifier: GPL-3.0-or-later
#include "BuildUI.h"
#include "Controls.h"
#include "als_licence_ui.h"
#include "../Terrain.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace terrainplug { namespace ui {

namespace {

// ---------------------------------------------------------------- LFO tags

// The module has no attenuverters: an LFO aimed at a knob reaches it unless its chip is switched off.
struct Mods { std::vector<int> lfos; bool on; };
Mods ModsFor(Terrain& p, int dest) {
  Mods m;
  for (int l = 0; l < kNumLfos; l++) if (p.GetParam(LfoParam(l, kLfoDest))->Int() == dest) m.lfos.push_back(l + 1);
  m.on = p.GetParam(DestOnParam(dest))->Bool();
  return m;
}
std::string ModsKey(Terrain& p, int dest) {
  const Mods m = ModsFor(p, dest);
  std::string k = m.on ? "+" : "-";
  for (int n : m.lfos) k += std::to_string(n) + ",";
  return k;
}

// One small square per LFO number: filled while the LFOs reach the control, grey when switched off (drawer bar).
float DrawSquares(IGraphics& g, const Mods& m, float x, float midY) {
  for (int n : m.lfos) {
    const IRECT sq(x, midY - 10, x + 18, midY + 10);
    if (m.on) g.FillRoundRect(kTeal, sq, 4.f);
    else g.DrawRoundRect(kGrey, sq.GetPadded(-0.75f), 4.f, nullptr, 1.5f);
    g.DrawText(Txt(g, 13.f, m.on ? kWhite : kGrey), std::to_string(n).c_str(), sq);
    x += 21;
  }
  return x;
}

void AddModTags(IGraphics* g, Terrain& p, const IRECT& r, int dest) {
  auto* c = new DrawFn(r, [&p, dest](IGraphics& gr, const IRECT& rr) {
    const Mods m = ModsFor(p, dest);
    if (m.lfos.empty()) return;
    const float w = 36 + 21.f * m.lfos.size();
    const float x = rr.MW() - w / 2;
    gr.DrawText(Txt(gr, 13.f, m.on ? kTeal : kGrey, kBold, EAlign::Near), "LFO", IRECT(x, rr.T, x + 34, rr.B));
    DrawSquares(gr, m, x + 33, rr.MH());
  }, [&p, dest]() { return ModsKey(p, dest); });
  c->SetTooltip("LFOs aimed here. Grey: switched off in the LFO bar.");
  g->AttachControl(c);
}

// The drawer bar's chips: one per destination with LFOs aimed at it. A click switches that destination's LFOs off or
// on (their settings stay); switched off, the chip and its squares are grey.
struct ChipBar : public IControl {
  Terrain& mP; std::vector<std::pair<int, IRECT>> mChips; std::string mLast;
  ChipBar(const IRECT& r, Terrain& p) : IControl(r), mP(p) {}
  void Draw(IGraphics& g) override {
    mChips.clear();
    float x = mRECT.L;
    int used = 0;
    const bool eu = mP.Euclidean();
    for (int d = DEST_X; d < DEST_LAST; d++) {
      const Mods m = ModsFor(mP, d);
      if (m.lfos.empty()) continue;
      used += (int)m.lfos.size();
      const IColor c = m.on ? kTeal : kGrey;
      const char* name = DestName(d, eu);
      IRECT b; const float tw = g.MeasureText(Txt(g, 16.f, c, kSemi, EAlign::Near), name, b);
      const float w = 12 + tw + 8 + 21.f * m.lfos.size() + 3;
      if (x + w > mRECT.R) break;
      const IRECT chip(x, mRECT.MH() - 16, x + w, mRECT.MH() + 16);
      if (!m.on) g.FillRoundRect(IColor(255, 226, 223, 216), chip, 6.f);
      g.DrawRoundRect(c, chip.GetPadded(-0.75f), 6.f, nullptr, 1.5f);
      g.DrawText(Txt(g, 16.f, c, kSemi, EAlign::Near), name, IRECT(x + 12, chip.T, x + 12 + tw + 4, chip.B));
      if (!m.on) g.DrawLine(c, x + 10, mRECT.MH() + 1, x + 14 + tw, mRECT.MH() + 1, nullptr, 1.5f);
      DrawSquares(g, m, x + 12 + tw + 8, mRECT.MH());
      mChips.push_back({ d, chip });
      x += w + 8;
    }
    char t[64]; snprintf(t, sizeof t, used ? "%d of %d LFOs in use \xC2\xB7 click a name to switch it off" : "%d of %d LFOs in use", used, kNumLfos);
    g.DrawText(Fit(g, Txt(g, 16.f, kInkDim, kRegular, EAlign::Near), t, std::max(40.f, mRECT.R - x - 6)), t, IRECT(x + 6, mRECT.T, mRECT.R, mRECT.B));
  }
  bool IsDirty() override {
    std::string k = mP.Euclidean() ? "e" : "d";
    for (int d = DEST_X; d < DEST_LAST; d++) k += ModsKey(mP, d) + "|";
    if (k != mLast) { mLast = k; return true; }
    return IControl::IsDirty();
  }
  void OnMouseDown(float x, float y, const IMouseMod&) override {
    for (auto& c : mChips) if (c.second.Contains(x, y)) {
      const int idx = DestOnParam(c.first);
      mP.SetParamFromUI(idx, mP.GetParam(idx)->Bool() ? 0. : 1.);
      SetDirty(false);
      return;
    }
  }
};

// ---------------------------------------------------------------- small builders

void AddValue(IGraphics* g, Terrain& p, const IRECT& r, int param, float size) {
  auto text = [&p, param]() { WDL_String s; p.GetParam(param)->GetDisplay(s); return std::string(s.Get()) + (p.Euclidean() ? "e" : "d"); };
  g->AttachControl(new DrawFn(r, [&p, param, size](IGraphics& gr, const IRECT& rr) {
    WDL_String s; p.GetParam(param)->GetDisplay(s);
    gr.DrawText(Fit(gr, Txt(gr, size, kTeal, kSemi), s.Get(), rr.W() - 2), s.Get(), rr);
  }, text));
}

void AddText(IGraphics* g, const IRECT& r, const char* s, float size, float spacing, const IColor& c = kInk,
             EAlign align = EAlign::Center, const char* font = kBold) {
  const std::string str(s);
  g->AttachControl(new DrawFn(r, [str, size, spacing, c, align, font](IGraphics& gr, const IRECT& rr) {
    if (spacing > 0) DrawSpaced(gr, Txt(gr, size, c, font, align), str.c_str(), rr, spacing);
    else gr.DrawText(Fit(gr, Txt(gr, size, c, font, align), str.c_str(), rr.W()), str.c_str(), rr);
  }));
}

// Text that follows the mode (and swing): text() gives it; redrawn when it changes.
void AddLive(IGraphics* g, const IRECT& r, std::function<std::string()> text, float size, float spacing, const IColor& c,
             const char* font = kBold, EAlign align = EAlign::Center) {
  g->AttachControl(new DrawFn(r, [text, size, spacing, c, font, align](IGraphics& gr, const IRECT& rr) {
    const std::string s = text();
    if (spacing > 0) DrawSpaced(gr, Txt(gr, size, c, font, align), s.c_str(), rr, spacing);
    else gr.DrawText(Fit(gr, Txt(gr, size, c, font, align), s.c_str(), rr.W()), s.c_str(), rr);
  }, text));
}

void DrawPill(IGraphics& gr, const IRECT& r, const char* name, const IColor& color, float size) {
  IText t = Txt(gr, size, kWhite, kBold, EAlign::Near);
  IRECT b; const float tw = gr.MeasureText(t, name, b) + strlen(name) * 2.f;
  const float pw = std::min(r.W(), tw + 24);
  const IRECT pill(r.MW() - pw / 2, r.T, r.MW() + pw / 2, r.B);
  gr.FillRoundRect(color, pill, 7.f);
  DrawSpaced(gr, Txt(gr, size, kWhite, kBold), name, pill.GetPadded(-8.f, 0, -8.f, 0), 2.f);
}

void AddCard(IGraphics* g, const IRECT& r) {
  g->AttachControl(new DrawFn(r, [](IGraphics& gr, const IRECT& rr) {
    gr.FillRoundRect(kCardBg, rr, 14.f);
    gr.DrawRoundRect(kCardEdge, rr.GetPadded(-0.5f), 14.f);
  }));
}

Button* AddDice(IGraphics* g, float x, float y, float s, std::function<void()> action, const char* tip) {
  auto* b = new Button(IRECT(x, y, x + s, y + s), "", std::move(action), nullptr, 17.f, true, kSoftLine);
  b->SetTooltip(tip);
  g->AttachControl(b);
  return b;
}

void AddSeg(IGraphics* g, float x, float y, float w, float h, int param, const std::vector<const char*>& labels, float size, const char* tip) {
  const float gap = 6, bw = (w - gap * (labels.size() - 1)) / labels.size();
  for (size_t i = 0; i < labels.size(); i++) {
    auto* b = new OptionButton(IRECT(x + i * (bw + gap), y, x + i * (bw + gap) + bw, y + h), param, (int)i, labels[i], size);
    if (tip) b->SetTooltip(tip);
    g->AttachControl(b);
  }
}

// LFO shape icons, in a 30 x 18 box.
void DrawShape(IGraphics& g, int shape, const IRECT& r, const IColor& c) {
  const float sx = 24.f / 30.f, sy = 16.f / 18.f, x0 = r.MW() - 12, y0 = r.MH() - 8;
  auto X = [&](float x) { return x0 + x * sx; };
  auto Y = [&](float y) { return y0 + y * sy; };
  g.PathClear();
  switch (shape) {
    case SHAPE_SINE:
      g.PathMoveTo(X(2), Y(9)); g.PathCubicBezierTo(X(6), Y(0), X(10), Y(0), X(15), Y(9));
      g.PathCubicBezierTo(X(20), Y(18), X(24), Y(18), X(28), Y(9)); break;
    case SHAPE_TRIANGLE:
      g.PathMoveTo(X(2), Y(13)); g.PathLineTo(X(9), Y(4)); g.PathLineTo(X(20), Y(15)); g.PathLineTo(X(28), Y(6)); break;
    case SHAPE_SQUARE:
      g.PathMoveTo(X(2), Y(14)); g.PathLineTo(X(2), Y(4)); g.PathLineTo(X(15), Y(4)); g.PathLineTo(X(15), Y(14));
      g.PathLineTo(X(28), Y(14)); g.PathLineTo(X(28), Y(4)); break;
    case SHAPE_SAW:
      g.PathMoveTo(X(2), Y(15)); g.PathLineTo(X(14), Y(3)); g.PathLineTo(X(14), Y(15)); g.PathLineTo(X(26), Y(3)); g.PathLineTo(X(26), Y(15)); break;
    default:
      g.PathMoveTo(X(2), Y(12)); g.PathLineTo(X(8), Y(12)); g.PathLineTo(X(8), Y(5)); g.PathLineTo(X(14), Y(5));
      g.PathLineTo(X(14), Y(14)); g.PathLineTo(X(20), Y(14)); g.PathLineTo(X(20), Y(8)); g.PathLineTo(X(28), Y(8));
  }
  IStrokeOptions o; o.mJoinOption = ELineJoin::Round;
  g.PathStroke(c, 2.2f, o);
}

// The dot riding the chosen shape button's wave: where that LFO is now.
class LfoDot : public IControl {
public:
  LfoDot(const IRECT& r, Terrain& p, int lfo, float sw) : IControl(r), mP(p), mLfo(lfo), mSw(sw) { SetIgnoreMouse(true); }
  void Draw(IGraphics& g) override {
    float phase, value;
    if (!mP.LfoShown(mLfo, phase, value)) return;
    const int s = mP.GetParam(LfoParam(mLfo, kLfoShape))->Int();
    const IRECT b(mRECT.L + s * (mSw + 4), mRECT.T, mRECT.L + s * (mSw + 4) + mSw, mRECT.B);
    const float x0 = b.MW() - 12, y0 = b.MH() - 8, sx = 24.f / 30.f, sy = 16.f / 18.f;
    const float px = s == SHAPE_SAW ? 2.f + 12.f * phase : 2.f + 26.f * phase;
    const float py = 9.f - (s == SHAPE_SINE ? 6.75f : 5.f) * std::max(-1.f, std::min(1.f, value));
    g.FillCircle(IColor(255, 127, 224, 204), x0 + px * sx, y0 + py * sy, 3.6f);
  }
  bool IsDirty() override {
    float phase = -1.f, value = 0.f;
    if (!mP.LfoShown(mLfo, phase, value)) phase = -1.f;
    const int s = mP.GetParam(LfoParam(mLfo, kLfoShape))->Int();
    if (std::fabs(phase - mWas[0]) > 0.002f || std::fabs(value - mWas[1]) > 0.002f || s != mWasShape) {
      mWas[0] = phase; mWas[1] = value; mWasShape = s;
      return true;
    }
    return false;
  }
private:
  Terrain& mP; int mLfo; float mSw; float mWas[2] = { -2.f, -2.f }; int mWasShape = -1;
};

// The big round RESET button: held while the mouse is down (the module's button).
struct ResetButton : public IControl {
  bool mDown = false;
  ResetButton(const IRECT& r) : IControl(r, kResetButton) {}
  void Draw(IGraphics& g) override {
    const float cx = mRECT.MW(), cy = mRECT.MH(), rr = std::min(mRECT.W(), mRECT.H()) / 2 - 2;
    g.FillCircle(mDown ? kDark : (mMouseIsOver ? IColor(255, 246, 244, 239) : kWhite), cx, cy, rr);
    g.DrawCircle(kDark, cx, cy, rr, nullptr, 3.f);
    DrawSpaced(g, Txt(g, 20.f, mDown ? kWhite : kInk), "RESET", mRECT, 2.f);
  }
  void OnMouseDown(float, float, const IMouseMod&) override { mDown = true; SetValue(1.); SetDirty(true); }
  void OnMouseUp(float, float, const IMouseMod&) override { mDown = false; SetValue(0.); SetDirty(true); }
  void OnMouseOver(float x, float y, const IMouseMod& m) override { IControl::OnMouseOver(x, y, m); SetDirty(false); }
  void OnMouseOut() override { IControl::OnMouseOut(); SetDirty(false); }
};

// The name plate's ornament: contour lines, as on a topographic map.
void DrawContours(IGraphics& g, const IRECT& r) {
  const float cx = r.L + r.W() * 0.62f, cy = r.T + r.H() * 0.55f;
  const IColor c(46, 15, 106, 95);
  for (int i = 1; i <= 8; i++) {
    g.PathClear();
    for (int k = 0; k <= 72; k++) {
      const float a = 6.2831853f * k / 72;
      const float rad = i * 17.f * (1 + 0.16f * std::sin(3 * a + i * 0.7f) + 0.08f * std::cos(5 * a));
      const float x = cx + rad * 1.5f * std::cos(a), y = cy + rad * std::sin(a);
      if (k == 0) g.PathMoveTo(x, y); else g.PathLineTo(x, y);
    }
    g.PathStroke(c, 1.6f);
  }
}

// ---------------------------------------------------------------- the pattern view

// The map (Drums: the 5 x 5 grid of patterns and where X and Y are) or the loops' sizes (Euclidean), and the
// pattern of each output: hits (light), accents (dark) and the step playing now.
class PatternView : public IControl {
public:
  PatternView(const IRECT& r, Terrain& p) : IControl(r), mP(p) { SetIgnoreMouse(true); }

  void Draw(IGraphics& g) override {
    const bool eu = mP.Euclidean();
    const uint8_t knobs[3] = { mP.Value(DEST_X), mP.Value(DEST_Y), mP.Value(DEST_CHAOS) };
    const uint8_t dens[3] = { mP.Value(DEST_FILL_BD), mP.Value(DEST_FILL_SD), mP.Value(DEST_FILL_HH) };
    const float x = mRECT.L, y = mRECT.T;
    if (eu) {
      DrawSpaced(g, Txt(g, 15.f, kInkDim), "LOOPS", IRECT(x + 16, y + 6, x + 164, y + 30), 2.f);
      for (int i = 0; i < 3; i++) {
        char t[32]; snprintf(t, sizeof t, "%d in %d", EuclideanHits(knobs[i], dens[i]), EuclideanLength(knobs[i]));
        const IRECT row(x + 16, y + 38 + i * 40, x + 164, y + 66 + i * 40);
        g.DrawText(Txt(g, 17.f, kPart[i], kBold, EAlign::Near), kPartNames[i], IRECT(row.L + 18, row.T, row.L + 54, row.B));
        g.DrawText(Txt(g, 17.f, kInk, kSemi, EAlign::Near), t, IRECT(row.L + 56, row.T, row.R, row.B));
      }
      g.DrawText(Txt(g, 13.f, kInkSoft, kSemi), "sixteenths", IRECT(x + 16, y + 146, x + 164, y + 166));
    } else {
      DrawMap(g, IRECT(x + 16, y + 16, x + 164, y + 164), knobs[0], knobs[1]);
    }
    const float gx = x + 248, cw = 21.f;
    g.DrawText(Txt(g, 13.f, kInkSoft, kSemi, EAlign::Near), eu ? "each loop from its start \xC2\xB7 shaded steps fall on the beat"
                                                           : "one bar \xC2\xB7 shaded steps fall on the beat",
               IRECT(gx, y + 4, gx + 420, y + 24));
    const char* legend = eu ? "accent = first step of each loop" : "dark: accent \xC2\xB7 light: hit";
    g.DrawText(Txt(g, 13.f, kInkSoft, kSemi, EAlign::Far), legend, IRECT(mRECT.R - 300, y + 4, mRECT.R - 16, y + 24));
    const bool running = mP.Running();
    const int step = mP.ShownStep();
    for (int i = 0; i < 3; i++) {
      const float ly = y + 34 + i * 46;
      const IRECT tag(x + 188, ly + 4, x + 232, ly + 32);
      g.FillRoundRect(kPart[i], tag, 6.f);
      g.DrawText(Txt(g, 15.f, kWhite), kPartNames[i], tag);
      uint8_t steps[32] = {};
      const int len = Preview(eu, knobs, dens, i, steps);
      int play = -1;
      if (running) play = eu ? (mP.ShownEuclideanStep(i) >= 0 ? mP.ShownEuclideanStep(i) % len : -1) : step;
      for (int st = 0; st < 32; st++) {
        const IRECT c(gx + st * cw, ly, gx + st * cw + cw - 3, ly + 36);
        const bool outside = st >= len;
        const int v = outside ? 0 : steps[st];
        const bool beat = st % (eu ? 4 : 8) == 0;
        if (v == 2) g.FillRoundRect(kPart[i], c, 4.f);
        else if (v == 1) g.FillRoundRect(kPartTint[i], c, 4.f);
        else {
          g.FillRoundRect(outside ? kStepOut : (beat ? kStepBeat : kStepOff), c, 4.f);
          g.DrawRoundRect(kStepLine, c.GetPadded(-0.5f), 4.f);
        }
        if (st == play) g.DrawRoundRect(kDark, c.GetPadded(1.5f), 5.f, nullptr, 2.5f);
      }
    }
  }

  bool IsDirty() override {
    char k[96];
    snprintf(k, sizeof k, "%d%d|%d,%d,%d,%d,%d,%d|%d|%d,%d,%d", mP.Euclidean(), mP.Running(), mP.Value(1), mP.Value(2), mP.Value(3),
             mP.Value(4), mP.Value(5), mP.Value(6), mP.ShownStep(), mP.ShownEuclideanStep(0), mP.ShownEuclideanStep(1), mP.ShownEuclideanStep(2));
    if (mLast != k) { mLast = k; return true; }
    return IControl::IsDirty();
  }

private:
  void DrawMap(IGraphics& g, const IRECT& r, uint8_t mx, uint8_t my) {
    g.FillRoundRect(kWhite, r, 7.f);
    g.DrawRoundRect(IColor(255, 216, 212, 202), r.GetPadded(-0.5f), 7.f);
    const float s = r.W() / 100.f;
    auto X = [&](float v) { return r.L + v * s; };
    auto Y = [&](float v) { return r.T + v * s; };
    for (int i = 0; i < 5; i++) {
      const float p = 10 + 20.f * i;
      g.DrawLine(IColor(255, 228, 224, 215), X(p), Y(10), X(p), Y(90));
      g.DrawLine(IColor(255, 228, 224, 215), X(10), Y(p), X(90), Y(p));
    }
    for (int i = 0; i < 5; i++) for (int j = 0; j < 5; j++) g.FillCircle(IColor(255, 185, 181, 171), X(10 + 20.f * i), Y(10 + 20.f * j), 2.4f * s);
    const float px = X(10 + 80.f * mx / 255.f), py = Y(10 + 80.f * my / 255.f);
    g.FillCircle(IColor(46, 18, 128, 111), px, py, 7.f * s);
    g.FillCircle(kDark, px, py, 4.2f * s);
    g.DrawCircle(kWhite, px, py, 4.2f * s, nullptr, 1.6f * s);
  }
  Terrain& mP;
  std::string mLast;
};

// Over the map (Drums only): click or drag to set MAP X and MAP Y together, double-click for their defaults.
// One host gesture per drag, so automation records it; the knobs follow.
class MapPad : public IControl {
public:
  MapPad(const IRECT& r, Terrain& p) : IControl(r), mP(p) {}

  void Draw(IGraphics&) override {}

  bool IsDirty() override {
    const bool eu = mP.Euclidean();
    if (eu != mEu) { mEu = eu; SetTooltip(eu ? nullptr : "Drag the dot to move across the map (double-click: back to the middle)"); }
    return false;
  }

  void OnMouseDown(float x, float y, const IMouseMod&) override {
    if (mP.Euclidean()) return;
    mDragging = true;
    mP.BeginInformHostOfParamChangeFromUI(kMapX);
    mP.BeginInformHostOfParamChangeFromUI(kMapY);
    MoveTo(x, y);
  }
  void OnMouseDrag(float x, float y, float, float, const IMouseMod&) override { if (mDragging) MoveTo(x, y); }
  void OnMouseUp(float, float, const IMouseMod&) override {
    if (!mDragging) return;
    mDragging = false;
    mP.EndInformHostOfParamChangeFromUI(kMapX);
    mP.EndInformHostOfParamChangeFromUI(kMapY);
  }
  void OnMouseDblClick(float, float, const IMouseMod&) override {
    if (mP.Euclidean()) return;
    for (int idx : { kMapX, kMapY }) mP.SetParamFromUI(idx, mP.GetParam(idx)->GetDefault());
  }

private:
  // The map is drawn 0..100 units across mRECT; the dot sits at 10 + 80 * value / 100.
  void MoveTo(float x, float y) {
    const float s = mRECT.W() / 100.f;
    auto val = [](float u) { return std::clamp((u - 10.f) / 80.f, 0.f, 1.f) * 100.; };
    Set(kMapX, val((x - mRECT.L) / s));
    Set(kMapY, val((y - mRECT.T) / s));
  }
  void Set(int idx, double v) {
    const double n = mP.GetParam(idx)->ToNormalized(v);
    mP.SetParameterValue(idx, n);
    mP.SendParameterValueFromDelegate(idx, n, true);
  }
  Terrain& mP;
  bool mEu = true, mDragging = false;
};

const char* const kDrawerGroup = "drawer";

}  // namespace

void ShowDrawer(IGraphics* g, bool open)
{
  g->ForControlInGroup(kDrawerGroup, [open](IControl* c) { c->Hide(!open); });
  g->SetAllControlsDirty();
}

void BuildUI(IGraphics* g, Terrain& p)
{
  g->LoadFont(kRegular, FONT_REGULAR_FN);
  g->LoadFont(kSemi, FONT_SEMIBOLD_FN);
  g->LoadFont(kBold, FONT_BOLD_FN);
  g->LoadFont(DEFAULT_FONT, FONT_REGULAR_FN);   // anything that falls back to the default font gets a loaded one
  g->EnableMouseOver(true);
  g->EnableTooltips(true);
  // The background covers the open drawer too (AttachPanelBackground would only cover the window as first opened).
  g->AttachControl(new DrawFn(IRECT(0, 0, PLUG_WIDTH, Terrain::kHeightOpen), [](IGraphics& gr, const IRECT& r) {
    gr.FillRect(kBg, r);
    const IRECT top(r.L, r.T, r.R, r.T + Terrain::kHeightClosed);
    gr.PathRect(top);
    IPattern pat = IPattern::CreateLinearGradient(top, EDirection::Vertical, { IColorStop(kBgTop, 0.f), IColorStop(kBg, 1.f) });
    gr.PathFill(pat);
  }));

  // ---- top bar
  AddText(g, IRECT(20, 16, 400, 64), "ALITTLESOUND", 16.f, 2.f, kInkDim, EAlign::Near, kSemi);
  AddText(g, IRECT(1000, 16, 1118, 64), "WINDOW", 15.f, 2.f, kInkDim, EAlign::Far);
  for (int i = 0; i < 4; i++) {
    const float s = kScales[i];
    g->AttachControl(new Button(IRECT(1134 + i * 70, 21, 1198 + i * 70, 59), kScaleNames[i], [&p, s]() { p.SetScale(s); },
                                [&p, s]() { return std::fabs(p.Scale() - s) < 0.01f; }));
  }
  auto* all = new Button(IRECT(1424, 21, 1584, 59), "Randomize all", [&p]() { p.RandomizeAll(); }, nullptr, 17.f, true);
  all->SetTooltip("A new groove: the map, chaos, the fills, the mode (Euclidean one time in six), swing and all eight LFOs");
  g->AttachControl(all);

  // ---- left rail: RESET, the clock, the name plate
  AddCard(g, IRECT(16, 76, 320, 528));
  AddText(g, IRECT(16, 82, 320, 108), "RESET", 21.f, 2.f);
  AddText(g, IRECT(16, 110, 320, 130), "back to step 1, no notes", 15.f, 0.f, kInkSoft, EAlign::Center, kSemi);
  g->AttachControl(new ResetButton(IRECT(108, 140, 228, 260)))->SetTooltip("Reset: the pattern starts again from its first step");
  AddModTags(g, p, IRECT(16, 262, 320, 286), DEST_RESET);
  AddText(g, IRECT(36, 296, 112, 328), "CLOCK", 15.f, 2.f, kInkDim, EAlign::Near);
  AddSeg(g, 112, 294, 188, 34, kClock, { "DAW", "FREE" }, 16.f, "DAW: in time with the song while it plays. FREE: runs on its own, at the Tempo knob's speed");
  AddText(g, IRECT(36, 352, 112, 376), "TEMPO", 15.f, 2.f, kInkDim, EAlign::Near);
  g->AttachControl(new Knob(IRECT(122, 342, 186, 406), kTempo, Knob::Style::Main, kArc))->SetTooltip("Tempo of the FREE clock");
  // faded while the DAW sets the tempo
  g->AttachControl(new DrawFn(IRECT(120, 340, 188, 408), [&p](IGraphics& gr, const IRECT& r) {
    if (p.GetParam(kClock)->Int() == 0) gr.FillCircle(IColor(150, 250, 249, 246), r.MW(), r.MH(), r.W() / 2);
  }, [&p]() { return std::to_string(p.GetParam(kClock)->Int()); }));
  AddLive(g, IRECT(194, 360, 316, 386), [&p]() {
    if (p.GetParam(kClock)->Int() == 0) {
      char t[32]; snprintf(t, sizeof t, "DAW \xC2\xB7 %.0f BPM", p.HostTempo());
      return std::string(t);
    }
    WDL_String s; p.GetParam(kTempo)->GetDisplay(s);
    return std::string(s.Get()) + " BPM";
  }, 17.f, 0.f, kTeal, kSemi, EAlign::Near);
  AddText(g, IRECT(36, 428, 112, 452), "SPEED", 15.f, 2.f, kInkDim, EAlign::Near);
  AddSeg(g, 112, 422, 188, 34, kSpeed, { kSpeedNames[0], kSpeedNames[1], kSpeedNames[2] }, 16.f, "How fast the pattern goes: one bar at 1\xC3\x97");
  AddText(g, IRECT(36, 464, 304, 488), "one pattern = one bar at 1\xC3\x97", 14.f, 0.f, kInkSoft, EAlign::Near, kSemi);

  AddCard(g, IRECT(16, 540, 320, 720));
  g->AttachControl(new DrawFn(IRECT(17, 541, 319, 719), [](IGraphics& gr, const IRECT& r) { DrawContours(gr, r); }));
  AddText(g, IRECT(16, 572, 320, 636), "TERRAIN", 48.f, 9.f);
  AddText(g, IRECT(16, 640, 320, 664), "TOPOGRAPHIC DRUMS", 15.f, 3.f, kTeal, EAlign::Center, kSemi);

  // ---- the six knobs: map X, Y, chaos and the three fills (Euclidean: three loop lengths and their fills)
  for (int k = 0; k < 6; k++) {
    const float x = 332 + 316.f * (k % 3), y = k < 3 ? 76.f : 308.f;
    AddCard(g, IRECT(x, y, x + 304, y + 220));
    const int part = k % 3;
    // the name: the knob's job in this mode, in its output's colour where the module colours it
    g->AttachControl(new DrawFn(IRECT(x, y + 8, x + 304, y + 36), [&p, k, part](IGraphics& gr, const IRECT& r) {
      const bool eu = p.Euclidean();
      if (k >= 3 || eu) {
        char t[24]; snprintf(t, sizeof t, "%s %s", k >= 3 ? "FILL" : "LENGTH", kPartNames[part]);
        DrawPill(gr, r, t, kPart[part], 20.f);
      } else {
        const char* t = k == 0 ? "MAP X" : (k == 1 ? "MAP Y" : (p.GetParam(kSwing)->Bool() ? "SWING" : "CHAOS"));
        DrawSpaced(gr, Txt(gr, 21.f, kInk), t, r, 2.f);
      }
    }, [&p]() { return std::to_string(p.Euclidean()) + std::to_string(p.GetParam(kSwing)->Bool()); }));
    AddLive(g, IRECT(x, y + 37, x + 304, y + 57), [&p, k]() -> std::string {
      const bool eu = p.Euclidean();
      static const char* const kDrums[3] = { "kick", "snare", "hat" };
      if (k >= 3) return eu ? "hits spread evenly" : std::string("how many ") + kDrums[k - 3] + " hits";
      if (eu) return std::string("steps in the ") + kDrums[k] + " loop";
      if (k < 2) return "move across the map";
      return p.GetParam(kSwing)->Bool() ? "swing amount (no chaos while Swing is on)" : "random variation, new each bar";
    }, 15.f, 0.f, kInkSoft, kSemi);
    auto* kn = new Knob(IRECT(x + 100, y + 64, x + 204, y + 168), kMapX + k, Knob::Style::Main, kArc);
    const int dest = KnobDest(kMapX + k);
    kn->SetMod([&p, dest](float& n, float& lo, float& hi) { return p.ModShown(dest, n, lo, hi); });
    g->AttachControl(kn);
    AddValue(g, p, IRECT(x + 82, y + 168, x + 222, y + 194), kMapX + k, 19.f);
    AddModTags(g, p, IRECT(x, y + 194, x + 304, y + 216), dest);
  }

  // ---- mode, swing, note length
  {
    const float x = 1280, y = 76;
    AddCard(g, IRECT(x, y, x + 304, y + 220));
    AddText(g, IRECT(x, y + 6, x + 304, y + 34), "MODE", 21.f, 2.f);
    AddSeg(g, x + 16, y + 42, 272, 38, kMode, { "DRUMS", "EUCLIDEAN" }, 16.f,
           "Drums: patterns from the map. Euclidean: three loops, each with its length and evenly spread hits");
    AddLive(g, IRECT(x + 20, y + 92, x + 118, y + 126), [&p]() { return std::string("SWING"); }, 15.f, 2.f, kInkDim, kBold, EAlign::Near);
    AddSeg(g, x + 120, y + 92, 168, 34, kSwing, { "OFF", "ON" }, 15.f, "Swing: the second sixteenth of each eighth comes late (Drums mode)");
    AddText(g, IRECT(x + 20, y + 138, x + 118, y + 172), "NOTES", 15.f, 2.f, kInkDim, EAlign::Near);
    AddSeg(g, x + 120, y + 138, 168, 34, kNotes, { "SHORT", "GATE" }, 15.f, "Short: 10 ms notes. Gate: each note lasts a step");
    AddLive(g, IRECT(x, y + 178, x + 304, y + 200), [&p]() {
      return std::string(p.Euclidean() ? "swing works in Drums mode only" : "swing uses Chaos as the amount");
    }, 14.f, 0.f, kInkSoft, kSemi);
  }

  // ---- MIDI out: a note and channel per output, the velocities, and the reset channel
  {
    const float x = 1280, y = 308;
    AddCard(g, IRECT(x, y, x + 304, y + 412));
    AddText(g, IRECT(x, y + 6, x + 304, y + 34), "MIDI OUT", 21.f, 2.f);
    AddText(g, IRECT(x + 70, y + 40, x + 190, y + 60), "NOTE", 13.f, 1.5f, kInkDim);
    AddText(g, IRECT(x + 198, y + 40, x + 288, y + 60), "CHANNEL", 13.f, 1.5f, kInkDim);
    for (int i = 0; i < kNumParts; i++) {
      const float yy = y + 66 + i * 46;
      g->AttachControl(new DrawFn(IRECT(x + 16, yy + 5, x + 62, yy + 33), [i](IGraphics& gr, const IRECT& r) {
        gr.FillRoundRect(kPart[i], r, 6.f);
        gr.DrawText(Txt(gr, 16.f, kWhite), kPartNames[i], r);
      }));
      auto* nd = new Dropdown(IRECT(x + 70, yy, x + 190, yy + 38), NoteParam(i), nullptr, 16.f);
      nd->SetTooltip("The note this output plays");
      g->AttachControl(nd);
      auto* cd = new Dropdown(IRECT(x + 198, yy, x + 288, yy + 38), ChanParam(i), nullptr, 16.f);
      cd->SetTooltip("Its MIDI channel");
      g->AttachControl(cd);
    }
    AddText(g, IRECT(x, y + 204, x + 304, y + 228), "VELOCITY", 15.f, 2.f, kInkDim);
    g->AttachControl(new Knob(IRECT(x + 54, y + 236, x + 118, y + 300), kVelNormal, Knob::Style::Main, kArc));
    g->AttachControl(new Knob(IRECT(x + 186, y + 236, x + 250, y + 300), kVelAccent, Knob::Style::Main, kRed));
    AddText(g, IRECT(x + 31, y + 300, x + 141, y + 318), "NORMAL", 13.f, 1.f, kInkDim);
    AddText(g, IRECT(x + 163, y + 300, x + 273, y + 318), "ACCENT", 13.f, 1.f, kInkDim);
    AddValue(g, p, IRECT(x + 31, y + 316, x + 141, y + 338), kVelNormal, 16.f);
    AddValue(g, p, IRECT(x + 163, y + 316, x + 273, y + 338), kVelAccent, 16.f);
    AddText(g, IRECT(x + 20, y + 354, x + 148, y + 392), "RESET FROM", 15.f, 1.5f, kInkDim, EAlign::Near);
    auto* rd = new Dropdown(IRECT(x + 150, y + 354, x + 288, y + 392), kResetFrom, nullptr, 16.f);
    rd->SetTooltip("MIDI notes on this channel reset the pattern (and aren't passed on)");
    g->AttachControl(rd);
  }

  // ---- the pattern
  AddCard(g, IRECT(332, 540, 1268, 720));
  g->AttachControl(new PatternView(IRECT(332, 540, 1268, 720), p));
  g->AttachControl(new MapPad(IRECT(332 + 16, 540 + 16, 332 + 164, 540 + 164), p));   // the map's square in PatternView

  // ---- LFO drawer: a bar that is always there, and the eight LFOs below it when open
  const float by = 732;
  g->AttachControl(new DrawFn(IRECT(16, by, 1584, Terrain::kHeightOpen - 16), [&p](IGraphics& gr, const IRECT& r) {
    const IRECT box(r.L, r.T, r.R, p.DrawerOpen() ? r.B : r.T + 58);
    gr.FillRoundRect(kPanel, box, 14.f);
    gr.DrawRoundRect(kPanelLine, box.GetPadded(-0.5f), 14.f);
  }, [&p]() { return std::string(p.DrawerOpen() ? "open" : "closed"); }));

  struct DrawerButton : public IControl {
    Terrain& mP; bool mWas = false;
    DrawerButton(const IRECT& r, Terrain& p) : IControl(r), mP(p) {}
    void Draw(IGraphics& g) override {
      g.FillRoundRect(kDark, mRECT, 8.f);
      const float x = mRECT.L + 22, y = mRECT.MH(), d = mP.DrawerOpen() ? 1.f : -1.f;
      g.DrawLine(kWhite, x - 5, y - 3 * d, x, y + 3 * d, nullptr, 2.5f);
      g.DrawLine(kWhite, x, y + 3 * d, x + 5, y - 3 * d, nullptr, 2.5f);
      DrawSpaced(g, Txt(g, 18.f, kWhite, kBold, EAlign::Near), "LFOs", IRECT(mRECT.L + 38, mRECT.T, mRECT.R, mRECT.B), 2.f);
    }
    bool IsDirty() override { if (mP.DrawerOpen() != mWas) { mWas = mP.DrawerOpen(); return true; } return IControl::IsDirty(); }
    void OnMouseDown(float, float, const IMouseMod&) override { mP.SetDrawerOpen(!mP.DrawerOpen()); }
  };
  auto* db = new DrawerButton(IRECT(30, by + 9, 140, by + 49), p);
  db->SetTooltip("Show or hide the eight LFOs");
  g->AttachControl(db);
  g->AttachControl(new ChipBar(IRECT(154, by + 4, 1366, by + 54), p))->SetTooltip("Click a name to switch its LFOs off or on");
  auto* rl = new Button(IRECT(1380, by + 9, 1570, by + 49), "Randomize LFOs", [&p]() { p.RandomizeLfos(); }, nullptr, 17.f, true, kSoftLine);
  rl->SetTooltip("New random settings for all eight LFOs");
  g->AttachControl(rl);

  for (int l = 0; l < kNumLfos; l++) {
    const float cw = 186, x0 = 28 + 194.f * l, y0 = by + 66, L = x0 + 10, R = x0 + cw - 10;
    const int first = g->NControls();
    g->AttachControl(new DrawFn(IRECT(x0, y0, x0 + cw, y0 + 290), [](IGraphics& gr, const IRECT& r) {
      gr.FillRoundRect(kCard, r, 10.f);
      gr.DrawRoundRect(kCardLine, r.GetPadded(-0.5f), 10.f);
    }));
    char nm[8]; snprintf(nm, sizeof nm, "LFO %d", l + 1);
    AddText(g, IRECT(L, y0 + 6, R - 36, y0 + 38), nm, 20.f, 2.f, kInk, EAlign::Near);
    AddDice(g, R - 32, y0 + 8, 32, [&p, l]() { p.RandomizeLfo(l); }, "Randomize this LFO");
    g->AttachControl(new Dropdown(IRECT(L, y0 + 46, R, y0 + 82), LfoParam(l, kLfoDest),
                                  [&p](int i) { return std::string(DestName(i, p.Euclidean())); }, 16.f));
    const float sw = (R - L - 16) / 5.f;
    for (int s = 0; s < SHAPE_LAST; s++) {
      auto* b = new OptionButton(IRECT(L + s * (sw + 4), y0 + 90, L + s * (sw + 4) + sw, y0 + 120), LfoParam(l, kLfoShape), s, "", 15.f,
                                 EAlign::Center, [s](IGraphics& gr, const IRECT& r, const IColor& c) { DrawShape(gr, s, r, c); });
      b->SetTooltip(kShapeNames[s]);
      g->AttachControl(b);
    }
    g->AttachControl(new LfoDot(IRECT(L, y0 + 90, R, y0 + 120), p, l, sw));
    AddSeg(g, L, y0 + 128, R - L, 30, LfoParam(l, kLfoMode), { "FREE", "SYNC" }, 14.f, nullptr);
    g->AttachControl(new DrawFn(IRECT(x0, y0 + 160, x0 + cw, y0 + 182), [&p, l](IGraphics& gr, const IRECT& r) {
      if (p.GetParam(LfoParam(l, kLfoDest))->Int() != DEST_RESET) return;
      gr.DrawText(Fit(gr, Txt(gr, 13.f, kInkSoft, kSemi), "resets each time it rises", r.W() - 8), "resets each time it rises", r);
    }, [&p, l]() { return std::to_string(p.GetParam(LfoParam(l, kLfoDest))->Int()); }));
    const float k1 = x0 + 51, k2 = x0 + 135;
    g->AttachControl(new Knob(IRECT(k1 - 29, y0 + 186, k1 + 29, y0 + 244), LfoParam(l, kLfoSpeed), Knob::Style::Main, kArc));
    g->AttachControl(new Knob(IRECT(k2 - 29, y0 + 186, k2 + 29, y0 + 244), LfoParam(l, kLfoAmount), Knob::Style::Main, kRed));
    AddLive(g, IRECT(k1 - 46, y0 + 244, k1 + 46, y0 + 262), [&p, l]() { return std::string(SpeedCaption(p.GetParam(LfoParam(l, kLfoMode))->Int())); },
            13.f, 1.f, kInk);
    AddText(g, IRECT(k2 - 46, y0 + 244, k2 + 46, y0 + 262), "AMOUNT", 13.f, 1.f);
    AddValue(g, p, IRECT(k1 - 46, y0 + 262, k1 + 46, y0 + 282), LfoParam(l, kLfoSpeed), 14.f);
    AddValue(g, p, IRECT(k2 - 46, y0 + 262, k2 + 46, y0 + 282), LfoParam(l, kLfoAmount), 14.f);
    for (int i = first; i < g->NControls(); i++) g->GetControl(i)->SetGroup(kDrawerGroup);
  }


  // Licence: the TERRAIN name plate opens the licence panel; "DEMO" under TOPOGRAPHIC DRUMS, in the name plate (only
  // the contour lines are drawn there) until a key is entered. Last, so the panel covers everything.
  als::LicenceStyle ls { kInk, kInkDim, kCard, kCardLine, kTeal, kWhite };
  ls.regular = kRegular; ls.bold = kBold;
  als::AttachLicenceUI(g, p.Licence(), "Terrain", IRECT(30, 576, 306, 632), IRECT(133, 676, 203, 704), ls);

  ShowDrawer(g, p.DrawerOpen());
}

}} // namespace terrainplug::ui
