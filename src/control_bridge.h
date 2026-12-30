#pragma once
// Loopback-only control panel server.
//
// The panel is served from this process on 127.0.0.1 with an ephemeral port.
// Every request needs the per-launch random token. Static files are read from
// control-panel/, and /api/* calls are dispatched to the GUI thread through a
// small synchronous bridge so that settings and animations stay race-free.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <bcrypt.h>

#if defined(_MSC_VER)
#pragma comment(lib, "ws2_32.lib")
#endif

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace catbridge {

inline std::string wideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int need = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (need <= 0) return {};
    std::string out(static_cast<size_t>(need), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), need, nullptr, nullptr);
    return out;
}

inline std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int need = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (need <= 0) return {};
    std::wstring out(static_cast<size_t>(need), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), need);
    return out;
}

inline std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8]{};
                    std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    return out;
}

inline std::string jsonString(const std::string& s) {
    return "\"" + jsonEscape(s) + "\"";
}

inline std::string jsonWide(const std::wstring& s) {
    return jsonString(wideToUtf8(s));
}

inline void appendCodePointUtf8(std::string& out, unsigned cp) {
    if (cp <= 0x7F) out.push_back(static_cast<char>(cp));
    else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

inline int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

inline bool readHex4(const std::string& s, size_t& i, unsigned& out) {
    if (i + 4 > s.size()) return false;
    unsigned v = 0;
    for (int k = 0; k < 4; ++k) {
        int d = hexDigit(s[i++]);
        if (d < 0) return false;
        v = (v << 4) | static_cast<unsigned>(d);
    }
    out = v;
    return true;
}

inline bool parseJsonString(const std::string& s, size_t& i, std::string& out) {
    if (i >= s.size() || s[i] != '"') return false;
    ++i;
    out.clear();
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i++]);
        if (c == '"') return true;
        if (c < 0x20) return false;
        if (c != '\\') { out.push_back(static_cast<char>(c)); continue; }
        if (i >= s.size()) return false;
        char e = s[i++];
        switch (e) {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'u': {
                unsigned cp = 0;
                if (!readHex4(s, i, cp)) return false;
                if (cp >= 0xD800 && cp <= 0xDBFF && i + 6 <= s.size() && s[i] == '\\' && s[i + 1] == 'u') {
                    size_t save = i;
                    i += 2;
                    unsigned low = 0;
                    if (readHex4(s, i, low) && low >= 0xDC00 && low <= 0xDFFF) {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    } else {
                        i = save;
                    }
                }
                appendCodePointUtf8(out, cp);
                break;
            }
            default: return false;
        }
    }
    return false;
}

inline void skipWs(const std::string& s, size_t& i) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) ++i;
}

// Small flat-object parser: {"key": true, "name": "feed", "index": 2}.
// The native bridge intentionally accepts only scalar values; nested objects
// are rejected so malformed input can never partially mutate settings.
inline bool parseFlatObject(const std::string& s, std::map<std::string, std::string>& out) {
    out.clear();
    size_t i = 0;
    skipWs(s, i);
    if (i >= s.size() || s[i] != '{') return false;
    ++i;
    skipWs(s, i);
    if (i < s.size() && s[i] == '}') return true;
    while (i < s.size()) {
        skipWs(s, i);
        std::string key;
        if (!parseJsonString(s, i, key)) return false;
        skipWs(s, i);
        if (i >= s.size() || s[i] != ':') return false;
        ++i;
        skipWs(s, i);
        if (i >= s.size()) return false;
        std::string value;
        if (s[i] == '"') {
            if (!parseJsonString(s, i, value)) return false;
        } else {
            size_t start = i;
            while (i < s.size() && s[i] != ',' && s[i] != '}' && s[i] != ' ' && s[i] != '\t' && s[i] != '\r' && s[i] != '\n') ++i;
            value = s.substr(start, i - start);
            if (value.empty() || value[0] == '{' || value[0] == '[') return false;
        }
        out[key] = value;
        skipWs(s, i);
        if (i >= s.size()) return false;
        if (s[i] == ',') { ++i; continue; }
        if (s[i] == '}') return true;
        return false;
    }
    return false;
}

inline bool jsonBool(const std::string& v) {
    return v == "true" || v == "1";
}

inline bool jsonInt(const std::string& v, int& out) {
    if (v.empty()) return false;
    char* end = nullptr;
    long n = std::strtol(v.c_str(), &end, 10);
    if (!end || *end != '\0') return false;
    out = static_cast<int>(n);
    return true;
}

inline int findHexColorIndex(const std::wstring& hex) {
    for (int i = 0; i < 24; ++i) {
        // Palette is constant; kept local so this header has no UI dependencies.
        static const wchar_t* const colors[24] = {
            L"#000000", L"#404040", L"#808080", L"#C0C0C0", L"#FFFFFF", L"#FF0000",
            L"#8B0000", L"#FF8C00", L"#FFD700", L"#FFFF00", L"#9ACD32", L"#008000",
            L"#00FF00", L"#008080", L"#00FFFF", L"#00BFFF", L"#0000FF", L"#000080",
            L"#800080", L"#8A2BE2", L"#FF00FF", L"#FFC0CB", L"#8B4513", L"#F5DEB3"
        };
        if (_wcsicmp(hex.c_str(), colors[i]) == 0) return i;
    }
    return -1;
}

inline std::string makeToken() {
    unsigned char bytes[16]{};
    if (BCryptGenRandom(nullptr, bytes, sizeof(bytes), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) {
        LARGE_INTEGER li{};
        QueryPerformanceCounter(&li);
        std::uint64_t a = static_cast<std::uint64_t>(li.QuadPart) ^ (static_cast<std::uint64_t>(GetTickCount64()) << 17);
        for (int i = 0; i < 16; ++i) bytes[i] = static_cast<unsigned char>((a >> ((i % 8) * 8)) ^ (i * 73));
    }
    static const char* hex = "0123456789abcdef";
    std::string out;
    out.reserve(32);
    for (unsigned char b : bytes) { out.push_back(hex[b >> 4]); out.push_back(hex[b & 15]); }
    return out;
}

inline std::string urlDecode(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size()) {
            int a = hexDigit(s[i + 1]), b = hexDigit(s[i + 2]);
            if (a >= 0 && b >= 0) { out.push_back(static_cast<char>((a << 4) | b)); i += 2; continue; }
        }
        out.push_back(s[i] == '+' ? ' ' : s[i]);
    }
    return out;
}

inline std::string lowerAscii(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

class Server {
public:
    using Handler = std::function<std::string(const std::string& method, const std::string& path, const std::string& body)>;

    Server() = default;
    ~Server() { stop(); }
    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

    bool start(const std::wstring& root, const std::string& token, Handler handler) {
        stop();
        root_ = root;
        token_ = token;
        handler_ = std::move(handler);
        WSADATA wsa{};
        if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;
        wsaStarted_ = true;
        SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (s == INVALID_SOCKET) { WSACleanup(); wsaStarted_ = false; return false; }
        BOOL yes = TRUE;
        setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        addr.sin_port = 0;
        if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR || listen(s, SOMAXCONN) == SOCKET_ERROR) {
            closesocket(s); WSACleanup(); wsaStarted_ = false; return false;
        }
        int len = sizeof(addr);
        if (getsockname(s, reinterpret_cast<sockaddr*>(&addr), &len) == SOCKET_ERROR) {
            closesocket(s); WSACleanup(); wsaStarted_ = false; return false;
        }
        port_ = ntohs(addr.sin_port);
        listen_ = s;
        running_.store(true, std::memory_order_release);
        thread_ = std::thread([this]() { acceptLoop(); });
        return true;
    }

    void stop() {
        running_.store(false, std::memory_order_release);
        if (thread_.joinable()) thread_.join();
        if (listen_ != INVALID_SOCKET) { closesocket(listen_); listen_ = INVALID_SOCKET; }
        if (wsaStarted_) { WSACleanup(); wsaStarted_ = false; }
    }

    bool running() const { return running_.load(std::memory_order_acquire); }
    int port() const { return port_; }
    const std::string& token() const { return token_; }
    std::string url() const {
        return "http://127.0.0.1:" + std::to_string(port_) + "/?token=" + token_;
    }

private:
    static bool sendAll(SOCKET s, const std::string& data) {
        size_t sent = 0;
        while (sent < data.size()) {
            int n = send(s, data.data() + sent, static_cast<int>(data.size() - sent), 0);
            if (n <= 0) return false;
            sent += static_cast<size_t>(n);
        }
        return true;
    }

    static std::string mimeFor(const std::wstring& path) {
        size_t dot = path.find_last_of(L'.');
        std::wstring ext = dot == std::wstring::npos ? L"" : path.substr(dot);
        for (auto& c : ext) c = static_cast<wchar_t>(towlower(c));
        if (ext == L".html" || ext == L".htm") return "text/html; charset=utf-8";
        if (ext == L".css") return "text/css; charset=utf-8";
        if (ext == L".js" || ext == L".mjs") return "text/javascript; charset=utf-8";
        if (ext == L".json") return "application/json; charset=utf-8";
        if (ext == L".png") return "image/png";
        if (ext == L".jpg" || ext == L".jpeg") return "image/jpeg";
        if (ext == L".svg") return "image/svg+xml";
        if (ext == L".webp") return "image/webp";
        if (ext == L".ico") return "image/x-icon";
        if (ext == L".woff2") return "font/woff2";
        if (ext == L".woff") return "font/woff";
        if (ext == L".ttf") return "font/ttf";
        if (ext == L".otf") return "font/otf";
        if (ext == L".txt") return "text/plain; charset=utf-8";
        return "application/octet-stream";
    }

    static void respond(SOCKET c, int status, const std::string& contentType, const std::string& body,
                        const std::string& extraHeaders = {}) {
        const char* reason = status == 200 ? "OK" : status == 204 ? "No Content" : status == 400 ? "Bad Request" :
                             status == 403 ? "Forbidden" : status == 404 ? "Not Found" : status == 405 ? "Method Not Allowed" : "Error";
        std::string head = "HTTP/1.1 " + std::to_string(status) + " " + reason + "\r\n";
        head += "Content-Type: " + contentType + "\r\n";
        head += "Content-Length: " + std::to_string(body.size()) + "\r\n";
        head += "Cache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\n";
        head += extraHeaders;
        head += "\r\n";
        sendAll(c, head + body);
    }

    static bool readRequest(SOCKET c, std::string& method, std::string& target, std::map<std::string, std::string>& headers, std::string& body) {
        std::string data;
        char buf[8192];
        size_t headerEnd = std::string::npos;
        while (data.size() < 65536) {
            int n = recv(c, buf, sizeof(buf), 0);
            if (n <= 0) break;
            data.append(buf, static_cast<size_t>(n));
            headerEnd = data.find("\r\n\r\n");
            if (headerEnd != std::string::npos) break;
        }
        if (headerEnd == std::string::npos) return false;
        size_t lineEnd = data.find("\r\n");
        if (lineEnd == std::string::npos) return false;
        std::string first = data.substr(0, lineEnd);
        size_t sp1 = first.find(' '), sp2 = first.rfind(' ');
        if (sp1 == std::string::npos || sp2 == std::string::npos || sp2 <= sp1) return false;
        method = first.substr(0, sp1);
        target = first.substr(sp1 + 1, sp2 - sp1 - 1);
        size_t pos = lineEnd + 2;
        while (pos < headerEnd) {
            size_t e = data.find("\r\n", pos);
            if (e == std::string::npos || e > headerEnd) e = headerEnd;
            std::string line = data.substr(pos, e - pos);
            size_t colon = line.find(':');
            if (colon != std::string::npos) {
                std::string k = lowerAscii(line.substr(0, colon));
                std::string v = line.substr(colon + 1);
                while (!v.empty() && (v.front() == ' ' || v.front() == '\t')) v.erase(v.begin());
                while (!v.empty() && (v.back() == ' ' || v.back() == '\t')) v.pop_back();
                headers[k] = v;
            }
            pos = e + 2;
        }
        size_t contentLength = 0;
        auto it = headers.find("content-length");
        if (it != headers.end()) {
            try { contentLength = static_cast<size_t>(std::stoull(it->second)); } catch (...) { return false; }
        }
        if (contentLength > 65536) return false;
        body = data.substr(headerEnd + 4);
        while (body.size() < contentLength) {
            int n = recv(c, buf, sizeof(buf), 0);
            if (n <= 0) break;
            body.append(buf, static_cast<size_t>(n));
        }
        if (body.size() > contentLength) body.resize(contentLength);
        return true;
    }

    bool authorized(const std::map<std::string, std::string>& headers, const std::map<std::string, std::string>& query) const {
        auto eq = [](const std::string& a, const std::string& b) {
            if (a.size() != b.size()) return false;
            unsigned char d = 0;
            for (size_t i = 0; i < a.size(); ++i) d |= static_cast<unsigned char>(a[i] ^ b[i]);
            return d == 0;
        };
        auto match = [&](const std::string& v) { return !token_.empty() && eq(v, token_); };
        auto q = query.find("token");
        if (q != query.end() && match(q->second)) return true;
        auto h = headers.find("x-catcursor-token");
        if (h != headers.end() && match(h->second)) return true;
        auto ck = headers.find("cookie");
        if (ck != headers.end()) {
            const std::string& c = ck->second;
            size_t pos = 0;
            while (pos < c.size()) {
                size_t e = c.find(';', pos);
                if (e == std::string::npos) e = c.size();
                std::string part = c.substr(pos, e - pos);
                size_t eqp = part.find('=');
                if (eqp != std::string::npos) {
                    std::string k = part.substr(0, eqp);
                    while (!k.empty() && (k.front() == ' ' || k.front() == '\t')) k.erase(k.begin());
                    if (k == "catcursor_token" && match(part.substr(eqp + 1))) return true;
                }
                pos = e + 1;
            }
        }
        return false;
    }

    void handleClient(SOCKET c) {
        DWORD timeout = 5000;
        setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
        setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&timeout), sizeof(timeout));
        std::string method, target, body;
        std::map<std::string, std::string> headers;
        if (!readRequest(c, method, target, headers, body)) { closesocket(c); return; }
        std::string path = target, queryString;
        size_t qpos = target.find('?');
        if (qpos != std::string::npos) { path = target.substr(0, qpos); queryString = target.substr(qpos + 1); }
        path = urlDecode(path);
        std::map<std::string, std::string> query;
        size_t qstart = 0;
        while (qstart <= queryString.size() && !queryString.empty()) {
            size_t amp = queryString.find('&', qstart);
            if (amp == std::string::npos) amp = queryString.size();
            std::string part = queryString.substr(qstart, amp - qstart);
            size_t eq = part.find('=');
            if (eq != std::string::npos) query[part.substr(0, eq)] = urlDecode(part.substr(eq + 1));
            if (amp == queryString.size()) break;
            qstart = amp + 1;
        }
        bool hasQueryToken = query.find("token") != query.end() && authorized(headers, query);
        if (!authorized(headers, query)) {
            respond(c, 403, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"forbidden\"}");
            closesocket(c); return;
        }
        std::string extra;
        if (hasQueryToken) extra = "Set-Cookie: catcursor_token=" + token_ + "; Path=/; HttpOnly; SameSite=Strict\r\n";

        if (path.rfind("/api/", 0) == 0) {
            if (!handler_) { respond(c, 500, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"no handler\"}", extra); closesocket(c); return; }
            bool allowed = (path == "/api/state" && (method == "GET" || method == "POST")) ||
                           ((path == "/api/setting" || path == "/api/action") && method == "POST");
            if (!allowed) { respond(c, 405, "application/json; charset=utf-8", "{\"ok\":false,\"error\":\"method not allowed\"}", extra); closesocket(c); return; }
            std::string out = handler_(method, path, body);
            if (out.empty()) out = "{\"ok\":false,\"error\":\"empty response\"}";
            respond(c, 200, "application/json; charset=utf-8", out, extra);
            closesocket(c); return;
        }

        if (method != "GET" && method != "HEAD") {
            respond(c, 405, "text/plain; charset=utf-8", "method not allowed", extra);
            closesocket(c); return;
        }
        if (path == "/" || path.empty()) path = "/index.html";
        std::wstring rel = utf8ToWide(path);
        while (!rel.empty() && rel.front() == L'/') rel.erase(rel.begin());
        if (rel.empty() || rel.find(L"..") != std::wstring::npos || rel.find(L'\\') != std::wstring::npos ||
            rel.find(L':') != std::wstring::npos) {
            respond(c, 404, "text/plain; charset=utf-8", "not found", extra);
            closesocket(c); return;
        }
        for (auto& ch : rel) if (ch == L'/') ch = L'\\';
        std::filesystem::path full = std::filesystem::path(root_) / std::filesystem::path(rel);
        // The packaged panel no longer duplicates the three large Harmony fonts;
        // serve those URLs from the single native fonts folder next to the exe.
        std::wstring relLower = rel;
        for (auto& ch : relLower) ch = static_cast<wchar_t>(towlower(ch));
        const wchar_t* sharedFont = nullptr;
        if (relLower == L"assets\\harmony-regular.ttf") sharedFont = L"HarmonyOS_Sans_SC_Regular.ttf";
        else if (relLower == L"assets\\harmony-medium.ttf") sharedFont = L"HarmonyOS_Sans_SC_Medium.ttf";
        else if (relLower == L"assets\\harmony-bold.ttf") sharedFont = L"HarmonyOS_Sans_SC_Bold.ttf";
        if (sharedFont) {
            std::filesystem::path shared = std::filesystem::path(root_).parent_path() / L"fonts" / sharedFont;
            std::error_code sharedEc;
            if (std::filesystem::is_regular_file(shared, sharedEc)) full = shared;
        }
        std::error_code ec;
        if (!std::filesystem::is_regular_file(full, ec)) {
            respond(c, 404, "text/plain; charset=utf-8", "not found", extra);
            closesocket(c); return;
        }
        std::ifstream f(full, std::ios::binary);
        if (!f) {
            respond(c, 404, "text/plain; charset=utf-8", "not found", extra);
            closesocket(c); return;
        }
        std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
        std::wstring ext = full.extension().wstring();
        for (auto& ch : ext) ch = static_cast<wchar_t>(towlower(ch));
        if (ext == L".html" || ext == L".htm") {
            std::string injection = "<script>window.__CATCURSOR_TOKEN__=\"" + token_ + "\";</script>";
            size_t head = content.find("<head>");
            if (head != std::string::npos) content.insert(head + 6, injection);
            else content = injection + content;
        }
        if (method == "HEAD") {
            respond(c, 200, mimeFor(full.wstring()), "", extra);
        } else {
            respond(c, 200, mimeFor(full.wstring()), content, extra);
        }
        closesocket(c);
    }

    void acceptLoop() {
        while (running_.load(std::memory_order_acquire)) {
            fd_set reads{};
            FD_ZERO(&reads);
            FD_SET(listen_, &reads);
            timeval tv{};
            tv.tv_sec = 0;
            tv.tv_usec = 150000;
            int ready = select(0, &reads, nullptr, nullptr, &tv);
            if (!running_.load(std::memory_order_acquire)) break;
            if (ready <= 0) continue;
            sockaddr_in from{};
            int fromLen = sizeof(from);
            SOCKET c = accept(listen_, reinterpret_cast<sockaddr*>(&from), &fromLen);
            if (c == INVALID_SOCKET) continue;
            handleClient(c);
        }
    }

    SOCKET listen_ = INVALID_SOCKET;
    int port_ = 0;
    bool wsaStarted_ = false;
    std::atomic<bool> running_{false};
    std::thread thread_;
    std::wstring root_;
    std::string token_;
    Handler handler_;
};

} // namespace catbridge
