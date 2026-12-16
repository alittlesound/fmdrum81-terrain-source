// Copyright (c) 2026 alittlesound studios LLC.
// Released in this repository under the GNU GPL, version 3 or later (see LICENSE). SPDX-License-Identifier: GPL-3.0-or-later
// Tests for tools/licence: SHA-256/HMAC, the sealed activation file (tied to the computer, works offline for good),
// Polar's answers (from a fake server) and the demo's quiet stretches. No network.
//   c++ -std=c++17 -I tools/licence tools/licence/als_licence.cpp tools/licence/tests/licence_test.cpp -o /tmp/lt && /tmp/lt
#include "als_licence.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace als {   // the platform functions aren't used here (ForPlugin isn't called)
HttpResult PlatformHttpPost(const std::string&, const std::string&) { return {}; }
std::string PlatformLicenceDir() { return "."; }
std::string PlatformComputerName() { return "test-computer"; }
std::string PlatformMachineId() { return "this-computer"; }
}

using namespace als;
static int gFails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); gFails++; } } while (0)

struct FakePolar {
  struct Call { std::string url, body; };
  std::vector<Call> calls;
  int activate = 200, validate = 200, deactivate = 204;   // -1 = unreachable
  HttpResult operator()(const std::string& url, const std::string& body) {
    calls.push_back({ url, body });
    HttpResult r;
    auto ends = [&](const char* e) { return url.size() >= std::strlen(e) && url.compare(url.size() - std::strlen(e), std::strlen(e), e) == 0; };
    if (ends("/activate")) { r.status = activate; r.body = activate == 200 ? R"({"license_key":{"id":"lk-1","status":"granted"},"id":"act-42","label":"x"})" : R"({"detail":"License key activation limit reached"})"; }
    else if (ends("/validate")) { r.status = validate; r.body = validate == 200 ? R"({"id":"lk-1","status":"granted","usage":0})" : R"({"detail":"not found"})"; }
    else if (ends("/deactivate")) { r.status = deactivate; }
    if (r.status < 0) { r.error = "offline"; r.body.clear(); }
    return r;
  }
};

int main() {
  // ---- JSON
  {
    std::map<std::string, std::string> f;
    CHECK(JsonTopLevelStrings(R"({"license_key":{"id":"nested","x":[1,2,{"id":"deep"}]},"id":"top","n":3,"t":true,"s":"a\"bé"})", f));
    CHECK(f["id"] == "top");
    CHECK(f["s"] == "a\"b\xC3\xA9");
    CHECK(f.count("n") == 0);
    std::map<std::string, std::string> g;
    CHECK(!JsonTopLevelStrings("not json", g));
    CHECK(JsonEscape("a\"b\\c\n") == "a\\\"b\\\\c\\n");
  }

  // ---- SHA-256 (FIPS 180-2 examples) and HMAC-SHA-256 (RFC 4231 cases 2 and 6)
  {
    CHECK(Sha256Hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(Sha256Hex("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(Sha256Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK(Sha256Hex(std::string(1000000, 'a')) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    CHECK(HmacSha256Hex("Jefe", "what do ya want for nothing?") == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
    CHECK(HmacSha256Hex(std::string(131, '\xaa'), "Test Using Larger Than Block-Size Key - Hash Key First") ==
          "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54");
  }

  const std::filesystem::path dir = std::filesystem::temp_directory_path() / "als-licence-test";
  std::filesystem::remove_all(dir);
  int64_t clock = 1'800'000'000;
  auto now = [&clock] { return clock; };
  LicenceConfig cfg { "Halo", "1.1.2", "org-1", "ben-halo", "https://sandbox-api.polar.sh", "halo-secret" };
  const auto file = dir / "Halo.json";
  auto readFile = [&] { std::ifstream in(file, std::ios::binary); std::stringstream ss; ss << in.rdbuf(); return ss.str(); };
  auto writeFile = [&](const std::string& t) { std::ofstream out(file, std::ios::binary | std::ios::trunc); out << t; };
  auto replaced = [](std::string t, const std::string& a, const std::string& b) {
    const size_t i = t.find(a); if (i != std::string::npos) t.replace(i, a.size(), b); return t; };

  // ---- a new computer: demo, then a key unlocks it
  {
    FakePolar polar;
    Licence lic(cfg, std::ref(polar), dir.string(), now);
    lic.WaitIdle();
    CHECK(!lic.IsLicensed());
    CHECK(lic.GetState() == Licence::State::Demo);
    CHECK(polar.calls.empty());
    lic.Activate("  HALO-1234-ABCD \n");
    lic.WaitIdle();
    CHECK(lic.IsLicensed());
    CHECK(polar.calls.size() == 2);
    CHECK(polar.calls[0].url == "https://sandbox-api.polar.sh/v1/customer-portal/license-keys/activate");
    CHECK(polar.calls[0].body.find("\"key\":\"HALO-1234-ABCD\"") != std::string::npos);
    CHECK(polar.calls[0].body.find("\"organization_id\":\"org-1\"") != std::string::npos);
    CHECK(polar.calls[0].body.find("\"label\":\"test-computer\"") != std::string::npos);
    CHECK(polar.calls[0].body.find("\"meta\":{\"plugin\":\"Halo\",\"version\":\"1.1.2\",\"machine\":\"") != std::string::npos);
    CHECK(polar.calls[0].body.find("this-computer") == std::string::npos);   // only the code goes out, not the ID
    CHECK(polar.calls[1].body.find("\"activation_id\":\"act-42\"") != std::string::npos);
    CHECK(polar.calls[1].body.find("\"benefit_id\":\"ben-halo\"") != std::string::npos);
    CHECK(polar.calls[1].body.find("\"label\"") == std::string::npos);
    CHECK(std::filesystem::exists(file));
    CHECK(lic.Key() == "HALO-1234-ABCD");
  }

  const std::string good = readFile();
  CHECK(good.find("\"seal\":\"") != std::string::npos);
  CHECK(good.find("this-computer") == std::string::npos);
  CHECK(good.find("validated_at") == std::string::npos);

  // ---- every later load, even years later: licensed at once, and never online again
  {
    FakePolar polar; polar.validate = 404;   // even if Polar would now say no (refunded): it isn't asked
    clock += 3 * 365 * 86400;
    Licence lic(cfg, std::ref(polar), dir.string(), now);
    CHECK(lic.IsLicensed());
    lic.WaitIdle();
    CHECK(polar.calls.empty());
    CHECK(lic.Key() == "HALO-1234-ABCD");
  }

  // ---- the file copied to another computer: demo, no network (the file is left alone)
  {
    FakePolar polar;
    Licence lic(cfg, std::ref(polar), dir.string(), now, "another-computer");
    lic.WaitIdle();
    CHECK(!lic.IsLicensed());
    CHECK(polar.calls.empty());
    CHECK(lic.Message().find("isn't activated yet") != std::string::npos);
    CHECK(std::filesystem::exists(file));
  }
  // ...and back on this computer it's still licensed
  {
    FakePolar polar;
    Licence lic(cfg, std::ref(polar), dir.string(), now);
    CHECK(lic.IsLicensed());
  }

  // ---- an edited file doesn't unlock it: another key, another machine code, a new date, no seal
  {
    const std::string machine = good.substr(good.find("\"machine\":\"") + 11, 32);
    const std::string edits[] = {
      replaced(good, "HALO-1234-ABCD", "HALO-9999-ABCD"),
      replaced(good, machine, std::string(32, '0')),
      replaced(good, "\"activated_at\":\"", "\"activated_at\":\"1"),
      replaced(good, "\"seal\":\"", "\"x\":\""),
      "not json",
    };
    for (const std::string& e : edits) {
      CHECK(e != good);
      writeFile(e);
      FakePolar polar;
      Licence lic(cfg, std::ref(polar), dir.string(), now);
      CHECK(!lic.IsLicensed());
      CHECK(polar.calls.empty());
    }
    // the same file is no good to another plug-in, or to this one built with another secret
    LicenceConfig other = cfg; other.secret = "other-secret";
    writeFile(good);
    { FakePolar polar; Licence lic(other, std::ref(polar), dir.string(), now); CHECK(!lic.IsLicensed()); }
    // and the untouched file still works
    writeFile(good);
    { FakePolar polar; Licence lic(cfg, std::ref(polar), dir.string(), now); CHECK(lic.IsLicensed()); }
    std::filesystem::remove(file);
  }

  // ---- wrong key, and the activation limit
  {
    FakePolar polar; polar.activate = 404;
    Licence lic(cfg, std::ref(polar), dir.string(), now);
    lic.Activate("NOPE"); lic.WaitIdle();
    CHECK(!lic.IsLicensed());
    CHECK(lic.Message().find("wasn't recognised") != std::string::npos);
    polar.activate = 403;
    lic.Activate("HALO-1"); lic.WaitIdle();
    CHECK(!lic.IsLicensed());
    CHECK(lic.Message().find("activation limit reached") != std::string::npos);
    polar.activate = -1;
    lic.Activate("HALO-1"); lic.WaitIdle();
    CHECK(lic.Message().find("Couldn't reach") != std::string::npos);
    CHECK(!std::filesystem::exists(file));
  }

  // ---- a key for another plug-in activates but doesn't validate for this benefit
  {
    FakePolar polar; polar.validate = 404;
    Licence lic(cfg, std::ref(polar), dir.string(), now);
    lic.Activate("MELO-1"); lic.WaitIdle();
    CHECK(!lic.IsLicensed());
    CHECK(lic.Message().find("isn't for this plug-in") != std::string::npos);
    CHECK(polar.calls.size() == 3);   // activate, validate, then deactivate: the other key's slot is given back
    CHECK(polar.calls.back().url.find("/deactivate") != std::string::npos);
    CHECK(!std::filesystem::exists(file));
  }

  // ---- activated, but the check right after couldn't reach Polar: not licensed, and the slot is given back
  {
    FakePolar polar; polar.validate = -1;
    Licence lic(cfg, std::ref(polar), dir.string(), now);
    lic.Activate("HALO-1"); lic.WaitIdle();
    CHECK(!lic.IsLicensed());
    CHECK(lic.Message().find("Couldn't reach") != std::string::npos);
    CHECK(polar.calls.size() == 3);
    CHECK(polar.calls.back().url.find("/deactivate") != std::string::npos);
    CHECK(!std::filesystem::exists(file));
  }

  // ---- deactivate: offline keeps it, online frees it
  {
    FakePolar polar;
    Licence lic(cfg, std::ref(polar), dir.string(), now);
    lic.Activate("HALO-1"); lic.WaitIdle();
    CHECK(lic.IsLicensed());
    polar.deactivate = -1;
    lic.Deactivate(); lic.WaitIdle();
    CHECK(lic.IsLicensed());
    CHECK(std::filesystem::exists(file));
    polar.deactivate = 204;
    lic.Deactivate(); lic.WaitIdle();
    CHECK(!lic.IsLicensed());
    CHECK(!std::filesystem::exists(file));
    CHECK(polar.calls.back().url.find("/deactivate") != std::string::npos);
  }

  // ---- not configured
  {
    FakePolar polar;
    LicenceConfig none = cfg; none.orgId.clear();
    Licence lic(none, std::ref(polar), dir.string(), now);
    lic.Activate("X"); lic.WaitIdle();
    CHECK(!lic.IsLicensed());
    CHECK(polar.calls.empty());
  }

  // ---- DemoGate at 48 kHz: sound for 28 s, quiet for 2 s, every 30 s, with 10 ms fades
  {
    const double sr = 48000;
    DemoGate g; g.Reset(sr);
    std::vector<float> gain((size_t)(65 * sr));
    for (size_t i = 0; i < gain.size(); i += 512) g.Gains(false, gain.data() + i, (int)std::min<size_t>(512, gain.size() - i));
    auto at = [&](double t) { return gain[(size_t)(t * sr)]; };
    CHECK(at(0.0) == 1.f);
    CHECK(at(27.5) == 1.f);
    CHECK(at(27.995) > 0.f && at(27.995) < 1.f);   // fading out
    CHECK(at(28.0) == 0.f);
    CHECK(at(29.99) == 0.f);
    CHECK(at(30.005) > 0.f && at(30.005) < 1.f);   // fading in
    CHECK(at(30.5) == 1.f);
    CHECK(at(58.5) == 0.f);
    CHECK(at(60.5) == 1.f);
    int quiet = 0; for (float v : gain) if (v == 0.f) quiet++;
    CHECK(std::abs(quiet / sr - 4.0) < 0.05);       // two quiet stretches of ~2 s in 65 s
    for (size_t i = 1; i < gain.size(); i++) CHECK(std::fabs(gain[i] - gain[i - 1]) <= 1.f / 480.f + 1e-6f);   // no jumps

    DemoGate lic; lic.Reset(sr);
    std::vector<float> one(1000);
    bool allOne = true;
    for (int b = 0; b < 3000; b++) { lic.Gains(true, one.data(), 1000); for (float v : one) allOne &= v == 1.f; }
    CHECK(allOne);

    // MIDI: where the quiet stretch starts in a block, and quiet inside it
    DemoGate m; m.Reset(sr);
    int found = -1, blocks = 0; int64_t pos = 0;
    while (blocks < 10000) {
      int off;
      if (m.QuietStartsIn(false, 512, off)) { found = (int)(pos + off); break; }
      m.Advance(512); pos += 512; blocks++;
    }
    CHECK(found == (int)(28 * sr));
    CHECK(!m.QuietStartsIn(true, 512, found));
    m.Advance(512);
    CHECK(m.QuietAt(false, 0));
    CHECK(!m.QuietAt(true, 0));
    int dummy;
    CHECK(!m.QuietStartsIn(false, 512, dummy));   // already quiet: no new start
    DemoGate n; n.Reset(sr);
    CHECK(n.NoteMayStart(false, (int)(27.9 * sr)));
    CHECK(!n.NoteMayStart(false, (int)(27.96 * sr)));   // 40 ms before the quiet: would be cut at once
    CHECK(!n.NoteMayStart(false, (int)(29.0 * sr)));
    CHECK(n.NoteMayStart(false, (int)(30.0 * sr)));
    CHECK(n.NoteMayStart(true, (int)(29.0 * sr)));
  }

  std::filesystem::remove_all(dir);
  std::printf(gFails ? "%d FAILED\n" : "all licence tests passed\n", gFails);
  return gFails ? 1 : 0;
}
