// Terrain - topographic drum pattern generator (MIDI effect, iPlug2). The pattern engine is engine/terrain_engine.cc.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "IPlug_include_in_plug_hdr.h"
#include "TerrainParams.h"
#include "terrain_engine.h"
#include "als_licence.h"
#include <array>
#include <atomic>
#include <memory>
#include <random>
#include <vector>

const int kNumPresets = 1;

using namespace iplug;
#if IPLUG_EDITOR
using namespace iplug::igraphics;
#endif

class Terrain final : public iplug::Plugin
{
public:
  // Layout height, LFO drawer closed and open (the window is this times the scale; "100%" is 0.75).
  static constexpr int kHeightClosed = 816;
  static constexpr int kHeightOpen = 1120;

  Terrain(const InstanceInfo& info);

#if IPLUG_DSP
  void ProcessBlock(sample** inputs, sample** outputs, int nFrames) override;
  void ProcessMidiMsg(const IMidiMsg& msg) override;
  void OnReset() override;
#endif
  bool SerializeState(IByteChunk& chunk) const override;
  int UnserializeState(const IByteChunk& chunk, int startPos) override;
  void OnRestoreState() override;

  // ---- used by the user interface (main thread) ----
  void SetParamFromUI(int idx, double value);   // tells the host and every control
  void RandomizeLfo(int lfo);
  void RandomizeLfos();
  void RandomizeAll();
  void SetScale(float scale);
  float Scale() const { return mScale; }
  void SetDrawerOpen(bool open);
  bool DrawerOpen() const { return mDrawerOpen; }
  int Height() const { return mDrawerOpen ? kHeightOpen : kHeightClosed; }
  bool Euclidean() const { return GetParam(terrainplug::kMode)->Int() == 1; }

  // What the engine is doing, for the panel. Live() is false when the DAW hasn't run the plug-in for a while (Logic
  // doesn't process an idle MIDI effect): the panel then shows the knobs' own values.
  bool Live() const;
  bool Running() const { return Live() && mRunning.load(std::memory_order_relaxed); }
  double HostTempo() const { return mTempo.load(std::memory_order_relaxed); }
  int ShownStep() const { return mStep.load(std::memory_order_relaxed); }
  int ShownEuclideanStep(int part) const { return mEuclidStep[part].load(std::memory_order_relaxed); }
  // The value the module reads at a destination's input now (0..255): the engine's, or the knob's when not live.
  uint8_t Value(int dest) const;
  // Where the LFOs push a knob now, and how far they can reach, on the knob's travel (0..1); false when none do.
  bool ModShown(int dest, float& now, float& lo, float& hi) const;
  // Where an LFO is in its cycle and its value.
  bool LfoShown(int lfo, float& phase, float& value) const;

  const std::shared_ptr<als::Licence>& Licence() const { return mLicence; }

private:
  terrain::Settings Read() const;
  double Uniform(double lo, double hi) { return std::uniform_real_distribution<double>(lo, hi)(mRng); }
  int Pick(int lo, int hi) { return std::uniform_int_distribution<int>(lo, hi)(mRng); }
  void ApplySize();

  terrain::Engine mEngine;
  std::vector<terrain::MidiOut> mOut;
  std::array<int, 256> mResets;
  int mNumResets = 0;
  bool mResetWas = false;

  float mScale = 0.75f;
  bool mDrawerOpen = false;
  std::mt19937 mRng;

  std::shared_ptr<als::Licence> mLicence;   // tools/licence: demo until a Polar key is entered
  als::DemoGate mDemo;
  bool mHeld[16][128] = {};               // notes sent and not yet ended (the demo ends them when it goes quiet)
  void SendOut(int offset, uint8_t status, uint8_t d1, uint8_t d2);

  // for the panel
  std::atomic<int64_t> mBlocks { 0 };
  mutable int64_t mSeenBlocks = -1;
  mutable double mSeenAt = -1.0;
  std::atomic<bool> mRunning { false };
  std::atomic<double> mTempo { 120.0 };
  std::atomic<int> mStep { -1 };
  std::array<std::atomic<int>, terrain::kNumParts> mEuclidStep;
  std::array<std::atomic<int>, terrain::DEST_LAST> mValue;
  std::array<std::atomic<float>, terrain::kNumLfos> mLfoPhase, mLfoValue;
};
