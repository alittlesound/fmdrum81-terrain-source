// Copyright (c) 2026 alittlesound studios LLC.
// Released in this repository under the GNU GPL, version 3 or later (see LICENSE). SPDX-License-Identifier: GPL-3.0-or-later
#include "als_licence.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>

namespace als {

namespace fs = std::filesystem;
static fs::path FsPath(const std::string& utf8) {
#ifdef _WIN32
  return fs::u8path(utf8);   // a Windows user name can have any characters
#else
  return fs::path(utf8);
#endif
}

// ---------------------------------------------------------------- JSON (just what Polar's answers need)

std::string JsonEscape(const std::string& s) {
  std::string o;
  for (unsigned char c : s) {
    switch (c) {
      case '"': o += "\\\""; break;
      case '\\': o += "\\\\"; break;
      case '\n': o += "\\n"; break;
      case '\r': o += "\\r"; break;
      case '\t': o += "\\t"; break;
      default:
        if (c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", c); o += b; }
        else o += (char)c;
    }
  }
  return o;
}

namespace {
struct Parser {
  const std::string& s; size_t i = 0;
  explicit Parser(const std::string& str) : s(str) {}
  void Ws() { while (i < s.size() && (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t')) i++; }
  bool String(std::string* out) {
    if (i >= s.size() || s[i] != '"') return false;
    i++;
    std::string v;
    while (i < s.size() && s[i] != '"') {
      char c = s[i++];
      if (c == '\\') {
        if (i >= s.size()) return false;
        char e = s[i++];
        switch (e) {
          case 'n': v += '\n'; break; case 't': v += '\t'; break; case 'r': v += '\r'; break;
          case 'b': v += '\b'; break; case 'f': v += '\f'; break;
          case 'u': {
            if (i + 4 > s.size()) return false;
            unsigned cp = (unsigned)std::strtoul(s.substr(i, 4).c_str(), nullptr, 16); i += 4;
            if (cp < 0x80) v += (char)cp;
            else if (cp < 0x800) { v += (char)(0xC0 | (cp >> 6)); v += (char)(0x80 | (cp & 0x3F)); }
            else { v += (char)(0xE0 | (cp >> 12)); v += (char)(0x80 | ((cp >> 6) & 0x3F)); v += (char)(0x80 | (cp & 0x3F)); }
            break;
          }
          default: v += e;
        }
      } else v += c;
    }
    if (i >= s.size()) return false;
    i++;
    if (out) *out = v;
    return true;
  }
  bool Value(std::string* str, bool* isString) {
    Ws();
    if (i >= s.size()) return false;
    if (isString) *isString = false;
    const char c = s[i];
    if (c == '"') { if (isString) *isString = true; return String(str); }
    if (c == '{' || c == '[') {
      const char close = c == '{' ? '}' : ']';
      i++; Ws();
      if (i < s.size() && s[i] == close) { i++; return true; }
      while (true) {
        if (c == '{') { Ws(); if (!String(nullptr)) return false; Ws(); if (i >= s.size() || s[i] != ':') return false; i++; }
        if (!Value(nullptr, nullptr)) return false;
        Ws();
        if (i < s.size() && s[i] == ',') { i++; continue; }
        if (i < s.size() && s[i] == close) { i++; return true; }
        return false;
      }
    }
    // number, true, false, null
    const size_t start = i;
    while (i < s.size() && (std::isalnum((unsigned char)s[i]) || s[i] == '-' || s[i] == '+' || s[i] == '.')) i++;
    return i > start;
  }
};
}  // namespace

bool JsonTopLevelStrings(const std::string& json, std::map<std::string, std::string>& out) {
  Parser p(json);
  p.Ws();
  if (p.i >= json.size() || json[p.i] != '{') return false;
  p.i++; p.Ws();
  if (p.i < json.size() && json[p.i] == '}') return true;
  while (true) {
    p.Ws();
    std::string key;
    if (!p.String(&key)) return false;
    p.Ws();
    if (p.i >= json.size() || json[p.i] != ':') return false;
    p.i++;
    std::string v; bool isStr = false;
    if (!p.Value(&v, &isStr)) return false;
    if (isStr) out[key] = v;
    p.Ws();
    if (p.i < json.size() && json[p.i] == ',') { p.i++; continue; }
    if (p.i < json.size() && json[p.i] == '}') return true;
    return false;
  }
}

// ---------------------------------------------------------------- DemoGate

void DemoGate::Reset(double sampleRate) { mRate = sampleRate > 0 ? sampleRate : 48000.0; mPos = 0; }

double DemoGate::GainAt(int64_t pos) const {
  const double period = kDemoPeriodSec * mRate, quietFrom = (kDemoPeriodSec - kDemoSilenceSec) * mRate;
  const double fade = std::max(1.0, kDemoFadeSec * mRate);
  const double t = std::fmod((double)pos, period);
  if (t < quietFrom - fade) {
    // fading back in at the start of a cycle (not the very first one)
    if (pos >= period && t < fade) return t / fade;
    return 1.0;
  }
  if (t < quietFrom) return (quietFrom - t) / fade;   // fading out
  return 0.0;
}

void DemoGate::Gains(bool licensed, float* gain, int n) {
  for (int k = 0; k < n; k++) gain[k] = licensed ? 1.f : (float)GainAt(mPos + k);
  mPos += n;
}

bool DemoGate::QuietAt(bool licensed, int offset) const {
  if (licensed) return false;
  const double period = kDemoPeriodSec * mRate, quietFrom = (kDemoPeriodSec - kDemoSilenceSec) * mRate;
  return std::fmod((double)(mPos + offset), period) >= quietFrom;
}

bool DemoGate::NoteMayStart(bool licensed, int offset) const {
  if (licensed) return true;
  return !QuietAt(false, offset) && !QuietAt(false, offset + (int)(0.050 * mRate));
}

bool DemoGate::QuietStartsIn(bool licensed, int nFrames, int& offset) const {
  if (licensed || nFrames <= 0) return false;
  if (QuietAt(false, 0) && (mPos == 0 || QuietAt(false, -1))) return false;   // already quiet
  for (int k = 0; k < nFrames; k++)
    if (QuietAt(false, k) && (mPos + k == 0 || !QuietAt(false, k - 1))) { offset = k; return true; }
  return false;
}

// ---------------------------------------------------------------- SHA-256 / HMAC (FIPS 180-4, RFC 2104)

namespace {
struct Sha256 {
  uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
  unsigned char buf[64]; size_t used = 0; uint64_t bits = 0;
  static uint32_t R(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
  void Block(const unsigned char* p) {
    static const uint32_t k[64] = {
      0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
      0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
      0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
      0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
      0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
      0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
      0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
    uint32_t w[64];
    for (int i = 0; i < 16; i++) w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (int i = 16; i < 64; i++)
      w[i] = w[i - 16] + (R(w[i - 15], 7) ^ R(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 7] + (R(w[i - 2], 17) ^ R(w[i - 2], 19) ^ (w[i - 2] >> 10));
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; i++) {
      const uint32_t t1 = hh + (R(e, 6) ^ R(e, 11) ^ R(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
      const uint32_t t2 = (R(a, 2) ^ R(a, 13) ^ R(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
      hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
  }
  void Add(const std::string& s) {
    for (unsigned char ch : s) { buf[used++] = ch; bits += 8; if (used == 64) { Block(buf); used = 0; } }
  }
  std::string Digest() {   // raw 32 bytes
    const uint64_t n = bits;
    buf[used++] = 0x80;
    if (used > 56) { while (used < 64) buf[used++] = 0; Block(buf); used = 0; }
    while (used < 56) buf[used++] = 0;
    for (int i = 7; i >= 0; i--) buf[used++] = (unsigned char)(n >> (8 * i));
    Block(buf);
    std::string out;
    for (uint32_t v : h) for (int i = 3; i >= 0; i--) out += (char)(v >> (8 * i));
    return out;
  }
};

std::string Hex(const std::string& raw) {
  static const char* d = "0123456789abcdef";
  std::string o;
  for (unsigned char c : raw) { o += d[c >> 4]; o += d[c & 15]; }
  return o;
}

std::string Sha256Raw(const std::string& s) { Sha256 h; h.Add(s); return h.Digest(); }

std::string HmacRaw(std::string key, const std::string& data) {
  if (key.size() > 64) key = Sha256Raw(key);
  key.resize(64, '\0');
  std::string in(64, '\0'), out(64, '\0');
  for (int i = 0; i < 64; i++) { in[i] = (char)(key[i] ^ 0x36); out[i] = (char)(key[i] ^ 0x5c); }
  return Sha256Raw(out + Sha256Raw(in + data));
}

// The shared part of the seal key, kept as two halves so it isn't one plain string in the binary. Each plug-in
// adds its own secret (LicenceConfig::secret) on top.
std::string BaseSecret() {
  static const unsigned char a[32] = { 0xa4, 0x43, 0xb3, 0xe1, 0x06, 0x53, 0x33, 0x7f, 0x09, 0xe2, 0x9c, 0x96, 0xa8, 0xc7, 0xa6, 0xe8, 0x15, 0xd3, 0xb7, 0x6a, 0x05, 0x5d, 0x05, 0x7f, 0xb9, 0xdf, 0x7d, 0x95, 0xcf, 0xdc, 0x9d, 0x9a };
  static const unsigned char b[32] = { 0x95, 0x6a, 0xd2, 0x72, 0x39, 0x77, 0x2f, 0x75, 0xa8, 0x00, 0x5b, 0x3a, 0xa4, 0xe1, 0x99, 0x00, 0x9d, 0x1d, 0x38, 0x68, 0xe5, 0xc9, 0x7c, 0x14, 0x6c, 0xce, 0xa3, 0xb3, 0xbd, 0x0a, 0xee, 0xde };
  std::string s(32, '\0');
  for (int i = 0; i < 32; i++) s[i] = (char)(a[i] ^ b[i]);
  return s;
}
}  // namespace

std::string Sha256Hex(const std::string& data) { return Hex(Sha256Raw(data)); }
std::string HmacSha256Hex(const std::string& key, const std::string& data) { return Hex(HmacRaw(key, data)); }

// ---------------------------------------------------------------- Licence

std::shared_ptr<Licence> Licence::ForPlugin(const LicenceConfig& config) {
  static std::mutex sMutex;
  static std::weak_ptr<Licence> sLicence;
  std::lock_guard<std::mutex> l(sMutex);
  std::shared_ptr<Licence> p = sLicence.lock();
  if (!p) { p = std::make_shared<Licence>(config, PlatformHttpPost, PlatformLicenceDir()); sLicence = p; }
  return p;
}

Licence::Licence(LicenceConfig config, HttpPost http, std::string dir, std::function<int64_t()> now, std::string machineId)
  : mConfig(std::move(config)), mHttp(std::move(http)), mDir(std::move(dir)), mNow(std::move(now)) {
  if (!mNow) mNow = [] { return (int64_t)std::chrono::duration_cast<std::chrono::seconds>(
                                 std::chrono::system_clock::now().time_since_epoch()).count(); };
  if (machineId.empty()) machineId = PlatformMachineId();
  mMachine = HmacSha256Hex(BaseSecret(), "machine|" + machineId).substr(0, 32);
  mWorker = std::thread([this] { Run(); });

  switch (Load()) {   // offline: the file alone decides
    case LoadResult::Valid:
      Set(State::Licensed, true, "Licensed on this computer.");
      break;
    case LoadResult::Invalid:   // copied from another computer, or changed. Left alone (not deleted): if the hardware
                                // ID ever can't be read, the real licence is still there next time.
      Set(State::Demo, false, "This computer isn't activated yet. Enter your licence key to unlock it.");
      break;
    case LoadResult::None:
      Set(State::Demo, false, "Demo: quiet for 2 seconds every 30 seconds. Enter your licence key to unlock it.");
      break;
  }
}

Licence::~Licence() {
  { std::lock_guard<std::mutex> l(mQueueMutex); mStop = true; }
  mQueueCv.notify_all();
  if (mWorker.joinable()) mWorker.join();
}

Licence::State Licence::GetState() const { std::lock_guard<std::mutex> l(mMutex); return mState; }
std::string Licence::Message() const { std::lock_guard<std::mutex> l(mMutex); return mMessage; }
std::string Licence::Key() const { std::lock_guard<std::mutex> l(mMutex); return mLicensed ? mRecord.key : std::string(); }

void Licence::Set(State s, bool licensed, std::string message) {
  { std::lock_guard<std::mutex> l(mMutex); mState = s; mMessage = std::move(message); }
  mLicensed.store(licensed, std::memory_order_relaxed);
  mGeneration.fetch_add(1, std::memory_order_relaxed);
}

void Licence::Post(std::function<void()> job) {
  { std::lock_guard<std::mutex> l(mQueueMutex); mQueue.push_back(std::move(job)); }
  mQueueCv.notify_all();
}

void Licence::Run() {
  while (true) {
    std::function<void()> job;
    {
      std::unique_lock<std::mutex> l(mQueueMutex);
      mQueueCv.wait(l, [this] { return mStop || !mQueue.empty(); });
      if (mStop) return;
      job = std::move(mQueue.front()); mQueue.pop_front(); mBusy = true;
    }
    job();
    { std::lock_guard<std::mutex> l(mQueueMutex); mBusy = false; }
    mIdleCv.notify_all();
  }
}

void Licence::WaitIdle() {
  std::unique_lock<std::mutex> l(mQueueMutex);
  mIdleCv.wait(l, [this] { return mQueue.empty() && !mBusy; });
}

void Licence::Activate(const std::string& keyIn) {
  std::string key = keyIn;
  while (!key.empty() && std::isspace((unsigned char)key.back())) key.pop_back();
  size_t b = 0; while (b < key.size() && std::isspace((unsigned char)key[b])) b++;
  key = key.substr(b);
  if (key.empty()) return;
  Set(State::Working, IsLicensed(), "Checking your key…");
  Post([this, key] { DoActivate(key); });
}

void Licence::Deactivate() {
  Set(State::Working, IsLicensed(), "Deactivating this computer…");
  Post([this] { DoDeactivate(); });
}

std::string Licence::RequestBody(const std::map<std::string, std::string>& fields) const {
  std::string b = "{";
  bool first = true;
  for (const auto& [k, v] : fields) {
    if (!first) b += ",";
    first = false;
    if (!v.empty() && v[0] == '{') b += "\"" + JsonEscape(k) + "\":" + v;    // an object, already JSON
    else b += "\"" + JsonEscape(k) + "\":\"" + JsonEscape(v) + "\"";
  }
  return b + "}";
}

static std::string Detail(const HttpResult& r) {
  std::map<std::string, std::string> f;
  if (JsonTopLevelStrings(r.body, f) && !f["detail"].empty()) return f["detail"];
  return {};
}

void Licence::DoActivate(std::string key) {
  if (mConfig.orgId.empty() || mConfig.benefitId.empty()) {
    Set(State::Demo, false, "Licensing isn't set up in this build yet.");
    return;
  }
  const std::string meta = "{\"plugin\":\"" + JsonEscape(mConfig.product) + "\",\"version\":\"" + JsonEscape(mConfig.version) +
                           "\",\"machine\":\"" + mMachine + "\"}";
  const HttpResult r = mHttp(mConfig.apiBase + "/v1/customer-portal/license-keys/activate",
    RequestBody({ { "key", key }, { "organization_id", mConfig.orgId }, { "label", PlatformComputerName() }, { "meta", meta } }));
  if (r.status < 0) { Set(State::Demo, false, "Couldn't reach the licence server. Check your internet connection and try again."); return; }
  if (r.status == 404) { Set(State::Demo, false, "That key wasn't recognised. Check it and try again."); return; }
  if (r.status == 403) {
    const std::string d = Detail(r);
    Set(State::Demo, false, "This key can't be activated on another computer" + (d.empty() ? std::string(".") : " (" + d + ").") +
        " Deactivate it on a computer you no longer use, in your Polar account, and try again.");
    return;
  }
  if (r.status == 429) { Set(State::Demo, false, "The licence server is busy. Wait a minute and try again."); return; }
  std::map<std::string, std::string> f;
  if (r.status < 200 || r.status >= 300 || !JsonTopLevelStrings(r.body, f) || f["id"].empty()) {
    Set(State::Demo, false, "The licence server gave an unexpected answer (" + std::to_string(r.status) + "). Try again later.");
    return;
  }
  { std::lock_guard<std::mutex> l(mMutex); mRecord = { key, f["id"], mMachine, 0 }; }
  DoValidate();
}

// Right after activating: is the key for this plug-in? Then seal the file, and this computer is licensed for good.
void Licence::DoValidate() {
  Record rec;
  { std::lock_guard<std::mutex> l(mMutex); rec = mRecord; }
  if (rec.key.empty()) return;
  const HttpResult r = mHttp(mConfig.apiBase + "/v1/customer-portal/license-keys/validate",
    RequestBody({ { "key", rec.key }, { "organization_id", mConfig.orgId }, { "benefit_id", mConfig.benefitId },
                  { "activation_id", rec.activationId } }));
  if (r.status >= 200 && r.status < 300) {
    { std::lock_guard<std::mutex> l(mMutex); mRecord.activatedAt = mNow(); }
    if (!Save()) {
      Set(State::Demo, false, "Couldn't save the licence on this computer. Check that your user folder is writable and try again.");
      return;
    }
    Set(State::Licensed, true, "Licensed on this computer.");
    return;
  }
  // Not licensed here: give the activation just made back, so it doesn't use up one of the key's computers.
  mHttp(mConfig.apiBase + "/v1/customer-portal/license-keys/deactivate",
        RequestBody({ { "key", rec.key }, { "organization_id", mConfig.orgId }, { "activation_id", rec.activationId } }));
  { std::lock_guard<std::mutex> l(mMutex); mRecord = {}; }
  if (r.status == 404) Set(State::Demo, false, "That key isn't for this plug-in, or it's no longer valid.");
  else if (r.status < 0) Set(State::Demo, false, "Couldn't reach the licence server. Check your internet connection and try again.");
  else Set(State::Demo, false, "The licence server gave an unexpected answer (" + std::to_string(r.status) + "). Try again later.");
}

void Licence::DoDeactivate() {
  Record rec;
  { std::lock_guard<std::mutex> l(mMutex); rec = mRecord; }
  if (!rec.key.empty()) {
    const HttpResult r = mHttp(mConfig.apiBase + "/v1/customer-portal/license-keys/deactivate",
      RequestBody({ { "key", rec.key }, { "organization_id", mConfig.orgId }, { "activation_id", rec.activationId } }));
    if (r.status < 0) {
      Set(IsLicensed() ? State::Licensed : State::Demo, IsLicensed(),
          "Couldn't reach the licence server, so this computer is still activated. Try again when you're online.");
      return;
    }
    // 204 = freed; 404 = already gone. Either way this computer is no longer licensed.
  }
  Erase();
  { std::lock_guard<std::mutex> l(mMutex); mRecord = {}; }
  Set(State::Demo, false, "Deactivated on this computer. Enter your key to use it here again.");
}

// ---------------------------------------------------------------- the activation file

std::string Licence::FilePath() const {
#ifdef _WIN32
  return mDir + "\\" + mConfig.product + ".json";
#else
  return mDir + "/" + mConfig.product + ".json";
#endif
}

std::string Licence::Seal(const Record& rec) const {
  const std::string key = HmacRaw(BaseSecret(), "seal|" + mConfig.product + "|" + mConfig.secret);
  return HmacSha256Hex(key, mConfig.product + "\n" + rec.key + "\n" + rec.activationId + "\n" + rec.machine + "\n" +
                            std::to_string(rec.activatedAt));
}

Licence::LoadResult Licence::Load() {
  std::ifstream in(FsPath(FilePath()), std::ios::binary);
  if (!in) return LoadResult::None;
  std::stringstream ss; ss << in.rdbuf();
  std::map<std::string, std::string> f;
  if (!JsonTopLevelStrings(ss.str(), f)) return LoadResult::Invalid;
  Record rec;
  rec.key = f["key"];
  rec.activationId = f["activation_id"];
  rec.machine = f["machine"];
  rec.activatedAt = std::strtoll(f["activated_at"].c_str(), nullptr, 10);
  if (rec.key.empty() || rec.activationId.empty() || rec.machine != mMachine || f["seal"] != Seal(rec))
    return LoadResult::Invalid;
  std::lock_guard<std::mutex> l(mMutex);
  mRecord = rec;
  return LoadResult::Valid;
}

bool Licence::Save() const {
  Record rec;
  { std::lock_guard<std::mutex> l(mMutex); rec = mRecord; }
  std::error_code ec;
  fs::create_directories(FsPath(mDir), ec);
  const fs::path path = FsPath(FilePath()), tmp = FsPath(FilePath() + ".tmp");
  {
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << "{\"product\":\"" << JsonEscape(mConfig.product) << "\",\"key\":\"" << JsonEscape(rec.key)
        << "\",\"activation_id\":\"" << JsonEscape(rec.activationId) << "\",\"machine\":\"" << rec.machine
        << "\",\"activated_at\":\"" << rec.activatedAt << "\",\"seal\":\"" << Seal(rec) << "\"}\n";
    if (!out) return false;
  }
  fs::rename(tmp, path, ec);   // replaces the old file
  return !ec;
}

void Licence::Erase() const { std::error_code ec; fs::remove(FsPath(FilePath()), ec); }

}  // namespace als
