// Terrain engine tests: the DAW clock, the notes, the LFOs and the MIDI reset, without a DAW.
// (compare_original.cc checks the module itself against the original code.)
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include "terrain_engine.h"

using namespace terrain;

static int g_fail = 0;
#define CHECK(c, ...) do { if (!(c)) { g_fail++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct Ev { long frame; uint8_t status, d1, d2; };

// Runs the engine from song position `start` (quarter notes) for `seconds`, in blocks of `block` frames (0: random
// sizes), and returns every MIDI message with its frame since the start.
static std::vector<Ev> Run(Engine& e, double start, double seconds, double bpm = 120.0, int block = 256,
                           double rate = 44100.0, bool playing = true) {
  std::vector<Ev> evs;
  std::vector<MidiOut> out;
  const long total = lround(seconds * rate);
  long done = 0;
  unsigned r = 7;
  while (done < total) {
    int n = block;
    if (n == 0) { r = r * 1103515245u + 12345u; n = 1 + (r >> 8) % 700; }
    if (done + n > total) n = total - done;
    out.clear();
    e.Process(n, start + done * bpm / 60.0 / rate, bpm, playing, out);
    for (const MidiOut& m : out) evs.push_back({ done + m.offset, m.status, m.data1, m.data2 });
    done += n;
  }
  return evs;
}

static bool IsOn(const Ev& e) { return (e.status & 0xF0) == 0x90 && e.d2 > 0; }
static bool IsOff(const Ev& e) { return (e.status & 0xF0) == 0x80 || ((e.status & 0xF0) == 0x90 && e.d2 == 0); }

// Every note-on is followed by exactly one note-off on its key and channel before the next note-on there.
static bool Balanced(const std::vector<Ev>& evs, bool allow_open_end) {
  int open[16][128] = {};
  for (const Ev& e : evs) {
    if (IsOn(e)) { if (open[e.status & 15][e.d1]) return false; open[e.status & 15][e.d1] = 1; }
    else if (IsOff(e)) { if (!open[e.status & 15][e.d1]) return false; open[e.status & 15][e.d1] = 0; }
  }
  if (allow_open_end) return true;
  for (auto& c : open) for (int v : c) if (v) return false;
  return true;
}

static Settings Basic() {
  Settings s;
  s.x = 60; s.y = 40; s.chaos = 0;
  s.fill[0] = 70; s.fill[1] = 60; s.fill[2] = 80;
  return s;
}

int main() {
  const double rate = 44100.0, bpm = 120.0;
  const double frames_per_quarter = rate * 60.0 / bpm;

  // ---- 1. On the DAW's clock, the notes are the map's pattern, on its 32nd notes, accents louder.
  {
    Settings s = Basic();
    Engine e(rate); e.Set(s);
    std::vector<Ev> evs = Run(e, 0.0, 2.0);   // one bar at 120 BPM
    uint8_t knobs[3] = { KnobByte(s.x), KnobByte(s.y), KnobByte(s.chaos) };
    uint8_t dens[3] = { KnobByte(s.fill[0]), KnobByte(s.fill[1]), KnobByte(s.fill[2]) };
    int matched = 0, expected = 0;
    for (int p = 0; p < 3; p++) {
      uint8_t steps[32];
      Preview(false, knobs, dens, p, steps);
      for (int st = 0; st < 32; st++) {
        if (!steps[st]) continue;
        expected++;
        const double at = st / 8.0 * frames_per_quarter;
        for (const Ev& ev : evs)
          if (IsOn(ev) && ev.d1 == s.note[p] && fabs(ev.frame - at) <= rate / 8000.0 + 1.0) {
            matched++;
            CHECK(ev.d2 == (steps[st] == 2 ? s.vel_accent : s.vel_normal), "part %d step %d: velocity %d", p, st, ev.d2);
            CHECK((ev.status & 15) == s.channel[p], "channel");
            break;
          }
      }
    }
    int ons = 0; for (const Ev& ev : evs) ons += IsOn(ev);
    CHECK(expected > 10 && matched == expected && ons == expected, "pattern: %d expected, %d matched, %d notes", expected, matched, ons);
    CHECK(Balanced(evs, true), "note-ons and offs pair up");
    printf("DAW clock: %d notes in a bar, on the map's steps\n", ons);
  }

  // ---- 2. Block sizes don't matter; a loop plays the same notes each time round; stopping lets go of every note.
  {
    Settings s = Basic(); s.chaos = 0;
    Engine a(rate), b(rate); a.Set(s); b.Set(s);
    std::vector<Ev> ea = Run(a, 0.0, 4.0, bpm, 256), eb = Run(b, 0.0, 4.0, bpm, 0);
    bool same = ea.size() == eb.size();
    for (size_t i = 0; same && i < ea.size(); i++)
      same = ea[i].frame == eb[i].frame && ea[i].status == eb[i].status && ea[i].d1 == eb[i].d1 && ea[i].d2 == eb[i].d2;
    CHECK(same, "uneven blocks give the same notes (%zu vs %zu)", ea.size(), eb.size());

    Engine c(rate); c.Set(s);
    std::vector<Ev> first = Run(c, 4.0, 2.0);     // bar 2
    std::vector<Ev> again = Run(c, 4.0, 2.0);     // the loop jumps back to bar 2
    std::vector<Ev> f1, f2;
    for (auto& v : first) if (IsOn(v)) f1.push_back(v);
    for (auto& v : again) if (IsOn(v)) f2.push_back(v);
    same = f1.size() == f2.size();
    for (size_t i = 0; same && i < f1.size(); i++) same = f1[i].frame == f2[i].frame && f1[i].d1 == f2[i].d1;
    CHECK(same && !f1.empty(), "a loop repeats its notes (%zu, %zu)", f1.size(), f2.size());

    std::vector<Ev> all = Run(c, 0.0, 1.3);
    std::vector<Ev> stop = Run(c, 0.0, 0.1, bpm, 256, rate, false);
    all.insert(all.end(), stop.begin(), stop.end());
    CHECK(Balanced(all, false), "no note left on after the transport stops");
    std::vector<Ev> quiet = Run(c, 0.0, 1.0, bpm, 256, rate, false);
    CHECK(quiet.empty(), "stopped: no notes on the DAW clock");
    printf("blocks, loops, stop: ok\n");
  }

  // ---- 3. Starting mid-bar: the notes line up with the song, as if it had played from the start.
  {
    Settings s = Basic();
    Engine a(rate), b(rate); a.Set(s); b.Set(s);
    std::vector<Ev> whole = Run(a, 0.0, 4.0);
    std::vector<Ev> part = Run(b, 3.0, 2.5);     // from beat 4 of bar 1
    int ok = 0, n = 0;
    for (const Ev& v : part) {
      if (!IsOn(v)) continue;
      n++;
      const long f = v.frame + lround(3.0 * frames_per_quarter);
      for (const Ev& w : whole) if (IsOn(w) && w.d1 == v.d1 && labs(w.frame - f) <= 2) { ok++; break; }
    }
    CHECK(n > 5 && ok == n, "mid-song start: %d of %d notes where the full run has them", ok, n);
  }

  // ---- 4. Euclidean mode: each loop has its length and number of hits, its first step accented.
  {
    Settings s = Basic(); s.euclidean = true;
    s.x = 35; s.y = 60; s.chaos = 100;   // lengths
    s.fill[0] = 40; s.fill[1] = 30; s.fill[2] = 70;
    Engine e(rate); e.Set(s);
    const int len[3] = { EuclideanLength(KnobByte(s.x)), EuclideanLength(KnobByte(s.y)), EuclideanLength(KnobByte(s.chaos)) };
    const double seconds = 32 * 4 * 0.125;      // 32 bars of sixteenths... 16 s
    std::vector<Ev> evs = Run(e, 0.0, seconds);
    for (int p = 0; p < 3; p++) {
      const int hits = EuclideanHits(KnobByte(p == 0 ? s.x : (p == 1 ? s.y : s.chaos)), KnobByte(s.fill[p]));
      const double sixteenths = seconds / 0.125;
      int ons = 0, accents = 0;
      for (const Ev& v : evs) if (IsOn(v) && v.d1 == s.note[p]) { ons++; accents += v.d2 == s.vel_accent; }
      const double want = sixteenths / len[p] * hits;
      CHECK(fabs(ons - want) <= hits + 1, "part %d: %d notes, about %.0f expected (length %d, %d hits)", p, ons, want, len[p], hits);
      CHECK(accents > 0 && accents <= sixteenths / len[p] + 1, "part %d accents %d", p, accents);
    }
    printf("Euclidean: lengths %d %d %d\n", len[0], len[1], len[2]);
  }

  // ---- 5. Speed: 2x plays the bar's pattern in half the time.
  {
    Settings s = Basic();
    Engine a(rate), b(rate); a.Set(s); s.speed = 2; b.Set(s);
    std::vector<Ev> ea = Run(a, 0.0, 2.0), eb = Run(b, 0.0, 1.0);
    std::vector<long> fa, fb;
    for (auto& v : ea) if (IsOn(v)) fa.push_back(v.frame);
    for (auto& v : eb) if (IsOn(v)) fb.push_back(v.frame * 2);
    bool same = fa.size() == fb.size();
    for (size_t i = 0; same && i < fa.size(); i++) same = labs(fa[i] - fb[i]) <= 14;
    CHECK(same, "2x speed: %zu vs %zu notes", fa.size(), fb.size());
  }

  // ---- 6. Swing (Drums mode, Chaos sets the amount): the second sixteenth of each eighth comes late.
  {
    Settings s = Basic(); s.swing = true; s.chaos = 100; s.fill[2] = 100;  // hats on every step
    Engine e(rate); e.Set(s);
    std::vector<Ev> evs = Run(e, 0.0, 2.0);
    const double k = avrlib::U8U8MulShift8(255, 43) / 128.0;
    const double late = 6.0 * (1 + k) / 24.0 * frames_per_quarter;   // the second sixteenth, swung
    bool found = false;
    for (auto& v : evs) if (IsOn(v) && v.d1 == s.note[2] && fabs(v.frame - late) < 8) found = true;
    bool straight = false;
    for (auto& v : evs) if (IsOn(v) && v.d1 == s.note[2] && fabs(v.frame - 0.25 * frames_per_quarter) < 8) straight = true;
    CHECK(found && !straight, "swing: second sixteenth at %.0f frames", late);
  }

  // ---- 7. FREE clock: runs without the transport, at the tempo knob's speed.
  {
    Settings s = Basic(); s.free_clock = true; s.tempo = 150; s.fill[2] = 100; s.fill[0] = s.fill[1] = 0;
    s.x = 0; s.y = 0;
    Engine e(rate); e.Set(s);
    std::vector<Ev> evs = Run(e, 0.0, 8.0, 90.0, 256, rate, false);
    int ons = 0; for (auto& v : evs) ons += IsOn(v);
    // One bar of 32 steps every 4 beats at 150 BPM: 1.6 s.
    uint8_t knobs[3] = { 0, 0, 0 }, dens[3] = { 0, 0, 255 }, steps[32];
    Preview(false, knobs, dens, 2, steps);
    int per_bar = 0; for (int i = 0; i < 32; i++) per_bar += steps[i] > 0;
    const double want = 8.0 / 1.6 * per_bar;
    CHECK(fabs(ons - want) <= per_bar + 1, "free clock: %d notes, %.0f expected", ons, want);
    CHECK(Balanced(evs, true), "free clock notes pair up");
  }

  // ---- 8. LFOs: one on Fill HH adds hats, its chip switched off takes them away; Reset restarts the pattern.
  {
    Settings s = Basic(); s.fill[2] = 20;
    Engine a(rate), b(rate), c(rate);
    a.Set(s);
    s.lfo[0].dest = DEST_FILL_HH; s.lfo[0].shape = SHAPE_SQUARE; s.lfo[0].mode = MODE_FREE; s.lfo[0].speed = 0; s.lfo[0].amount = 80;
    b.Set(s);
    s.dest_on[DEST_FILL_HH] = false; c.Set(s);
    auto hats = [&](std::vector<Ev> v) { int n = 0; for (auto& x : v) n += IsOn(x) && x.d1 == 42; return n; };
    const int ha = hats(Run(a, 0, 2.0)), hb = hats(Run(b, 0, 2.0)), hc = hats(Run(c, 0, 2.0));
    CHECK(hb > ha && hc == ha, "LFO on Fill HH: %d hats without, %d with, %d switched off", ha, hb, hc);
    CHECK(b.Value(DEST_FILL_HH) > KnobByte(20), "the CV the module reads includes the LFO");

    // MIDI reset: a note on the Reset From channel sends the pattern back to step 0.
    Settings r = Basic(); r.reset_from = 2 + 15;   // channel 16
    Engine d(rate); d.Set(r);
    CHECK(d.IsResetNote(0x9F, 100) && !d.IsResetNote(0x90, 100), "Reset From matches its channel only");
    Run(d, 0.0, 0.7);
    d.ResetNote(0);
    std::vector<Ev> after = Run(d, 0.7 * 2, 0.6);
    CHECK(d.ShownStep() >= 0 && d.ShownStep() < 12, "after a reset the pattern starts over (step %d)", d.ShownStep());
    printf("LFOs, chips, Reset From: ok\n");
  }

  // ---- 9. Note lengths: SHORT at least 10 ms; GATE one step.
  {
    Settings s = Basic();
    for (int gate = 0; gate < 2; gate++) {
      s.gate = gate;
      Engine e(rate); e.Set(s);
      std::vector<Ev> evs = Run(e, 0.0, 2.0);
      double shortest = 1e9, longest = 0;
      for (size_t i = 0; i < evs.size(); i++) {
        if (!IsOn(evs[i])) continue;
        for (size_t j = i + 1; j < evs.size(); j++)
          if (IsOff(evs[j]) && evs[j].d1 == evs[i].d1 && evs[j].status % 16 == evs[i].status % 16) {
            const double len = (evs[j].frame - evs[i].frame) / rate;
            shortest = fmin(shortest, len); longest = fmax(longest, len);
            break;
          }
      }
      if (!gate) CHECK(shortest >= 0.0099 && longest < 0.02, "SHORT notes %.4f..%.4f s", shortest, longest);
      else CHECK(fabs(shortest - 0.0625) < 0.002, "GATE notes last a step (%.4f s)", shortest);
    }
  }

  // ---- 10. Two instances don't share state (the module's code kept everything in statics).
  {
    Settings s = Basic(); s.chaos = 60;
    Engine a(rate), b(rate), c(rate); a.Set(s); b.Set(s); c.Set(s);
    Run(c, 0.0, 3.0);   // c runs first, on its own
    std::vector<Ev> ea = Run(a, 0.0, 4.0), eb = Run(b, 0.0, 4.0);
    bool same = ea.size() == eb.size();
    for (size_t i = 0; same && i < ea.size(); i++) same = ea[i].frame == eb[i].frame && ea[i].d1 == eb[i].d1;
    CHECK(same, "two instances with the same settings play the same (%zu, %zu)", ea.size(), eb.size());
  }

  // ---- 11. Long run with everything moving: notes stay paired, nothing out of range.
  {
    Engine e(rate);
    unsigned r = 99;
    auto R = [&]() { r = r * 1103515245u + 12345u; return (r >> 8); };
    std::vector<Ev> all;
    double pos = 0;
    for (int round = 0; round < 300; round++) {
      Settings s;
      s.x = R() % 101; s.y = R() % 101; s.chaos = R() % 101;
      for (int p = 0; p < 3; p++) { s.fill[p] = R() % 101; s.note[p] = R() % 128; s.channel[p] = R() % 16; }
      s.euclidean = R() % 3 == 0; s.swing = R() % 2; s.gate = R() % 2; s.speed = R() % 3;
      s.free_clock = R() % 5 == 0; s.tempo = 40 + R() % 201;
      for (int l = 0; l < kNumLfos; l++) {
        s.lfo[l].dest = R() % DEST_LAST; s.lfo[l].shape = R() % SHAPE_LAST; s.lfo[l].mode = R() % MODE_LAST;
        s.lfo[l].speed = R() % 101; s.lfo[l].amount = R() % 101;
      }
      e.Set(s);
      if (R() % 4 == 0) pos = (R() % 64) * 0.25;           // jumps
      if (R() % 10 == 0) e.PressReset();
      const double secs = 0.05 + (R() % 100) / 200.0;
      const bool playing = R() % 6 != 0;
      std::vector<Ev> ev = Run(e, pos, secs, 60 + R() % 120, 0, rate, playing);
      all.insert(all.end(), ev.begin(), ev.end());
      if (playing) pos += secs * 2;
    }
    std::vector<MidiOut> rest; e.ReleaseAll(0, rest);
    for (auto& m : rest) all.push_back({ 0, m.status, m.data1, m.data2 });
    bool range = true;
    for (auto& v : all) range = range && v.d1 < 128 && v.d2 < 128;
    CHECK(Balanced(all, false) && range, "long random run: %zu messages, paired and in range", all.size());
    printf("long random run: %zu messages\n", all.size());
  }

  printf(g_fail ? "engine_test: %d FAILED\n" : "engine_test: all passed\n", g_fail);
  return g_fail ? 1 : 0;
}
