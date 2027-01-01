// 第三方中转站余额：模板执行（QuickJS）、请求、Key 加密、站点配置读写。
// 由 UsageWidget.cpp 在 Result / JParser / IniStr 等定义之后包含。
#pragma once
#include <wincrypt.h>
#include <map>
#include "third_party/quickjs/quickjs.h"

struct SiteCfg {
    std::wstring id, name, baseUrl, tpl = L"usage", unit;
    std::wstring keyEnc;   // DPAPI 密文（十六进制）
    std::wstring key;      // 明文，仅在设置窗口测试草稿时使用
    std::string code;      // tpl == custom 时的模板代码（UTF-8）
    double divisor = 0;    // 0 = 默认
    double low = -1;       // <0 = 不提醒
};

static const double RELAY_DIVISOR = 68493.1506849315;
static const int RELAY_MAX_SITES = 40;

static const char* RELAY_TPL_USAGE = R"JS(({
  request: {
    url: "{{baseUrl}}/v1/usage",
    method: "GET",
    headers: { "Authorization": "Bearer {{apiKey}}" }
  },
  extractor: function (response) {
    const remaining = response?.remaining ?? response?.quota?.remaining ?? response?.balance;
    const unit = response?.unit ?? response?.quota?.unit ?? "USD";
    return {
      isValid: response?.is_active ?? response?.isValid ?? true,
      remaining,
      unit
    };
  }
}))JS";

static const char* RELAY_TPL_QUOTA = R"JS(({
  request: {
    url: "{{baseUrl}}/api/user/quota",
    method: "GET",
    headers: {
      "Content-Type": "application/json",
      "Authorization": "Bearer {{apiKey}}"
    }
  },
  extractor: function (response) {
    if (response.success && response.data) {
      return {
        planName: response.data.group,
        remaining: response.data.quota / config.divisor,
        used: response.data.used_quota / config.divisor,
        unit: "USD"
      };
    }
    return { isValid: false, invalidMessage: response.message };
  }
}))JS";

static std::string RelayCode(const SiteCfg& c) {
    if (c.tpl == L"custom") return c.code;
    return c.tpl == L"quota" ? RELAY_TPL_QUOTA : RELAY_TPL_USAGE;
}

struct RelayErr { std::wstring zh, en; };

static std::string ToUtf8(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
static std::wstring TrimW(std::wstring s) {
    while (!s.empty() && iswspace(s.back())) s.pop_back();
    while (!s.empty() && iswspace(s.front())) s.erase(0, 1);
    return s;
}

// ------------------------------------------------------------ Key 加密（DPAPI，仅当前 Windows 用户可解）
static std::wstring ProtectKey(const std::wstring& plain) {
    std::string u = ToUtf8(plain);
    DATA_BLOB in{ (DWORD)u.size(), (BYTE*)&u[0] }, out{};
    if (u.empty() || !CryptProtectData(&in, L"UsageWidget", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return L"";
    static const wchar_t* H = L"0123456789abcdef";
    std::wstring hex;
    for (DWORD i = 0; i < out.cbData; ++i) { hex += H[out.pbData[i] >> 4]; hex += H[out.pbData[i] & 15]; }
    LocalFree(out.pbData);
    return hex;
}
static bool UnprotectKey(const std::wstring& hex, std::wstring& plain) {
    std::vector<BYTE> b;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) b.push_back((BYTE)wcstoul(hex.substr(i, 2).c_str(), nullptr, 16));
    DATA_BLOB in{ (DWORD)b.size(), b.data() }, out{};
    if (b.empty() || !CryptUnprotectData(&in, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;
    plain = ToWide(std::string((char*)out.pbData, out.cbData));
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return true;
}

// ------------------------------------------------------------ 模板执行：无网络、无文件，拿不到 Key
static int RelayJsInterrupt(JSContext*, void* deadline) { return GetTickCount64() > *(ULONGLONG*)deadline; }

static bool RelayJs(const std::string& code, const char* expr, const std::string& response, double divisor,
    std::string& out, std::wstring& err) {
    std::string body = code;
    while (!body.empty() && (isspace((unsigned char)body.back()) || body.back() == ';')) body.pop_back();
    if (body.empty()) { err = Tr(L"模板为空", L"empty template"); return false; }
    std::string src = "const response = JSON.parse(__response), config = { divisor: __divisor };\nconst __t = (" + body +
        "\n);\nif (!__t || typeof __t !== 'object') throw new Error('not an object');\n" + expr;

    JSRuntime* rt = JS_NewRuntime();
    if (!rt) { err = L"out of memory"; return false; }
    JS_SetMemoryLimit(rt, 32u << 20);
    JS_SetMaxStackSize(rt, 256 * 1024);
    ULONGLONG deadline = GetTickCount64() + 1000;
    JS_SetInterruptHandler(rt, RelayJsInterrupt, &deadline);
    JSContext* cx = JS_NewContext(rt);
    bool ok = false;
    if (cx) {
        JSValue g = JS_GetGlobalObject(cx);
        JS_SetPropertyStr(cx, g, "__response", JS_NewStringLen(cx, response.data(), response.size()));
        JS_SetPropertyStr(cx, g, "__divisor", JS_NewFloat64(cx, divisor));
        JS_FreeValue(cx, g);
        JSValue v = JS_Eval(cx, src.c_str(), src.size(), "template.js", JS_EVAL_TYPE_GLOBAL);
        bool failed = JS_IsException(v);
        JSValue shown = failed ? JS_GetException(cx) : v;
        size_t n = 0;
        const char* s = JS_ToCStringLen(cx, &n, shown);
        if (failed) {
            err = GetTickCount64() > deadline ? Tr(L"执行超时", L"timed out") : (s ? ToWide(std::string(s, n)) : L"error");
        } else if (s) { out.assign(s, n); ok = true; }
        if (s) JS_FreeCString(cx, s);
        JS_FreeValue(cx, shown);
        JS_FreeContext(cx);
    }
    JS_FreeRuntime(rt);
    return ok;
}

// ------------------------------------------------------------ 地址与请求
struct RelayUrl { std::wstring host, path; INTERNET_PORT port = 0; bool https = false, cred = false; };
static bool CrackUrl(const std::wstring& url, RelayUrl& u) {
    URL_COMPONENTS c = {}; c.dwStructSize = sizeof(c);
    c.dwHostNameLength = c.dwUrlPathLength = c.dwExtraInfoLength = c.dwUserNameLength = c.dwPasswordLength = (DWORD)-1;
    if (!WinHttpCrackUrl(url.c_str(), (DWORD)url.size(), 0, &c) || !c.dwHostNameLength) return false;
    if (c.nScheme != INTERNET_SCHEME_HTTP && c.nScheme != INTERNET_SCHEME_HTTPS) return false;   // 新版系统也接受 ftp
    u.host.assign(c.lpszHostName, c.dwHostNameLength);
    u.path.assign(c.lpszUrlPath ? c.lpszUrlPath : L"", c.dwUrlPathLength);
    if (c.lpszExtraInfo) u.path.append(c.lpszExtraInfo, c.dwExtraInfoLength);
    size_t hash = u.path.find(L'#'); if (hash != std::wstring::npos) u.path.resize(hash);
    if (u.path.empty()) u.path = L"/";
    u.port = c.nPort; u.https = c.nScheme == INTERNET_SCHEME_HTTPS;
    u.cred = c.dwUserNameLength > 0;
    return true;
}

static bool NormalizeBaseUrl(std::wstring& url, RelayErr& e) {
    std::wstring s = TrimW(url);
    if (s.empty()) { e = { L"请填写站点地址", L"Enter the site URL" }; return false; }
    if (s.find(L"://") == std::wstring::npos) s = L"https://" + s;
    size_t cut = s.find_first_of(L"?#"); if (cut != std::wstring::npos) s.resize(cut);
    RelayUrl u;
    if (!CrackUrl(s, u) || u.cred) { e = { L"站点地址无效（需 http/https）", L"Invalid site URL (http/https only)" }; return false; }
    auto strip = [&] { while (!s.empty() && s.back() == L'/') s.pop_back(); };
    strip();
    // 常见误填：直接贴接口地址 https://x.com/v1，而模板自己会带 /v1
    if (s.size() > 3 && s.compare(s.size() - 3, 3, L"/v1") == 0) { s.resize(s.size() - 3); strip(); }
    url = s;
    return true;
}

static std::string RelayFill(const std::string& s, const std::string& base, const std::string& key) {
    std::string r;
    for (size_t i = 0; i < s.size();) {
        if (s.compare(i, 2, "{{") == 0) {
            size_t end = s.find("}}", i);
            if (end != std::string::npos) {
                std::string name = NormKey(s.substr(i + 2, end - i - 2));
                if (name == "baseurl" || name == "apikey") { r += name == "baseurl" ? base : key; i = end + 2; continue; }
            }
        }
        r += s[i++];
    }
    return r;
}

// 不跟随跳转、不带 Cookie；读取任意状态码的正文，以便显示站点给出的错误原因
static bool RelayHttp(const RelayUrl& u, const std::wstring& method, const std::wstring& headers, const std::string& send,
    std::string& body, DWORD& status, RelayErr& e) {
    status = 0; body.clear();
    HINTERNET ses = WinHttpOpen(L"UsageWidget/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    HINTERNET con = nullptr, req = nullptr;
    bool ok = false; DWORD err = 0;
    if (ses) {
        WinHttpSetTimeouts(ses, 8000, 8000, 12000, 12000);
        con = WinHttpConnect(ses, u.host.c_str(), u.port, 0);
    }
    if (con) req = WinHttpOpenRequest(con, method.c_str(), u.path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, u.https ? WINHTTP_FLAG_SECURE : 0);
    if (req) {
        DWORD off = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_REDIRECTS | WINHTTP_DISABLE_AUTHENTICATION;
        WinHttpSetOption(req, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof(off));
        ULONGLONG deadline = GetTickCount64() + 25000;
        if (WinHttpSendRequest(req, headers.c_str(), (DWORD)headers.size(), send.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)send.data(),
                (DWORD)send.size(), (DWORD)send.size(), 0) && WinHttpReceiveResponse(req, nullptr)) {
            DWORD sz = sizeof(status);
            WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
            char buf[4096]; DWORD got = 0;
            for (;;) {
                if (!WinHttpReadData(req, buf, sizeof(buf), &got)) { err = GetLastError(); break; }
                if (!got) { ok = true; break; }
                body.append(buf, got);
                if (body.size() > (1u << 20)) { e = { L"返回内容过大", L"Response too large" }; break; }
                if (GetTickCount64() > deadline) { err = ERROR_WINHTTP_TIMEOUT; break; }
            }
        } else err = GetLastError();
    } else err = GetLastError();
    if (req) WinHttpCloseHandle(req);
    if (con) WinHttpCloseHandle(con);
    if (ses) WinHttpCloseHandle(ses);
    if (!ok && e.zh.empty()) {
        std::wstring n = std::to_wstring(err);
        if (err == ERROR_WINHTTP_TIMEOUT) e = { L"请求超时", L"Request timed out" };
        else if (err == ERROR_WINHTTP_NAME_NOT_RESOLVED) e = { L"找不到该域名", L"Host not found" };
        else if (err == ERROR_WINHTTP_CANNOT_CONNECT) e = { L"无法连接站点", L"Cannot connect" };
        else if (err == ERROR_WINHTTP_SECURE_FAILURE) e = { L"HTTPS 证书有问题", L"TLS certificate error" };
        else e = { L"网络错误 " + n, L"Network error " + n };
    }
    return ok;
}

static std::wstring RelayServerMsg(const JVal& root) {
    const JVal* er = root.get("error");
    const JVal* c[] = { er ? er->get("message") : nullptr, root.get("message"), er, root.get("msg") };
    for (auto m : c) if (m && m->t == JVal::Str && !m->s.empty()) return ToWide(m->s).substr(0, 200);
    return L"";
}
static std::wstring FormatMoney(double v, const std::string& unit) {
    double a = std::fabs(v);
    wchar_t b[64];
    swprintf_s(b, (a > 0 && a < 0.01) ? L"%.4f" : L"%.2f", a);
    return (v < 0 ? L"-" : L"") + CurrencySym(unit) + b;
}

static bool RelayQuery(const SiteCfg& c, const std::wstring& wkey, Result& r, RelayErr& e) {
    if (wkey.empty()) { e = { L"还没有填写 API Key", L"API key is missing" }; return false; }
    for (wchar_t ch : wkey) if (ch < 0x21 || ch > 0x7e || ch == L'"' || ch == L'\\') {
        e = { L"API Key 含空格、中文等无效字符", L"API key has invalid characters" }; return false;
    }
    std::wstring wbase = c.baseUrl; RelayUrl base, url;
    if (!NormalizeBaseUrl(wbase, e)) return false;
    CrackUrl(wbase, base);
    const std::string key = ToUtf8(wkey), b = ToUtf8(wbase), code = RelayCode(c);
    const double divisor = c.divisor > 0 ? c.divisor : RELAY_DIVISOR;

    std::string js; std::wstring jsErr;
    auto tplErr = [&](const std::wstring& m) {
        size_t first = code.find("extractor");
        if (c.tpl == L"custom" && m.find(L"not a function") != std::wstring::npos && first != std::string::npos && code.find("extractor", first + 1) != std::string::npos) {
            e = { L"模板框里有多个模板，请只保留一个", L"More than one template; keep only one" }; return false;
        }
        e = { L"模板有误：" + m, L"Template error: " + m }; return false; };
    if (!RelayJs(code, "(() => { const r = __t.request, b = r.body; return JSON.stringify({ url: String(r.url), method: String(r.method ?? 'GET').toUpperCase(),"
            " headers: Object.entries(r.headers ?? {}).map(([k, v]) => [k, String(v)]), body: b == null ? '' : typeof b === 'string' ? b : JSON.stringify(b) }); })()",
            "null", divisor, js, jsErr)) return tplErr(jsErr);
    JVal req; JParser rp{ js.data(), js.data() + js.size() };
    if (!rp.parse(req)) return tplErr(L"request");
    std::wstring method = ToWide(req.get("method")->s), headers;
    for (wchar_t ch : method) if (ch < L'A' || ch > L'Z') return tplErr(L"method");
    for (auto& h : req.get("headers")->a) {
        std::string line = h.a[0].s + ": " + RelayFill(h.a[1].s, b, key);
        if (line.find_first_of("\r\n") != std::string::npos) return tplErr(L"headers");
        headers += ToWide(line) + L"\r\n";
    }
    if (!CrackUrl(ToWide(RelayFill(req.get("url")->s, b, key)), url)) return tplErr(L"request.url");
    if (_wcsicmp(url.host.c_str(), base.host.c_str()) || url.port != base.port || url.https != base.https || url.cred) {
        e = { L"已拦截：模板要把 Key 发往其他网站", L"Blocked: template targets another site" }; return false;
    }

    std::string body; DWORD status = 0;
    if (!RelayHttp(url, method, headers, RelayFill(req.get("body")->s, b, key), body, status, e)) return false;
    JVal root; JParser P{ body.data(), body.data() + body.size() };
    bool isJson = P.parse(root);
    std::wstring srv = isJson ? RelayServerMsg(root) : L"";
    if (status >= 300 && status < 400) { e = { L"站点发生跳转，请填最终地址", L"Site redirects; use the final URL" }; return false; }
    if (status < 200 || status >= 300) {
        const wchar_t *zh = L"请求失败", *en = L"Request failed";
        if (status == 401 || status == 403) { zh = L"Key 无效或无权限"; en = L"Key invalid or not allowed"; }
        else if (status == 404) { zh = L"该站点接口不存在，请换一个查询模板"; en = L"No such endpoint on this site; try another template"; }
        else if (status == 429) { zh = L"请求太频繁"; en = L"Rate limited"; }
        else if (status >= 500) { zh = L"站点服务器出错"; en = L"Site server error"; }
        std::wstring tail = L" (" + std::to_wstring(status) + L")" + (srv.empty() ? L"" : L"：" + srv);
        e = { zh + tail, en + tail };
        return false;
    }
    if (!isJson) { e = { L"返回的不是 JSON，请检查地址和模板", L"Not JSON; check URL and template" }; return false; }

    if (!RelayJs(code, "JSON.stringify(__t.extractor(response)) ?? 'null'", body, divisor, js, jsErr)) {
        e = { L"解析失败：" + jsErr, L"Extractor failed: " + jsErr }; return false;
    }
    JVal out; JParser op{ js.data(), js.data() + js.size() };
    if (!op.parse(out) || out.t != JVal::Obj) { e = { L"解析失败：extractor 没有返回结果", L"Extractor returned nothing" }; return false; }
    if (auto v = out.get("isValid")) if (v->t == JVal::Bool && !v->b) {
        auto m = out.get("invalidMessage");
        std::wstring w = m && m->t == JVal::Str && !m->s.empty() ? ToWide(m->s) : srv;
        e = w.empty() ? RelayErr{ L"账号或 Key 已停用", L"Account or key is disabled" } : RelayErr{ w, w };
        return false;
    }
    double remaining = 0, used = 0;
    auto rem = out.get("remaining");
    if (!rem || !NumOf(*rem, remaining)) {
        e = srv.empty() ? RelayErr{ L"返回数据里没有余额，可能选错模板", L"No balance in response; wrong template?" } : RelayErr{ srv, srv };
        return false;
    }
    std::string unit = ToUtf8(c.unit);
    if (unit.empty()) { auto u = out.get("unit"); unit = u && u->t == JVal::Str && !u->s.empty() ? u->s : "USD"; }
    for (auto& ch : unit) if (ch >= 'a' && ch <= 'z') ch -= 32;
    Item it;
    it.label = L"余额"; it.labelEn = L"Balance";
    it.valueText = FormatMoney(remaining, unit);
    if (auto u = out.get("used")) if (NumOf(*u, used)) {
        it.subText = L"已用 " + FormatMoney(used, unit); it.subTextEn = L"Used " + FormatMoney(used, unit);
    }
    bool low = remaining <= 0 || (c.low >= 0 && remaining < c.low);
    it.remain = low ? 10.0 : 100.0;   // 只决定颜色
    it.showBar = false;
    if (auto p = out.get("planName")) if (p->t == JVal::Str) r.extra = ToWide(p->s);
    r.extraEn = r.extra;
    if (low) {
        const std::wstring sep = r.extra.empty() ? L"" : L" · ";
        r.extra += sep + L"余额不足"; r.extraEn += sep + L"Low balance";
    }
    r.items.push_back(std::move(it));
    r.ok = true; r.dataTime = time(nullptr);
    return true;
}

static Result FetchRelay(const SiteCfg& c) {
    Result r; RelayErr e; std::wstring key = c.key;
    if (key.empty() && !c.keyEnc.empty() && !UnprotectKey(c.keyEnc, key))
        e = { L"无法解密 Key，请重新填写", L"Cannot decrypt key; enter it again" };
    else if (RelayQuery(c, key, r, e)) return r;
    // 站点可能在报错里回显 Key
    for (auto* s : { &e.zh, &e.en }) {
        for (size_t p; !key.empty() && (p = s->find(key)) != std::wstring::npos;) s->replace(p, key.size(), L"***");
        for (auto& ch : *s) if (ch == L'\r' || ch == L'\n') ch = L' ';
    }
    r = Result(); r.status = e.zh; r.statusEn = e.en;
    return r;
}

// ------------------------------------------------------------ 站点配置：[Site.N] 与 sites\N.js
static std::wstring SiteSec(const std::wstring& id) { return L"Site." + id; }
static std::wstring SiteFile(const std::wstring& id) { return g_dir + L"\\sites\\" + id + L".js"; }
static std::wstring IniLong(const std::wstring& sec, const wchar_t* key) {
    std::vector<wchar_t> b(16384);
    GetPrivateProfileStringW(sec.c_str(), key, L"", b.data(), (DWORD)b.size(), g_ini.c_str());
    return b.data();
}
static double IniNum(const std::wstring& sec, const wchar_t* key, double def) {
    std::wstring s = TrimW(IniLong(sec, key));
    return s.empty() ? def : _wtof(s.c_str());
}
static bool IniPut(const std::wstring& sec, const wchar_t* key, const std::wstring& v) {
    return WritePrivateProfileStringW(sec.c_str(), key, v.c_str(), g_ini.c_str()) != 0;
}
static std::wstring NumStr(double v) { wchar_t b[64]; swprintf_s(b, L"%.15g", v); return b; }

static std::vector<SiteCfg> LoadSites() {
    std::vector<SiteCfg> out;
    std::vector<wchar_t> names(32768);
    GetPrivateProfileSectionNamesW(names.data(), (DWORD)names.size(), g_ini.c_str());
    for (const wchar_t* p = names.data(); *p; p += wcslen(p) + 1) {
        std::wstring sec = p;
        if (sec.size() < 6 || sec.size() > 10 || _wcsnicmp(p, L"Site.", 5) || sec.find_first_not_of(L"0123456789", 5) != std::wstring::npos) continue;
        SiteCfg c; c.id = sec.substr(5);
        c.name = IniLong(sec, L"Name"); c.baseUrl = IniLong(sec, L"BaseUrl"); c.unit = IniLong(sec, L"Unit");
        c.tpl = IniLong(sec, L"Template");
        if (c.tpl != L"quota" && c.tpl != L"custom") c.tpl = L"usage";
        c.divisor = IniNum(sec, L"Divisor", 0); c.low = IniNum(sec, L"LowBalance", -1);
        // 手工写入的明文 ApiKey= 自动转为密文
        std::wstring plain = TrimW(IniLong(sec, L"ApiKey"));
        if (!plain.empty()) {
            std::wstring enc = ProtectKey(plain);
            if (!enc.empty() && IniPut(sec, L"KeyEnc", enc)) IniPut(sec, L"ApiKey", L"");
        }
        c.keyEnc = IniLong(sec, L"KeyEnc");
        if (c.tpl == L"custom") { bool whole; ReadFileRange(SiteFile(c.id), 256 << 10, c.code, whole); }
        if (c.name.empty()) c.name = c.baseUrl.empty() ? sec : c.baseUrl;
        out.push_back(std::move(c));
        if ((int)out.size() >= RELAY_MAX_SITES) break;
    }
    return out;
}

static bool SaveSite(SiteCfg& c) {
    if (c.id.empty()) {
        int id = 0;
        for (auto& s : LoadSites()) id = std::max(id, _wtoi(s.id.c_str()));
        c.id = std::to_wstring(id + 1);
        if (!IniPut(SiteSec(c.id), L"Enabled", L"1")) return false;
    }
    if (!c.key.empty()) { c.keyEnc = ProtectKey(c.key); if (c.keyEnc.empty()) return false; }
    if (c.tpl == L"custom") {
        CreateDirectoryW((g_dir + L"\\sites").c_str(), nullptr);
        HANDLE h = CreateFileW(SiteFile(c.id).c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        DWORD w = 0; BOOL ok = WriteFile(h, c.code.data(), (DWORD)c.code.size(), &w, nullptr);
        CloseHandle(h);
        if (!ok || w != c.code.size()) return false;
    }
    std::wstring sec = SiteSec(c.id);
    return IniPut(sec, L"Name", c.name) && IniPut(sec, L"BaseUrl", c.baseUrl) && IniPut(sec, L"KeyEnc", c.keyEnc) &&
        IniPut(sec, L"Template", c.tpl) && IniPut(sec, L"Divisor", c.divisor > 0 ? NumStr(c.divisor) : L"") &&
        IniPut(sec, L"Unit", c.unit) && IniPut(sec, L"LowBalance", c.low >= 0 ? NumStr(c.low) : L"");
}
static bool DeleteSite(const std::wstring& id) {
    DeleteFileW(SiteFile(id).c_str());
    return WritePrivateProfileStringW(SiteSec(id).c_str(), nullptr, nullptr, g_ini.c_str()) != 0;
}
// 配置指纹：变化后旧余额作废，在途的旧请求结果也会被丢弃
static std::wstring SiteSig(const SiteCfg& c) {
    return c.baseUrl + L"\n" + c.keyEnc + L"\n" + c.tpl + L"\n" + NumStr(c.divisor) + L"\n" + c.unit + L"\n" + NumStr(c.low) + L"\n" + ToWide(c.code);
}
