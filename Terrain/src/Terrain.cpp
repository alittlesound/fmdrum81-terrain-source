// Terrain - topographic drum pattern generator (MIDI effect, iPlug2)
// SPDX-License-Identifier: GPL-3.0-or-later
#include "Terrain.h"
#include "IPlug_include_in_plug_src.h"
#include "als_polar.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#if IPLUG_EDITOR
#include "ui/BuildUI.h"
#endif

using namespace terrainplug;

namespace {
constexpr int kStateVersion = 1;
double Seconds() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
}

Terrain::Terrain(const InstanceInfo& info)
: iplug::Plugin(info, MakeConfig(kNumParams, kNumPresets))
, mRng(std::random_device{}())
, mLicence(als::Licence::ForPlugin({ "Terrain" ALS_LICENCE_FILE_SUFFIX, PLUG_VERSION_STR, ALS_POLAR_ORG, ALS_POLAR_BENEFIT, ALS_POLAR_API, ALS_LICENCE_SECRET }))
{
  const Settings d;
  // Knobs: 0..100 %, as the module's pots and CVs (8 bits) read them. Their texts follow the mode.
  auto pct = [](double v, WDL_String& s) { char b[16]; snprintf(b, sizeof b, "%d %%", (int)std::lround(v)); s.Set(b); };
  static const char* const kKnobNames[6] = { "Map X", "Map Y", "Chaos", "Fill BD", "Fill SD", "Fill HH" };
  const float defaults[6] = { d.x, d.y, d.chaos, d.fill[0], d.fill[1], d.fill[2] };
  for (int k = 0; k < 6; k++) {
    IParam* p = GetParam(kMapX + k);
    p->InitDouble(kKnobNames[k], defaults[k], 0., 100., 0.01, "", 0, "Pattern");
    p->SetDisplayFunc([this, k, pct](double v, WDL_String& s) {
      if (!Euclidean()) { pct(v, s); return; }
      char b[24];
      if (k < 3) snprintf(b, sizeof b, "%d steps", EuclideanLength(KnobByte((float)v)));
      else {
        const uint8_t len = KnobByte((float)GetParam(kMapX + k - 3)->Value());
        snprintf(b, sizeof b, "%d of %d", EuclideanHits(len, KnobByte((float)v)), EuclideanLength(len));
      }
      s.Set(b);
    });
  }
  GetParam(kTempo)->InitInt("Tempo", d.tempo, 40, 240, " BPM", 0, "Clock");
  GetParam(kClock)->InitEnum("Clock", 0, 2, "", 0, "Clock");
  GetParam(kClock)->SetDisplayText(0, "DAW");
  GetParam(kClock)->SetDisplayText(1, "Free");
  GetParam(kSpeed)->InitEnum("Speed", d.speed, 3, "", 0, "Clock");
  for (int i = 0; i < 3; i++) GetParam(kSpeed)->SetDisplayText(i, kSpeedNames[i]);
  GetParam(kMode)->InitEnum("Mode", 0, 2, "", 0, "Pattern");
  GetParam(kMode)->SetDisplayText(0, "Drums");
  GetParam(kMode)->SetDisplayText(1, "Euclidean");
  GetParam(kSwing)->InitBool("Swing", false, "", 0, "Pattern", "Off", "On");
  GetParam(kNotes)->InitEnum("Note length", 0, 2, "", 0, "MIDI");
  GetParam(kNotes)->SetDisplayText(0, "Short");
  GetParam(kNotes)->SetDisplayText(1, "Gate");
  for (int p = 0; p < kNumParts; p++) {
    char name[32];
    snprintf(name, sizeof name, "%s note", kPartNames[p]);
    GetParam(NoteParam(p))->InitEnum(name, d.note[p], 128, "", 0, "MIDI");
    for (int n = 0; n < 128; n++) { char t[24]; NoteText(n, t, sizeof t); GetParam(NoteParam(p))->SetDisplayText(n, t); }
    snprintf(name, sizeof name, "%s channel", kPartNames[p]);
    GetParam(ChanParam(p))->InitEnum(name, d.channel[p], 16, "", 0, "MIDI");
    for (int c = 0; c < 16; c++) GetParam(ChanParam(p))->SetDisplayText(c, std::to_string(c + 1).c_str());
  }
  GetParam(kVelNormal)->InitInt("Velocity", d.vel_normal, 1, 127, "", 0, "MIDI");
  GetParam(kVelAccent)->InitInt("Accent velocity", d.vel_accent, 1, 127, "", 0, "MIDI");
  GetParam(kResetFrom)->InitEnum("Reset MIDI channel", 0, 18, "", 0, "MIDI");
  GetParam(kResetFrom)->SetDisplayText(0, "Off");
  GetParam(kResetFrom)->SetDisplayText(1, "Any");
  for (int c = 1; c <= 16; c++) { char t[16]; snprintf(t, sizeof t, "Channel %d", c); GetParam(kResetFrom)->SetDisplayText(c + 1, t); }
  GetParam(kResetButton)->InitBool("Reset", false, "", 0, "Clock", "Off", "On");

  for (int l = 0; l < kNumLfos; l++) {
    char g[16]; snprintf(g, sizeof g, "LFO %d", l + 1);
    char name[48];
    auto nm = [&](const char* what) { snprintf(name, sizeof name, "%s %s", g, what); return name; };
    IParam* dp = GetParam(LfoParam(l, kLfoDest));
    dp->InitEnum(nm("Destination"), DEST_NONE, DEST_LAST, "", 0, g);
    for (int i = 0; i < DEST_LAST; i++) dp->SetDisplayText(i, kDestNames[i]);
    IParam* sp = GetParam(LfoParam(l, kLfoShape));
    sp->InitEnum(nm("Shape"), SHAPE_SINE, SHAPE_LAST, "", 0, g);
    for (int i = 0; i < SHAPE_LAST; i++) sp->SetDisplayText(i, kShapeNames[i]);
    IParam* mp = GetParam(LfoParam(l, kLfoMode));
    mp->InitEnum(nm("Mode"), MODE_FREE, MODE_LAST, "", 0, g);
    for (int i = 0; i < MODE_LAST; i++) mp->SetDisplayText(i, kLfoModeNames[i]);
    IParam* rp = GetParam(LfoParam(l, kLfoSpeed));
    rp->InitDouble(nm("Speed"), kDefaultLfoSpeed, 0., 100., 0.01, "", 0, g);
    rp->SetDisplayFunc([this, l](double v, WDL_String& s) {
      char b[32]; SpeedText(v, GetParam(LfoParam(l, kLfoMode))->Int(), b, sizeof b); s.Set(b);
    });
    IParam* ap = GetParam(LfoParam(l, kLfoAmount));
    ap->InitDouble(nm("Amount"), kDefaultLfoAmount, 0., 100., 0.01, "", 0, g);
    ap->SetDisplayFunc([](double v, WDL_String& s) { char b[16]; snprintf(b, sizeof b, "%d %%", (int)std::lround(v)); s.Set(b); });
  }
  // Each destination's LFOs can be switched off from the drawer bar (their settings stay).
  for (int dd = 1; dd < DEST_LAST; dd++) {
    char name[48]; snprintf(name, sizeof name, "LFOs to %s", kDestNames[dd]);
    GetParam(DestOnParam(dd))->InitBool(name, true, "", 0, "LFOs", "Off", "On");
  }

  for (auto& a : mEuclidStep) a.store(-1);
  for (auto& a : mValue) a.store(0);
  for (int l = 0; l < kNumLfos; l++) { mLfoPhase[l].store(0.f); mLfoValue[l].store(0.f); }
  mOut.reserve(4096);

#if IPLUG_EDITOR
  mMakeGraphicsFunc = [&]() { return MakeGraphics(*this, PLUG_WIDTH, Height(), PLUG_FPS, mScale); };
  mLayoutFunc = [&](IGraphics* g) {
    if (g->NControls()) return;   // already built; size changes are handled by IGraphics
    terrainplug::ui::BuildUI(g, *this);
  };
#endif
}

Settings Terrain::Read() const
{
  Settings s;
  s.x = (float)GetParam(kMapX)->Value();
  s.y = (float)GetParam(kMapY)->Value();
  s.chaos = (float)GetParam(kChaos)->Value();
  for (int p = 0; p < kNumParts; p++) {
    s.fill[p] = (float)GetParam(FillParam(p))->Value();
    s.note[p] = GetParam(NoteParam(p))->Int();
    s.channel[p] = GetParam(ChanParam(p))->Int();
  }
  s.tempo = GetParam(kTempo)->Int();
  s.free_clock = GetParam(kClock)->Int() == 1;
  s.speed = std::clamp(GetParam(kSpeed)->Int(), 0, 2);
  s.euclidean = GetParam(kMode)->Int() == 1;
  s.swing = GetParam(kSwing)->Bool();
  s.gate = GetParam(kNotes)->Int() == 1;
  s.vel_normal = GetParam(kVelNormal)->Int();
  s.vel_accent = GetParam(kVelAccent)->Int();
  s.reset_from = GetParam(kResetFrom)->Int();
  for (int dd = 1; dd < DEST_LAST; dd++) s.dest_on[dd] = GetParam(DestOnParam(dd))->Bool();
  for (int l = 0; l < kNumLfos; l++) {
    s.lfo[l].dest = GetParam(LfoParam(l, kLfoDest))->Int();
    s.lfo[l].shape = GetParam(LfoParam(l, kLfoShape))->Int();
    s.lfo[l].mode = GetParam(LfoParam(l, kLfoMode))->Int();
    s.lfo[l].speed = (float)GetParam(LfoParam(l, kLfoSpeed))->Value();
    s.lfo[l].amount = (float)GetParam(LfoParam(l, kLfoAmount))->Value();
  }
  return s;
}

// ---------------------------------------------------------------- audio thread

#if IPLUG_DSP
void Terrain::OnReset()
{
  mEngine.SetRate(GetSampleRate());
  mDemo.Reset(GetSampleRate());
  mNumResets = 0;
}

void Terrain::ProcessMidiMsg(const IMidiMsg& msg)
{
  // Notes on the Reset From channel reset the pattern and go no further; everything else passes through, so the
  // instrument still hears what is played on its track.
  const int st = msg.StatusMsg();
  if (mEngine.IsResetNote(msg.mStatus, msg.mData2)) {
    if (st == IMidiMsg::kNoteOn && msg.Velocity() > 0 && mNumResets < (int)mResets.size()) mResets[mNumResets++] = msg.mOffset;
    return;
  }
  SendMidiMsg(msg);
}

void Terrain::SendOut(int offset, uint8_t status, uint8_t d1, uint8_t d2)
{
  const int kind = status & 0xF0, ch = status & 0x0F, n = d1 & 127;
  if (kind == 0x90 && d2 > 0) {
    if (!mDemo.NoteMayStart(mLicence->IsLicensed(), offset)) return;   // demo: no new notes while it's quiet
    mHeld[ch][n] = true;
  } else if (kind == 0x80 || kind == 0x90) {
    if (!mHeld[ch][n]) return;   // already ended (by the demo)
    mHeld[ch][n] = false;
  }
  IMidiMsg msg(offset, status, d1, d2);
  SendMidiMsg(msg);
}

void Terrain::ProcessBlock(sample** inputs, sample** outputs, int nFrames)
{
  mEngine.Set(Read());
  const bool reset = GetParam(kResetButton)->Bool();
  if (reset && !mResetWas) mEngine.PressReset();
  mResetWas = reset;

  const bool playing = GetTransportIsRunning();
  const double tempo = GetTempo() > 0 ? GetTempo() : 120.0;
  const double ppq = GetPPQPos();

  // Demo (no licence key yet): for 2 s every 30 s no new notes start, and the ones playing end (tools/licence).
  // Only the notes Terrain makes; what is played passes through (ProcessMidiMsg). Offsets are from the block's start.
  const bool licensed = mLicence->IsLicensed();
  int quietFrom = -1;
  const bool quietStarts = mDemo.QuietStartsIn(licensed, nFrames, quietFrom);
  bool ended = false;
  auto endHeld = [this](int offset) {
    for (int ch = 0; ch < 16; ch++)
      for (int n = 0; n < 128; n++)
        if (mHeld[ch][n]) { IMidiMsg off(offset, (uint8_t)(0x80 | ch), (uint8_t)n, 0); SendMidiMsg(off); mHeld[ch][n] = false; }
  };

  // Process up to each Reset From note, so the reset lands where it was played.
  std::sort(mResets.begin(), mResets.begin() + mNumResets);
  int done = 0, r = 0;
  while (done < nFrames) {
    while (r < mNumResets && mResets[r] <= done) { mEngine.ResetNote(0); r++; }
    int end = nFrames;
    if (r < mNumResets && mResets[r] < end) end = mResets[r];
    mOut.clear();
    mEngine.Process(end - done, ppq + done * tempo / 60.0 / GetSampleRate(), tempo, playing, mOut);
    for (const MidiOut& m : mOut) {
      const int at = done + m.offset;
      if (quietStarts && !ended && at >= quietFrom) { endHeld(quietFrom); ended = true; }
      SendOut(at, m.status, m.data1, m.data2);
    }
    done = end;
  }
  if (quietStarts && !ended) endHeld(quietFrom);
  mDemo.Advance(nFrames);
  mNumResets = 0;

  // for the panel
  mRunning.store(mEngine.Running(), std::memory_order_relaxed);
  mTempo.store(tempo, std::memory_order_relaxed);
  mStep.store(mEngine.ShownStep(), std::memory_order_relaxed);
  for (int p = 0; p < kNumParts; p++) mEuclidStep[p].store(mEngine.ShownEuclideanStep(p), std::memory_order_relaxed);
  for (int dd = 0; dd < DEST_LAST; dd++) mValue[dd].store(mEngine.Value(dd), std::memory_order_relaxed);
  for (int l = 0; l < kNumLfos; l++) {
    mLfoPhase[l].store(mEngine.LfoPhase(l), std::memory_order_relaxed);
    mLfoValue[l].store(mEngine.LfoValue(l), std::memory_order_relaxed);
  }
  mBlocks.fetch_add(1, std::memory_order_relaxed);

  for (int c = 0; c < NOutChansConnected(); c++)
    if (outputs && outputs[c]) std::memset(outputs[c], 0, sizeof(sample) * (size_t)nFrames);
}
#endif

// ---------------------------------------------------------------- the panel's view of the engine

bool Terrain::Live() const
{
  const int64_t b = mBlocks.load(std::memory_order_relaxed);
  const double now = Seconds();
  if (b != mSeenBlocks) { mSeenBlocks = b; mSeenAt = now; }
  return b > 0 && now - mSeenAt < 0.5;
}

uint8_t Terrain::Value(int dest) const
{
  if (Live()) return (uint8_t)mValue[dest].load(std::memory_order_relaxed);
  const int k = DestKnobParam(dest);
  return k >= 0 ? KnobByte((float)GetParam(k)->Value()) : 0;
}

bool Terrain::ModShown(int dest, float& now, float& lo, float& hi) const
{
  const int k = DestKnobParam(dest);
  if (k < 0 || !GetParam(DestOnParam(dest))->Bool()) return false;
  float reach = 0.f;   // how far the LFOs aimed here can reach (their amounts added up)
  for (int l = 0; l < kNumLfos; l++)
    if (GetParam(LfoParam(l, kLfoDest))->Int() == dest) reach += (float)GetParam(LfoParam(l, kLfoAmount))->Value() * 0.01f;
  if (reach <= 0.f) return false;
  const float v = (float)GetParam(k)->Value() * 0.01f;
  auto clamp01 = [](float x) { return std::min(1.f, std::max(0.f, x)); };
  now = Live() ? Value(dest) / 255.f : v;
  lo = clamp01(v - reach);
  hi = clamp01(v + reach);
  return true;
}

bool Terrain::LfoShown(int lfo, float& phase, float& value) const
{
  if (!Live()) return false;
  phase = mLfoPhase[lfo].load(std::memory_order_relaxed);
  value = mLfoValue[lfo].load(std::memory_order_relaxed);
  return true;
}

// ---------------------------------------------------------------- state
// Saved with the project: every parameter, then the window settings.
bool Terrain::SerializeState(IByteChunk& chunk) const
{
  const int version = kStateVersion;
  chunk.Put(&version);
  if (!SerializeParams(chunk)) return false;
  const int drawer = mDrawerOpen ? 1 : 0;
  chunk.Put(&drawer);
  chunk.Put(&mScale);
  return true;
}

int Terrain::UnserializeState(const IByteChunk& chunk, int pos)
{
  int version = 0;
  pos = chunk.Get(&version, pos);
  if (pos < 0 || version != kStateVersion) return -1;
  pos = UnserializeParams(chunk, pos);
  if (pos < 0) return pos;
  GetParam(kResetButton)->Set(0.);
  int drawer = 0;
  float scale = 0.75f;
  const int p2 = chunk.Get(&drawer, pos);
  if (p2 >= 0) { pos = p2; const int p3 = chunk.Get(&scale, pos); if (p3 >= 0) pos = p3; }
  mDrawerOpen = drawer != 0;
  static const float kOk[4] = { 0.5625f, 0.75f, 1.125f, 1.5f };
  mScale = 0.75f;
  for (float k : kOk) if (std::fabs(scale - k) < 0.01f) mScale = k;
  return pos;
}

void Terrain::OnRestoreState()
{
  IEditorDelegate::OnRestoreState();
  ApplySize();
}

// ---------------------------------------------------------------- editor actions

void Terrain::SetParamFromUI(int idx, double value)
{
  const double n = GetParam(idx)->ToNormalized(value);
  BeginInformHostOfParamChangeFromUI(idx);
  SetParameterValue(idx, n);
  EndInformHostOfParamChangeFromUI(idx);
  SendParameterValueFromDelegate(idx, n, true);
}

void Terrain::RandomizeLfo(int l)
{
  // Mostly the map and the fills; Reset seldom (it restarts the pattern).
  const int r = Pick(0, 19);
  const int dest = r == 0 ? DEST_RESET : (r < 8 ? Pick(DEST_X, DEST_CHAOS) : Pick(DEST_FILL_BD, DEST_FILL_HH));
  SetParamFromUI(LfoParam(l, kLfoDest), dest);
  SetParamFromUI(LfoParam(l, kLfoShape), (double)Pick(0, SHAPE_LAST - 1));
  const bool sync = Pick(0, 2) > 0;
  SetParamFromUI(LfoParam(l, kLfoMode), sync ? MODE_SYNC : MODE_FREE);
  // Slow: bars to quarter notes when synced, 0.02..1.4 Hz free.
  SetParamFromUI(LfoParam(l, kLfoSpeed), sync ? Uniform(0, 55) : Uniform(0, 65));
  SetParamFromUI(LfoParam(l, kLfoAmount), dest == DEST_RESET ? 100. : Uniform(10, 45));
}

void Terrain::RandomizeLfos()
{
  for (int l = 0; l < kNumLfos; l++) RandomizeLfo(l);
}

void Terrain::RandomizeAll()
{
  // A playable groove: anywhere on the map, a little chaos, enough kick, snare and hats; Euclidean one time in six.
  SetParamFromUI(kMode, Pick(0, 5) == 0 ? 1. : 0.);
  if (Euclidean()) {
    for (int k = 0; k < 3; k++) SetParamFromUI(kMapX + k, Uniform(15, 100));
  } else {
    SetParamFromUI(kMapX, Uniform(0, 100));
    SetParamFromUI(kMapY, Uniform(0, 100));
    SetParamFromUI(kChaos, Uniform(0, 35));
  }
  SetParamFromUI(kFillBD, Uniform(30, 80));
  SetParamFromUI(kFillSD, Uniform(20, 70));
  SetParamFromUI(kFillHH, Uniform(30, 90));
  SetParamFromUI(kSwing, Pick(0, 3) == 0 ? 1. : 0.);
  RandomizeLfos();
}

void Terrain::SetScale(float scale)
{
  mScale = scale;
  ApplySize();
}

void Terrain::SetDrawerOpen(bool open)
{
  mDrawerOpen = open;
  ApplySize();
}

void Terrain::ApplySize()
{
#if IPLUG_EDITOR
  if (IGraphics* g = GetUI()) {
    terrainplug::ui::ShowDrawer(g, mDrawerOpen);
    g->Resize(PLUG_WIDTH, Height(), mScale);
  }
#endif
}
