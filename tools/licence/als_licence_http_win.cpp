// Copyright (c) 2026 alittlesound studios LLC.
// Released in this repository under the GNU GPL, version 3 or later (see LICENSE). SPDX-License-Identifier: GPL-3.0-or-later
// HTTPS POST (WinHTTP), licence folder and computer name on Windows.
#include "als_licence.h"

#ifndef NOMINMAX
  #define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#include <shlobj.h>
#include <vector>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "advapi32.lib")

namespace als {

static std::wstring Wide(const std::string& s) {
  if (s.empty()) return {};
  const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
  std::wstring w(n, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
  return w;
}

static std::string Narrow(const wchar_t* w) {
  if (!w || !*w) return {};
  const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
  std::string s(n > 0 ? n - 1 : 0, '\0');
  if (n > 1) WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
  return s;
}

HttpResult PlatformHttpPost(const std::string& url, const std::string& jsonBody) {
  HttpResult r;
  const std::wstring wurl = Wide(url);
  URL_COMPONENTS uc = {}; uc.dwStructSize = sizeof uc;
  wchar_t host[256] = {}, path[1024] = {};
  uc.lpszHostName = host; uc.dwHostNameLength = 255;
  uc.lpszUrlPath = path; uc.dwUrlPathLength = 1023;
  if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &uc)) { r.error = "bad URL"; return r; }

  HINTERNET s = WinHttpOpen(L"alittlesound-licence/1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!s) { r.error = "WinHttpOpen failed"; return r; }
  WinHttpSetTimeouts(s, 10000, 10000, 10000, 15000);
  HINTERNET c = WinHttpConnect(s, host, uc.nPort, 0);
  HINTERNET q = c ? WinHttpOpenRequest(c, L"POST", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                       uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) : nullptr;
  const wchar_t* headers = L"Content-Type: application/json\r\nAccept: application/json\r\nPolar-Version: 2026-10\r\n";
  if (q && WinHttpSendRequest(q, headers, (DWORD)-1L, (LPVOID)jsonBody.data(), (DWORD)jsonBody.size(), (DWORD)jsonBody.size(), 0)
        && WinHttpReceiveResponse(q, nullptr)) {
    DWORD status = 0, len = sizeof status;
    WinHttpQueryHeaders(q, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &len, WINHTTP_NO_HEADER_INDEX);
    r.status = (int)status;
    DWORD avail = 0;
    while (WinHttpQueryDataAvailable(q, &avail) && avail > 0) {
      std::vector<char> buf(avail);
      DWORD got = 0;
      if (!WinHttpReadData(q, buf.data(), avail, &got) || got == 0) break;
      r.body.append(buf.data(), got);
    }
  } else {
    r.status = -1;
    r.error = "network error " + std::to_string(GetLastError());
  }
  if (q) WinHttpCloseHandle(q);
  if (c) WinHttpCloseHandle(c);
  WinHttpCloseHandle(s);
  return r;
}

std::string PlatformLicenceDir() {
  PWSTR p = nullptr;
  std::string base;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &p))) base = Narrow(p);
  if (p) CoTaskMemFree(p);
  if (base.empty()) { const char* a = getenv("APPDATA"); base = a ? a : "."; }
  return base + "\\alittlesound\\Licences";
}

std::string PlatformComputerName() {
  wchar_t name[MAX_COMPUTERNAME_LENGTH + 1] = {};
  DWORD n = MAX_COMPUTERNAME_LENGTH + 1;
  if (!GetComputerNameW(name, &n)) return "PC";
  return Narrow(name);
}

// Windows' MachineGuid, made when Windows is installed (the 64-bit registry view, also from a 32-bit host).
std::string PlatformMachineId() {
  wchar_t buf[128] = {};
  DWORD size = sizeof buf;
  if (RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", L"MachineGuid",
                   RRF_RT_REG_SZ | RRF_SUBKEY_WOW6464KEY, nullptr, buf, &size) != ERROR_SUCCESS) return {};
  return Narrow(buf);
}

}  // namespace als
