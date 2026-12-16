// Copyright (c) 2026 alittlesound studios LLC.
// Released in this repository under the GNU GPL, version 3 or later (see LICENSE). SPDX-License-Identifier: GPL-3.0-or-later
//
// The licence panel, shared by every plug-in (IGraphics). Call AttachLicenceUI() at the END of the plug-in's
// BuildUI, so the panel sits above everything:
//   - the plug-in's logo becomes clickable (a soft highlight on hover) and opens the panel;
//   - while it's a demo, a small "DEMO" tag sits next to the logo;
//   - the panel shows the status, a box to type or paste the key, and "Deactivate this computer" once licensed.
#pragma once

#include <algorithm>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "IControl.h"
#include "als_licence.h"

namespace als {

using namespace iplug;
using namespace iplug::igraphics;

struct LicenceStyle {
  IColor ink, inkDim;          // text
  IColor card, cardLine;       // the panel
  IColor accent, accentText;   // the main button and the DEMO tag
  IColor scrim = IColor(150, 0, 0, 0);
  const char* regular = "Regular";
  const char* bold = "Bold";
  std::string buyUrl;          // shown as "Buy" while it's a demo, when set
};

namespace detail {
inline IText T(float size, const IColor& c, const char* font, EAlign a = EAlign::Near) {
  return IText(size, c, font, a, EVAlign::Middle);
}

// Word-wraps `s` into lines no wider than `w`.
inline std::vector<std::string> Wrap(IGraphics& g, const IText& t, const std::string& s, float w) {
  std::vector<std::string> lines;
  std::string line, word;
  IRECT b;
  auto flush = [&] { if (!line.empty()) lines.push_back(line); line.clear(); };
  for (size_t i = 0; i <= s.size(); i++) {
    if (i == s.size() || s[i] == ' ') {
      const std::string trial = line.empty() ? word : line + " " + word;
      if (!line.empty() && g.MeasureText(t, trial.c_str(), b) > w) { flush(); line = word; }
      else line = trial;
      word.clear();
    } else word += s[i];
  }
  flush();
  return lines;
}

inline std::string Masked(const std::string& key) {
  if (key.size() <= 12) return key;
  return key.substr(0, 6) + "\xE2\x80\xA6" + key.substr(key.size() - 4);
}

// Redraws when the licence changes (activation finishes on another thread).
class Watching : public IControl {
 public:
  Watching(const IRECT& r, std::shared_ptr<Licence> lic) : IControl(r), mLic(std::move(lic)) {}
  bool IsDirty() override {
    const int gen = mLic->Generation();
    if (gen != mSeen) { mSeen = gen; SetDirty(false); }
    return IControl::IsDirty();
  }
 protected:
  std::shared_ptr<Licence> mLic;
  int mSeen = -1;
};
}  // namespace detail

class LicencePanel : public detail::Watching {
 public:
  LicencePanel(const IRECT& bounds, std::shared_ptr<Licence> lic, std::string product, LicenceStyle style)
    : Watching(bounds, std::move(lic)), mProduct(std::move(product)), mStyle(std::move(style)) {
    Hide(true);
  }

  // note: shown instead of the demo message, e.g. why the panel opened ("Drag MIDI is in the full version.")
  void Open(std::string note = {}) { mNote = std::move(note); FitWindow(); Hide(false); SetDirty(false); }
  void Close() { mNote.clear(); Hide(true); GetUI()->SetAllControlsDirty(); }

  void Draw(IGraphics& g) override {
    Layout();
    g.FillRect(mStyle.scrim, mRECT);
    g.FillRoundRect(mStyle.card, mCard, 16.f);
    g.DrawRoundRect(mStyle.cardLine, mCard, 16.f, nullptr, 1.5f);

    const Licence::State st = mLic->GetState();
    const bool licensed = mLic->IsLicensed();
    const float x = mCard.L + 32, w = mCard.W() - 64;
    float y = mCard.T + 28;
    g.DrawText(detail::T(26.f, mStyle.ink, mStyle.bold), (mProduct + " licence").c_str(), IRECT(x, y, x + w, y + 36));
    y += 48;
    const IText body = detail::T(17.f, mStyle.inkDim, mStyle.regular);
    if (!mNote.empty() && !licensed) {   // why the panel opened, above the licence's own message
      const IText note = detail::T(17.f, mStyle.ink, mStyle.bold);
      for (const std::string& line : detail::Wrap(g, note, mNote, w)) {
        g.DrawText(note, line.c_str(), IRECT(x, y, x + w, y + 26));
        y += 26;
      }
    }
    for (const std::string& line : detail::Wrap(g, body, mLic->Message(), w)) {
      g.DrawText(body, line.c_str(), IRECT(x, y, x + w, y + 26));
      y += 26;
    }

    if (licensed) {
      g.DrawText(detail::T(17.f, mStyle.ink, mStyle.bold), ("Key  " + detail::Masked(mLic->Key())).c_str(), mKeyBox);
    } else {
      g.FillRoundRect(COLOR_WHITE, mKeyBox, 8.f);
      g.DrawRoundRect(mStyle.cardLine, mKeyBox, 8.f, nullptr, 1.5f);
      const bool working = st == Licence::State::Working, typed = !mTyped.empty();
      g.DrawText(detail::T(17.f, working || typed ? mStyle.ink : mStyle.inkDim, mStyle.regular),
                 working ? "Checking\xE2\x80\xA6" : typed ? mTyped.c_str() : "Click here to type or paste your licence key",
                 mKeyBox.GetHPadded(-14.f));
    }

    mButtons.clear();
    if (licensed) mButtons.push_back({ "Deactivate this computer", false, [this] { mLic->Deactivate(); } });
    else if (!mStyle.buyUrl.empty()) mButtons.push_back({ "Buy " + mProduct, false, [this] { GetUI()->OpenURL(mStyle.buyUrl.c_str()); } });
    mButtons.push_back({ "Close", false, [this] { Close(); } });
    // Return or clicking out of the box already tries the key; Activate tries it again (after an error, say).
    if (!licensed) mButtons.push_back({ "Activate", true, [this] {
      if (!mTyped.empty() && mLic->GetState() != Licence::State::Working) mLic->Activate(mTyped); } });
    float bx = mCard.R - 32;
    const IText bt = detail::T(17.f, mStyle.ink, mStyle.bold, EAlign::Center);
    for (auto it = mButtons.rbegin(); it != mButtons.rend(); ++it) {
      IRECT tb; const float tw = g.MeasureText(bt, it->label.c_str(), tb) + 40;
      it->r = IRECT(bx - tw, mCard.B - 72, bx, mCard.B - 28);
      bx -= tw + 12;
      g.FillRoundRect(it->primary ? mStyle.accent : mStyle.card, it->r, 10.f);
      g.DrawRoundRect(it->primary ? mStyle.accent : mStyle.cardLine, it->r, 10.f, nullptr, 1.5f);
      g.DrawText(detail::T(17.f, it->primary ? mStyle.accentText : mStyle.ink, mStyle.bold, EAlign::Center), it->label.c_str(), it->r);
    }
  }

  void OnMouseDown(float x, float y, const IMouseMod&) override {
    Layout();
    if (!mCard.Contains(x, y)) { Close(); return; }
    for (const Button& b : mButtons) if (b.r.Contains(x, y)) { b.action(); SetDirty(false); return; }
    if (!mLic->IsLicensed() && mLic->GetState() != Licence::State::Working && mKeyBox.Contains(x, y))
      GetUI()->CreateTextEntry(*this, detail::T(17.f, mStyle.ink, mStyle.regular), mKeyBox.GetHPadded(-10.f), mTyped.c_str());
  }

  void OnTextEntryCompletion(const char* str, int) override {
    mTyped = Trim(str ? str : "");
    if (!mTyped.empty()) mLic->Activate(mTyped);
    SetDirty(false);
  }

 private:
  struct Button { std::string label; bool primary; std::function<void()> action; IRECT r; };

  static std::string Trim(std::string k) {
    const char* ws = " \t\r\n";
    k.erase(0, k.find_first_not_of(ws));
    k.erase(k.find_last_not_of(ws) + 1);
    return k;
  }

  // Cover the whole window as it is now: plug-ins with a drawer change their height after the UI is built.
  void FitWindow() {
    if (IGraphics* ui = GetUI()) {
      const IRECT b = ui->GetBounds();
      if (!(b == mRECT)) SetTargetAndDrawRECTs(b);
    }
  }

  void Layout() {
    FitWindow();
    const float w = std::min(680.f, mRECT.W() - 40), h = 330.f;
    mCard = IRECT(mRECT.MW() - w / 2, mRECT.MH() - h / 2, mRECT.MW() + w / 2, mRECT.MH() + h / 2);
    mKeyBox = IRECT(mCard.L + 32, mCard.B - 140, mCard.R - 32, mCard.B - 90);
  }

  std::string mProduct;
  LicenceStyle mStyle;
  IRECT mCard, mKeyBox;
  std::string mNote;
  std::string mTyped;   // the key last typed or pasted, shown in the box until it's licensed
  std::vector<Button> mButtons;
};

// The logo as a button, and the DEMO tag next to it.
class LicenceLogo : public detail::Watching {
 public:
  LicenceLogo(const IRECT& logo, const IRECT& tag, std::shared_ptr<Licence> lic, LicencePanel* panel, LicenceStyle style)
    : Watching(logo.Union(tag), std::move(lic)), mLogo(logo), mTag(tag), mPanel(panel), mStyle(std::move(style)) {
    SetTooltip("Licence");
  }
  void Draw(IGraphics& g) override {
    if (mMouseIsOver) g.FillRoundRect(IColor(28, mStyle.ink.R, mStyle.ink.G, mStyle.ink.B), mLogo, 8.f);
    if (!mLic->IsLicensed()) {
      g.FillRoundRect(mStyle.accent, mTag, mTag.H() / 2);
      g.DrawText(detail::T(mTag.H() * 0.55f, mStyle.accentText, mStyle.bold, EAlign::Center), "DEMO", mTag);
    }
  }
  void OnMouseDown(float x, float y, const IMouseMod&) override {
    if (mLogo.Contains(x, y) || (!mLic->IsLicensed() && mTag.Contains(x, y))) mPanel->Open();
  }
  void OnMouseOver(float x, float y, const IMouseMod& mod) override { IControl::OnMouseOver(x, y, mod); SetDirty(false); }
  void OnMouseOut() override { IControl::OnMouseOut(); SetDirty(false); }

 private:
  IRECT mLogo, mTag;
  LicencePanel* mPanel;
  LicenceStyle mStyle;
};

// Attach both, last in BuildUI. `logo` = where the plug-in draws its logo or name; `tag` = room for "DEMO" next to it.
inline void AttachLicenceUI(IGraphics* g, std::shared_ptr<Licence> lic, const std::string& product,
                            const IRECT& logo, const IRECT& tag, const LicenceStyle& style) {
  auto* panel = new LicencePanel(g->GetBounds(), lic, product, style);
  g->AttachControl(new LicenceLogo(logo, tag, lic, panel, style));
  g->AttachControl(panel);
}

// Opens the licence panel that AttachLicenceUI added to this UI, with an optional note (for features that are only in
// the full version: call it instead of the feature while the plug-in isn't licensed).
inline bool OpenLicencePanel(IGraphics* g, std::string note = {}) {
  if (!g) return false;
  for (int i = 0; i < g->NControls(); i++)
    if (auto* p = dynamic_cast<LicencePanel*>(g->GetControl(i))) { p->Open(std::move(note)); return true; }
  return false;
}

}  // namespace als
