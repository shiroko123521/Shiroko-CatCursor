#pragma once
// Built-in updater for CatCursor. All trust decisions are anchored in this
// binary: the release manifest must carry a valid RSA-2048/SHA-256 signature
// made by the offline update key, then the archive SHA-256 and size must match.
#include <windows.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace catup {
inline thread_local long rsaDebugStatus = 0;
inline constexpr wchar_t CURRENT_VERSION[] = L"1.1.4";
inline constexpr wchar_t OWNER_REPO[] = L"shiroko123521/Shiroko-CatCursor";
enum Route { Official = 0, Mirror = 1, Auto = 2 };
enum Result { NoUpdate = 0, Ready = 1, Failed = 2 };
inline std::atomic<int> gProgress{-1};

struct Manifest {
    std::wstring version, filename;
    std::string sha256;
    unsigned long long size = 0;
};
struct Outcome {
    Result result = Failed;
    std::wstring version, exePath;
};

inline std::vector<uint8_t> decodeB64(const std::string& s) {
    static const signed char tab[256] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
        -1,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1
    };
    std::vector<uint8_t> out; int val = 0, bits = -8;
    for (unsigned char c : s) {
        if (c == '=' || c == '\r' || c == '\n') continue;
        int d = tab[c]; if (d < 0) return {};
        val = (val << 6) + d; bits += 6;
        if (bits >= 0) { out.push_back(static_cast<uint8_t>((val >> bits) & 255)); bits -= 8; }
    }
    return out;
}

inline std::vector<uint8_t> sha256(const uint8_t* data, size_t len) {
    std::vector<uint8_t> digest(32); BCRYPT_ALG_HANDLE alg = nullptr; BCRYPT_HASH_HANDLE hash = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return {};
    bool ok = BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) == 0;
    if (ok && len) ok = BCryptHashData(hash, const_cast<PUCHAR>(data), static_cast<ULONG>(len), 0) == 0;
    if (ok) ok = BCryptFinishHash(hash, digest.data(), static_cast<ULONG>(digest.size()), 0) == 0;
    if (hash) BCryptDestroyHash(hash); if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    return ok ? digest : std::vector<uint8_t>{};
}
inline std::string hexOf(const std::vector<uint8_t>& b) {
    static const char* x = "0123456789abcdef"; std::string s;
    for (uint8_t v : b) { s.push_back(x[v >> 4]); s.push_back(x[v & 15]); }
    return s;
}
inline bool sha256File(const std::wstring& path, std::string& outHex) {
    std::ifstream f(std::filesystem::path(path), std::ios::binary); if (!f) return false;
    BCRYPT_ALG_HANDLE alg = nullptr; BCRYPT_HASH_HANDLE hash = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return false;
    bool ok = BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) == 0;
    std::vector<char> buf(65536);
    while (ok && f) {
        f.read(buf.data(), static_cast<std::streamsize>(buf.size()));
        std::streamsize n = f.gcount(); if (n > 0) ok = BCryptHashData(hash, reinterpret_cast<PUCHAR>(buf.data()), static_cast<ULONG>(n), 0) == 0;
    }
    std::vector<uint8_t> digest(32);
    if (ok) ok = BCryptFinishHash(hash, digest.data(), 32, 0) == 0;
    if (hash) BCryptDestroyHash(hash); if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    if (ok) outHex = hexOf(digest); return ok;
}

// RSA-2048 public key. The private half stays offline and is never packaged.
inline const char* RSA_MOD_B64 = "y/n7zj3j7O+nIx1B+wrgd3XdGmH1TvDir9ge/zEhOJtZ3ZkcW7yAX1+xPuEN8/RBi4GYosWmqznxx/MIbexljeer3MdDJikVS6RC+h+Mk0OrHpSOAZZ4agcs3LL2JvPyq8yeCSiCZiJ62bSVeQ0aBY4O6IobXm9f8MidGXZNsj5Okrnn3dnMq9FUQ7qh6/GYeS/HAs/RuWMcFtyDKy/Xx1jT0gIY8SbomCW7TxSnqh1JNrvtzRf+UAY7oPFHIFiJYZ7K7q9hXqoqsStIUmaS+Dh9RUEjzLcc9/rudEoAP9cGMzP4cJMlytjr/42/xpKfTW3wgsncdpwhclX9vMsk1Q==";
inline bool verifyManifestSignature(const std::string& signedBytes, const std::vector<uint8_t>& sig) {
    auto mod = decodeB64(RSA_MOD_B64); auto exp = decodeB64("AQAB");
    if (mod.size() != 256 || exp.size() != 3 || sig.size() != 256) return false;
    auto digest = sha256(reinterpret_cast<const uint8_t*>(signedBytes.data()), signedBytes.size());
    if (digest.size() != 32) return false;
    std::vector<uint8_t> blob(sizeof(BCRYPT_RSAKEY_BLOB) + exp.size() + mod.size());
    auto* h = reinterpret_cast<BCRYPT_RSAKEY_BLOB*>(blob.data());
    h->Magic = BCRYPT_RSAPUBLIC_MAGIC; h->BitLength = 2048; h->cbPublicExp = static_cast<ULONG>(exp.size());
    h->cbModulus = static_cast<ULONG>(mod.size()); h->cbPrime1 = 0; h->cbPrime2 = 0;
    std::memcpy(blob.data() + sizeof(BCRYPT_RSAKEY_BLOB), exp.data(), exp.size());
    std::memcpy(blob.data() + sizeof(BCRYPT_RSAKEY_BLOB) + exp.size(), mod.data(), mod.size());
    BCRYPT_ALG_HANDLE alg = nullptr; BCRYPT_KEY_HANDLE key = nullptr;
    NTSTATUS st = BCryptOpenAlgorithmProvider(&alg, BCRYPT_RSA_ALGORITHM, nullptr, 0);
    rsaDebugStatus = st;
    bool ok = st == 0;
    if (ok) { st = BCryptImportKeyPair(alg, nullptr, BCRYPT_RSAPUBLIC_BLOB, &key, blob.data(), static_cast<ULONG>(blob.size()), 0); rsaDebugStatus = st; ok = st == 0; }
    if (ok) {
        BCRYPT_PKCS1_PADDING_INFO pad{}; pad.pszAlgId = BCRYPT_SHA256_ALGORITHM;
        st = BCryptVerifySignature(key, &pad, digest.data(), 32, const_cast<PUCHAR>(sig.data()), static_cast<ULONG>(sig.size()), BCRYPT_PAD_PKCS1); rsaDebugStatus = st; ok = st == 0;
    }
    if (key) BCryptDestroyKey(key); if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

inline std::vector<int> versionParts(const std::wstring& v) {
    std::vector<int> p{0,0,0,0}; int i = 0;
    for (size_t k = 0; k < v.size() && i < 4; ++k) {
        if (v[k] >= L'0' && v[k] <= L'9') p[i] = p[i] * 10 + (v[k] - L'0');
        else if (v[k] == L'.') ++i; else return {};
    }
    return p;
}
inline bool isNewer(const std::wstring& v) {
    auto a = versionParts(v), b = versionParts(CURRENT_VERSION); if (a.empty()) return false;
    return std::lexicographical_compare(b.begin(), b.end(), a.begin(), a.end());
}
inline bool validVersion(const std::wstring& v) {
    auto p = versionParts(v); return !p.empty() && v.find(L'.') != std::wstring::npos;
}
inline bool validFilename(const std::wstring& f) {
    if (f.empty() || f.size() > 100) return false;
    for (wchar_t c : f) if (!((c >= L'0' && c <= L'9') || (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') || c == L'.' || c == L'-' || c == L'_')) return false;
    return f.find(L"..") == std::wstring::npos;
}
inline bool parseAndVerify(const std::string& raw, Manifest& m, std::wstring& outVersion) {
    size_t sigPos = raw.rfind("signature="); if (sigPos == std::string::npos || sigPos == 0) return false;
    std::string sigb64 = raw.substr(sigPos + 10); while (!sigb64.empty() && (sigb64.back() == '\r' || sigb64.back() == '\n')) sigb64.pop_back();
    if (!verifyManifestSignature(raw.substr(0, sigPos), decodeB64(sigb64))) return false;
    std::string utf8 = raw.substr(0, sigPos); std::string ascii(utf8.begin(), utf8.end());
    if (ascii.rfind("CATCURSOR-UPDATE-1\r\n", 0) != 0 && ascii.rfind("CATCURSOR-UPDATE-1\n", 0) != 0) return false;
    std::string ver, file, sha; unsigned long long sz = 0; bool haveV = false, haveF = false, haveS = false, haveZ = false;
    size_t pos = 0;
    while (pos < ascii.size()) {
        size_t e = ascii.find('\n', pos); if (e == std::string::npos) e = ascii.size();
        std::string line = ascii.substr(pos, e - pos); if (!line.empty() && line.back() == '\r') line.pop_back();
        auto eq = line.find('='); if (eq != std::string::npos) {
            std::string k = line.substr(0, eq), val = line.substr(eq + 1);
            if (k == "version") { ver = val; haveV = !ver.empty(); }
            else if (k == "file") { file = val; haveF = !file.empty(); }
            else if (k == "sha256") { sha = val; haveS = sha.size() == 64; }
            else if (k == "size") { try { sz = std::stoull(val); haveZ = sz > 100000 && sz < 500000000ULL; } catch (...) {} }
        }
        pos = e + 1;
    }
    if (!haveV || !haveF || !haveS || !haveZ) return false;
    for (char& c : sha) { if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32); if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false; }
    outVersion.assign(ver.begin(), ver.end()); m.version = outVersion; m.sha256 = sha; m.size = sz;
    m.filename.assign(file.begin(), file.end());
    return validVersion(m.version) && validFilename(m.filename);
}

inline bool httpGet(const std::wstring& url, std::string* textOut, const std::wstring& dest, size_t maxBytes = 0,
                    unsigned long long expectedBytes = 0, int progressBase = -1, int progressSpan = 0) {
    if (url.size() >= 2048) return false;
    HINTERNET session = WinHttpOpen(L"CatCursor-Updater/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) return false;
    WinHttpSetTimeouts(session, 3500, 3500, 7000, 18000);
    wchar_t ubuf[2048]{}; wcscpy_s(ubuf, url.c_str()); URL_COMPONENTS uc{}; uc.dwStructSize = sizeof(uc);
    wchar_t host[256]{}, path[1600]{}; uc.lpszHostName = host; uc.dwHostNameLength = 255; uc.lpszUrlPath = path; uc.dwUrlPathLength = 1599;
    bool ok = WinHttpCrackUrl(ubuf, 0, 0, &uc) != FALSE;
    HINTERNET conn = nullptr, req = nullptr; std::ofstream out; bool sink = !dest.empty();
    if (ok) {
        conn = WinHttpConnect(session, host, uc.nPort, 0); if (!conn) ok = false;
    }
    if (ok) {
        req = WinHttpOpenRequest(conn, L"GET", path, nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
        if (!req || !WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse(req, nullptr)) ok = false;
    }
    DWORD status = 0, sl = sizeof(status);
    if (ok && (!WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &sl, WINHTTP_NO_HEADER_INDEX) || status != 200)) ok = false;
    if (ok && sink) { std::error_code ec; if (!dest.empty()) std::filesystem::create_directories(std::filesystem::path(dest).parent_path(), ec); out.open(std::filesystem::path(dest), std::ios::binary | std::ios::trunc); if (!out) ok = false; }
    std::string text; char buf[65536];
    unsigned long long written = 0;
    while (ok) {
        DWORD got = 0; if (!WinHttpReadData(req, buf, sizeof(buf), &got)) { ok = false; break; }
        if (!got) break;
        if (sink) {
            out.write(buf, got); if (!out) ok = false;
            written += static_cast<unsigned long long>(got);
            if (expectedBytes > 0 && progressBase >= 0 && progressSpan > 0) {
                double ratio = static_cast<double>(std::min<unsigned long long>(written, expectedBytes)) /
                               static_cast<double>(expectedBytes);
                gProgress.store(progressBase + static_cast<int>(ratio * progressSpan));
            }
        }
        else { if (text.size() + got > 131072) { ok = false; break; } text.append(buf, got); }
    }
    if (sink) out.close(); if (req) WinHttpCloseHandle(req); if (conn) WinHttpCloseHandle(conn); if (session) WinHttpCloseHandle(session);
    if (ok && !sink && textOut) *textOut = std::move(text);
    return ok;
}

inline std::vector<std::wstring> manifestUrls(Route route) {
    std::wstring official = std::wstring(L"https://github.com/") + OWNER_REPO + L"/releases/latest/download/Update.txt";
    std::vector<std::wstring> out;
    // Verified public mirrors. They are only transports; the manifest signature
    // above is checked before any URL or hash from the response is trusted.
    const wchar_t* mirrors[] = {L"https://gh-proxy.com/", L"https://ghproxy.net/"};
    if (route == Mirror || route == Auto) for (auto* m : mirrors) out.push_back(std::wstring(m) + official);
    if (route == Official || route == Auto) out.push_back(official);
    return out;
}
inline std::vector<std::wstring> downloadUrls(Route route, const Manifest& m) {
    std::wstring official = std::wstring(L"https://github.com/") + OWNER_REPO + L"/releases/download/v" + m.version + L"/" + m.filename;
    std::vector<std::wstring> out; const wchar_t* mirrors[] = {L"https://gh-proxy.com/", L"https://ghproxy.net/"};
    if (route == Mirror || route == Auto) for (auto* m2 : mirrors) out.push_back(std::wstring(m2) + official);
    if (route == Official || route == Auto) out.push_back(official);
    return out;
}

inline std::wstring updateBaseDir() {
    wchar_t b[MAX_PATH * 4]{}; DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", b, static_cast<DWORD>(std::size(b)));
    if (!n || n >= std::size(b)) return L"";
    return std::wstring(b, n) + L"\\Shiroko-CatCursor\\updates";
}

inline Outcome performUpdate(Route route) {
    Outcome oc; Manifest man; bool found = false;
    gProgress.store(1);
    for (const auto& url : manifestUrls(route)) {
        std::string raw; if (!httpGet(url, &raw, L"") || raw.empty()) continue;
        Manifest m; std::wstring v; if (!parseAndVerify(raw, m, v)) continue;
        if (!isNewer(v)) { oc.result = NoUpdate; oc.version = v; gProgress.store(100); return oc; }
        man = m; found = true; break;
    }
    if (!found) { gProgress.store(-1); return oc; }
    gProgress.store(15);
    std::wstring base = updateBaseDir(); if (base.empty()) return oc;
    std::error_code ec; std::filesystem::create_directories(std::filesystem::path(base), ec);
    std::wstring zipPath = base + L"\\" + man.filename + L".part", goodZip;
    for (const auto& url : downloadUrls(route, man)) {
        DeleteFileW(zipPath.c_str());
        if (!httpGet(url, nullptr, zipPath, 0, man.size, 20, 70)) continue;
        WIN32_FILE_ATTRIBUTE_DATA fa{}; if (!GetFileAttributesExW(zipPath.c_str(), GetFileExInfoStandard, &fa)) continue;
        unsigned long long size = (static_cast<unsigned long long>(fa.nFileSizeHigh) << 32) | fa.nFileSizeLow;
        std::string digest; if (size != man.size || !sha256File(zipPath, digest) || digest != man.sha256) continue;
        goodZip = zipPath; gProgress.store(92); break;
    }
    if (goodZip.empty()) { DeleteFileW(zipPath.c_str()); gProgress.store(-1); return oc; }
    gProgress.store(95);
    std::wstring stage = base + L"\\v" + man.version;
    std::filesystem::remove_all(std::filesystem::path(stage), ec); std::filesystem::create_directories(std::filesystem::path(stage), ec);
    wchar_t sys[MAX_PATH * 2]{}; GetSystemDirectoryW(sys, static_cast<UINT>(std::size(sys)));
    std::wstring tar = std::wstring(sys) + L"\\tar.exe";
    std::wstring cmd = L"\"" + tar + L"\" -xf \"" + goodZip + L"\" -C \"" + stage + L"\"";
    std::vector<wchar_t> cmdbuf(cmd.begin(), cmd.end()); cmdbuf.push_back(0);
    STARTUPINFOW si{}; si.cb = sizeof(si); PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmdbuf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return oc;
    WaitForSingleObject(pi.hProcess, 120000); DWORD exitCode = 1; GetExitCodeProcess(pi.hProcess, &exitCode); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    if (exitCode != 0) { gProgress.store(-1); return oc; }
    gProgress.store(98);
    std::wstring exe;
    for (auto& e : std::filesystem::recursive_directory_iterator(stage, std::filesystem::directory_options::skip_permission_denied, ec)) {
        if (e.is_regular_file(ec) && _wcsicmp(e.path().filename().c_str(), L"CatCursor.exe") == 0) { exe = e.path().wstring(); break; }
    }
    if (exe.empty()) { gProgress.store(-1); return oc; }
    gProgress.store(100);
    oc.result = Ready; oc.version = man.version; oc.exePath = exe; return oc;
}
} // namespace catup
