// Copyright (c) 2026 alittlesound studios LLC.
// Released in this repository under the GNU GPL, version 3 or later (see LICENSE). SPDX-License-Identifier: GPL-3.0-or-later
//
// Licence keys for the plug-ins (Polar, polar.sh). One download per plug-in: it runs as a demo until the buyer
// enters a key, then it's licensed on that computer.
//
//  - Keys are checked with Polar's public customer-portal endpoints (no access token in the plug-in): when the
//    buyer enters a key, activate this computer, then validate it for this plug-in's benefit. That's the only time
//    it goes online (and "Deactivate this computer"): after that it never contacts Polar again.
//  - The activation is remembered in a small file per plug-in, tied to this computer and sealed:
//      Mac:     ~/Library/Application Support/alittlesound/Licences/<Name>.json
//      Windows: %APPDATA%\alittlesound\Licences\<Name>.json
//    It holds a code made from the computer's hardware ID (PlatformMachineId: the Mac's Hardware UUID, Windows'
//    MachineGuid; the ID itself is never stored or sent) and a seal over everything in it, made with a secret in
//    the plug-in. A file copied to another computer, or edited, doesn't unlock it: that computer needs its own
//    activation. The code also goes to Polar with the activation, for support.
//  - Demo mode: DemoGate (below) goes quiet for kDemoSilenceSec every kDemoPeriodSec. Audio plug-ins multiply
//    their output by its gain; MIDI plug-ins hold back new notes and end the ones playing while it's quiet.
//
// Every plug-in instance of the same plug-in in a process shares one Licence (Licence::ForPlugin, held by each
// instance; it stops its worker thread when the last instance goes, before the host can unload the plug-in).
// IsLicensed() is safe on the audio thread. Network calls run on the Licence's own worker thread.
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace als {

constexpr double kDemoPeriodSec = 30.0;    // one cycle
constexpr double kDemoSilenceSec = 2.0;    // quiet at the end of each cycle
constexpr double kDemoFadeSec = 0.010;     // fade out/in at the edges, so there are no clicks

struct LicenceConfig {
  std::string product;     // "Halo": the file name and what the activation is labelled with
  std::string version;     // "1.1.2": stored with the activation, for support
  std::string orgId;       // Polar organization ID
  std::string benefitId;   // Polar License Keys benefit of this plug-in (so a key for one can't unlock another)
  std::string apiBase;     // "https://api.polar.sh" or "https://sandbox-api.polar.sh"
  std::string secret;      // this plug-in's own seal secret (config.h ALS_LICENCE_SECRET), so that one plug-in's
                           // released source (the GPL ones) doesn't give away the others'
};

struct HttpResult {
  int status = -1;         // HTTP status, or -1 when Polar couldn't be reached
  std::string body;
  std::string error;       // why it couldn't be reached
};
using HttpPost = std::function<HttpResult(const std::string& url, const std::string& jsonBody)>;

// The platform's HTTPS POST (als_licence_http_mac.mm / als_licence_http_win.cpp).
HttpResult PlatformHttpPost(const std::string& url, const std::string& jsonBody);
std::string PlatformLicenceDir();   // the folder the activation files go in (created when written)
std::string PlatformComputerName();
std::string PlatformMachineId();    // the computer's hardware ID ("" if it can't be read)

// SHA-256 and HMAC-SHA-256, as lowercase hex (exposed for the tests).
std::string Sha256Hex(const std::string& data);
std::string HmacSha256Hex(const std::string& key, const std::string& data);

class Licence {
 public:
  enum class State { Demo, Working, Licensed };

  // The shared Licence for this plug-in in this process (the first config given wins). Keep the pointer for as
  // long as the plug-in instance lives.
  static std::shared_ptr<Licence> ForPlugin(const LicenceConfig& config);

  // For tests: any HTTP function, folder, clock (seconds since 1970) and hardware ID ("" = this computer's).
  Licence(LicenceConfig config, HttpPost http, std::string dir, std::function<int64_t()> now = nullptr,
          std::string machineId = {});
  ~Licence();
  Licence(const Licence&) = delete;
  Licence& operator=(const Licence&) = delete;

  bool IsLicensed() const { return mLicensed.load(std::memory_order_relaxed); }
  State GetState() const;
  std::string Message() const;           // one line for the panel
  std::string Key() const;               // the key in use, for the panel ("" in demo mode)
  int Generation() const { return mGeneration.load(std::memory_order_relaxed); }   // changes when anything does

  void Activate(const std::string& key); // enter a key: activate this computer, then validate
  void Deactivate();                     // free this computer's activation; back to demo mode

  void WaitIdle();                       // tests: wait until the worker has nothing left to do

 private:
  struct Record { std::string key, activationId, machine; int64_t activatedAt = 0; };
  enum class LoadResult { None, Valid, Invalid };

  void Post(std::function<void()> job);
  void Run();
  void DoActivate(std::string key);
  void DoValidate();
  void DoDeactivate();
  LoadResult Load();
  std::string Seal(const Record& rec) const;
  bool Save() const;
  void Erase() const;
  void Set(State s, bool licensed, std::string message);
  std::string FilePath() const;
  std::string RequestBody(const std::map<std::string, std::string>& fields) const;

  LicenceConfig mConfig;
  HttpPost mHttp;
  std::string mDir;
  std::function<int64_t()> mNow;
  std::string mMachine;                  // this computer's code (from its hardware ID)

  mutable std::mutex mMutex;             // mRecord, mState, mMessage
  Record mRecord;
  State mState = State::Demo;
  std::string mMessage;
  std::atomic<bool> mLicensed { false };
  std::atomic<int> mGeneration { 0 };

  std::mutex mQueueMutex;
  std::condition_variable mQueueCv, mIdleCv;
  std::deque<std::function<void()>> mQueue;
  bool mBusy = false, mStop = false;
  std::thread mWorker;
};

// The demo's quiet stretches, counted in samples from Reset (one per plug-in instance; audio thread only).
class DemoGate {
 public:
  void Reset(double sampleRate);
  // Gain for the next n samples (1 = sound, 0 = quiet, with short fades), and advance. `licensed` = always 1.
  void Gains(bool licensed, float* gain, int n);
  // For MIDI plug-ins: is the sample at `offset` in this block quiet? Then Advance(nFrames) at the end of the block.
  bool QuietAt(bool licensed, int offset) const;
  // For MIDI plug-ins: may a note start at `offset`? Not while it's quiet, nor in the last 50 ms before (it would
  // only be cut straight away).
  bool NoteMayStart(bool licensed, int offset) const;
  void Advance(int nFrames) { mPos += nFrames; }
  // True when this block (nFrames from the current position) starts a quiet stretch; offset = where it starts.
  bool QuietStartsIn(bool licensed, int nFrames, int& offset) const;

 private:
  double GainAt(int64_t pos) const;
  int64_t mPos = 0;
  double mRate = 48000.0;
};

// Small JSON helpers (exposed for the tests).
std::string JsonEscape(const std::string& s);
// Top-level string fields of a JSON object (nested values are skipped). False if it isn't a JSON object.
bool JsonTopLevelStrings(const std::string& json, std::map<std::string, std::string>& out);

}  // namespace als
