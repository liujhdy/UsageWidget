// 中转站管理窗口。以独立进程运行（UsageWidget.exe --sites <主窗口句柄>）：
// 主进程禁用了输入法以节省内存，而这里需要能输入中文名称；关闭后内存也随进程释放。
#pragma once
#include <commctrl.h>

#define WM_APP_RELOAD (WM_APP + 2)
#define WM_APP_TESTED (WM_APP + 3)

namespace sm {
enum { ID_LIST = 10, ID_ADD, ID_NAME, ID_URL, ID_KEY, ID_TPL, ID_CODE, ID_DIV, ID_UNIT, ID_LOW, ID_MSG, ID_SAVE = IDOK, ID_CLOSE = IDCANCEL, ID_TEST = 30, ID_DEL, ID_LABEL = 100 };

static HWND win, owner;
static HFONT font, mono;
static UINT dpi = 96;
static std::vector<SiteCfg> sites;
static int cur = -1;             // -1 = 新增
static std::string custom;       // 自定义模板草稿
static int testRun = 0;
static bool armed = false;       // 删除需点两次

static int P(int v) { return MulDiv(v, (int)dpi, 96); }
static HWND C(int id) { return GetDlgItem(win, id); }
static std::wstring Text(int id) {
    int n = GetWindowTextLengthW(C(id));
    std::wstring s(n + 1, L'\0'); GetWindowTextW(C(id), &s[0], n + 1); s.resize(n);
    return s;
}
static void Set(int id, const std::wstring& s) { SetWindowTextW(C(id), s.c_str()); }
static void Say(const std::wstring& s) { Set(ID_MSG, s); }
static std::wstring Crlf(const std::string& s) {
    std::wstring r;
    for (wchar_t c : ToWide(s)) { if (c == L'\r') continue; if (c == L'\n') r += L'\r'; r += c; }
    return r;
}
static std::string Lf(const std::wstring& s) { std::string r; for (char c : ToUtf8(s)) if (c != '\r') r += c; return r; }
static const wchar_t* TplId() { static const wchar_t* ids[] = { L"usage", L"quota", L"custom" }; int i = (int)SendMessageW(C(ID_TPL), CB_GETCURSEL, 0, 0); return ids[i < 0 ? 0 : i]; }
static void Disarm() { armed = false; Set(ID_DEL, Tr(L"删除", L"Delete")); }

static void UpdateDivisor() {
    bool on = Lf(Text(ID_CODE)).find("config.divisor") != std::string::npos;
    EnableWindow(C(ID_DIV), on);
}
static void ShowTemplate() {
    SiteCfg c; c.tpl = TplId(); c.code = custom;
    bool isCustom = c.tpl == L"custom";
    SendMessageW(C(ID_CODE), EM_SETREADONLY, !isCustom, 0);
    Set(ID_CODE, Crlf(RelayCode(c)));
    UpdateDivisor();
}
// 粘贴完整模板时：自动切到“自定义”并替换原内容，避免与预填的模板拼在一起
static bool PasteTemplate() {
    std::wstring t;
    bool open = false;   // 剪贴板可能正被其他程序短暂占用
    for (int i = 0; i < 25 && !(open = OpenClipboard(win) != 0); ++i) Sleep(20);
    if (!open) return false;
    if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (auto p = (const wchar_t*)GlobalLock(h)) { t = p; GlobalUnlock(h); }
    CloseClipboard();
    if (t.size() > 100000 || t.find(L"request") == std::wstring::npos || t.find(L"extractor") == std::wstring::npos) return false;
    SendMessageW(C(ID_TPL), CB_SETCURSEL, 2, 0);
    custom = Lf(TrimW(t));
    ShowTemplate();
    Say(Tr(L"已换成粘贴的模板，可点“测试查询”检查", L"Template replaced; press Test to check it"));
    return true;
}
static LRESULT CALLBACK CodeProc(HWND h, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR, DWORD_PTR) {
    if ((msg == WM_PASTE || (msg == WM_CHAR && wp == 0x16)) && PasteTemplate()) return 0;
    return DefSubclassProc(h, msg, wp, lp);
}
static void Fill() {
    SiteCfg c; if (cur >= 0) c = sites[cur]; else c.low = 1;
    custom = c.code;
    Set(ID_NAME, c.name); Set(ID_URL, c.baseUrl); Set(ID_KEY, L""); Set(ID_UNIT, c.unit);
    SendMessageW(C(ID_KEY), EM_SETCUEBANNER, TRUE, (LPARAM)(cur >= 0 ? Tr(L"已保存，留空则不修改", L"Saved; leave blank to keep") : L"sk-…"));
    Set(ID_DIV, c.divisor > 0 ? NumStr(c.divisor) : L""); Set(ID_LOW, c.low >= 0 ? NumStr(c.low) : L"");
    SendMessageW(C(ID_TPL), CB_SETCURSEL, c.tpl == L"custom" ? 2 : c.tpl == L"quota" ? 1 : 0, 0);
    ShowTemplate();
    EnableWindow(C(ID_DEL), cur >= 0);
    SendMessageW(C(ID_LIST), LB_SETCURSEL, cur, 0);
    ++testRun; Disarm(); Say(L"");
}
static void Reload(const std::wstring& selectId) {
    sites = LoadSites(); cur = -1;
    SendMessageW(C(ID_LIST), LB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < sites.size(); ++i) {
        SendMessageW(C(ID_LIST), LB_ADDSTRING, 0, (LPARAM)sites[i].name.c_str());
        if (sites[i].id == selectId) cur = (int)i;
    }
    Fill();
}
static bool Num(int id, bool positive, double none, double& out) {
    std::wstring s = TrimW(Text(id));
    if (s.empty()) { out = none; return true; }
    wchar_t* end; out = wcstod(s.c_str(), &end);
    return !*end && std::isfinite(out) && (positive ? out > 0 : out >= 0);
}
static bool Draft(SiteCfg& c) {
    if (cur >= 0) c = sites[cur];
    c.name = TrimW(Text(ID_NAME)).substr(0, 40); c.baseUrl = Text(ID_URL); c.key = TrimW(Text(ID_KEY));
    c.unit = TrimW(Text(ID_UNIT)).substr(0, 12); c.tpl = TplId(); c.code = c.tpl == L"custom" ? Lf(Text(ID_CODE)) : "";
    RelayErr e;
    if (!NormalizeBaseUrl(c.baseUrl, e)) { Say(Pick(e.zh, e.en)); return false; }
    if (c.key.empty() && c.keyEnc.empty()) { Say(Tr(L"请填写 API Key", L"Enter the API key")); return false; }
    if (c.tpl == L"custom" && c.code.find_first_not_of(" \t\n") == std::string::npos) { Say(Tr(L"请粘贴自定义模板", L"Paste a custom template")); return false; }
    if (!Num(ID_DIV, true, 0, c.divisor)) { Say(Tr(L"换算除数必须大于 0", L"Divisor must be greater than 0")); return false; }
    if (!Num(ID_LOW, false, -1, c.low)) { Say(Tr(L"低余额提醒必须是不小于 0 的数字", L"Low balance must be 0 or more")); return false; }
    if (c.name.empty()) { RelayUrl u; CrackUrl(c.baseUrl, u); c.name = u.host; }
    return true;
}
static void Notify() { if (IsWindow(owner)) PostMessageW(owner, WM_APP_RELOAD, 0, 0); }

struct TestJob { SiteCfg c; int run; Result r; };
static DWORD WINAPI TestThread(LPVOID p) {
    TestJob* j = (TestJob*)p; j->r = FetchRelay(j->c);
    if (!PostMessageW(win, WM_APP_TESTED, 0, (LPARAM)j)) delete j;
    return 0;
}
static void OnTest() {
    SiteCfg c; if (!Draft(c)) return;
    Say(Tr(L"查询中…", L"Checking…"));
    TestJob* j = new TestJob{ c, ++testRun, {} };
    HANDLE h = CreateThread(nullptr, 1 << 20, TestThread, j, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if (h) CloseHandle(h); else delete j;
}
static void OnSave() {
    SiteCfg c; if (!Draft(c)) return;
    if (c.id.empty() && (int)sites.size() >= RELAY_MAX_SITES) { Say(Tr(L"站点数量已达上限", L"Too many sites")); return; }
    if (!SaveSite(c)) { Say(Tr(L"保存失败，请确认程序目录可写", L"Save failed; is the program folder writable?")); return; }
    Reload(c.id); Notify(); Say(Tr(L"已保存", L"Saved"));
}
static void OnDelete() {
    if (cur < 0) return;
    if (!armed) { armed = true; Set(ID_DEL, Tr(L"确认删除？", L"Confirm?")); return; }
    if (!DeleteSite(sites[cur].id)) { Say(Tr(L"删除失败", L"Delete failed")); return; }
    Reload(L""); Notify(); Say(Tr(L"已删除", L"Deleted"));
}

static void Place() {
    RECT rc; GetClientRect(win, &rc);
    const int m = P(14), lw = P(160), gap = P(10), eh = P(26), lh = P(18), bh = P(30);
    const int x = m + lw + P(18), w = rc.right - x - m, half = (w - gap) / 2, third = (w - 2 * gap) / 3;
    auto mv = [](int id, int l, int t, int cw, int ch) { MoveWindow(C(id), l, t, cw, ch, TRUE); };
    auto field = [&](int id, int l, int t, int cw) { mv(ID_LABEL + id, l, t, cw, lh); mv(id, l, t + lh, cw, eh); };
    mv(ID_ADD, m, m, lw, bh); mv(ID_LIST, m, m + bh + gap, lw, rc.bottom - 2 * m - bh - gap);
    int y = m; const int step = lh + eh + gap;
    field(ID_NAME, x, y, half); field(ID_TPL, x + half + gap, y, w - half - gap); y += step;
    field(ID_URL, x, y, w); y += step;
    field(ID_KEY, x, y, w); y += step;
    int yBtn = rc.bottom - m - bh, yMsg = yBtn - gap - P(36), yNum = yMsg - gap - lh - eh;
    mv(ID_LABEL + ID_CODE, x, y, w, lh); mv(ID_CODE, x, y + lh, w, std::max(P(60), yNum - gap - y - lh));
    field(ID_DIV, x, yNum, third); field(ID_UNIT, x + third + gap, yNum, third); field(ID_LOW, x + 2 * (third + gap), yNum, w - 2 * (third + gap));
    mv(ID_MSG, x, yMsg, w, P(36));
    mv(ID_SAVE, x, yBtn, P(90), bh); mv(ID_TEST, x + P(100), yBtn, P(100), bh); mv(ID_DEL, x + w - P(100), yBtn, P(100), bh);
}
static void Fonts() {
    if (font) { DeleteObject(font); DeleteObject(mono); }
    auto mk = [](int px, const wchar_t* f) { return CreateFontW(-P(px), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, f); };
    font = mk(13, L"Microsoft YaHei UI"); mono = mk(12, L"Consolas");
    EnumChildWindows(win, [](HWND h, LPARAM) -> BOOL { SendMessageW(h, WM_SETFONT, (WPARAM)(GetDlgCtrlID(h) == ID_CODE ? mono : font), TRUE); return TRUE; }, 0);
}
static void Create() {
    auto mk = [](const wchar_t* cls, const wchar_t* t, DWORD st, int id, DWORD ex = 0) {
        return CreateWindowExW(ex, cls, t, WS_CHILD | WS_VISIBLE | st, 0, 0, 0, 0, win, (HMENU)(INT_PTR)id, nullptr, nullptr);
    };
    auto label = [&](int id, const wchar_t* t) { mk(L"STATIC", t, SS_LEFT | SS_NOPREFIX, ID_LABEL + id); };
    auto edit = [&](int id, const wchar_t* t, DWORD st = 0) { label(id, t); HWND h = mk(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL | st, id, WS_EX_CLIENTEDGE); SendMessageW(h, EM_SETLIMITTEXT, id == ID_CODE ? 100000 : 2000, 0); };
    mk(L"BUTTON", Tr(L"＋ 添加站点", L"+ Add site"), WS_TABSTOP, ID_ADD);
    mk(L"LISTBOX", L"", WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT, ID_LIST, WS_EX_CLIENTEDGE);
    edit(ID_NAME, Tr(L"名称（可不填）", L"Name (optional)"));
    label(ID_TPL, Tr(L"查询模板", L"Template"));
    HWND cb = mk(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST, ID_TPL);
    for (auto t : { L"/v1/usage", L"/api/user/quota", Tr(L"自定义（粘贴模板）", L"Custom (paste)") }) SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)t);
    edit(ID_URL, Tr(L"站点地址 baseUrl", L"Site URL (baseUrl)"));
    edit(ID_KEY, L"API Key", ES_PASSWORD);
    edit(ID_CODE, Tr(L"模板代码（直接粘贴 ({ request, extractor }) 即可换成自定义模板）", L"Template code (paste a ({ request, extractor }) to use your own)"),
        ES_MULTILINE | ES_WANTRETURN | ES_AUTOVSCROLL | WS_VSCROLL | WS_HSCROLL);
    SetWindowSubclass(C(ID_CODE), CodeProc, 1, 0);
    edit(ID_DIV, Tr(L"换算除数", L"Divisor")); edit(ID_UNIT, Tr(L"显示单位", L"Unit")); edit(ID_LOW, Tr(L"低于多少标红", L"Low balance"));
    SendMessageW(C(ID_DIV), EM_SETCUEBANNER, TRUE, (LPARAM)L"68493.15");
    SendMessageW(C(ID_UNIT), EM_SETCUEBANNER, TRUE, (LPARAM)Tr(L"按模板返回", L"From template"));
    SendMessageW(C(ID_LOW), EM_SETCUEBANNER, TRUE, (LPARAM)Tr(L"不提醒", L"Off"));
    mk(L"STATIC", L"", SS_LEFT | SS_NOPREFIX, ID_MSG);
    mk(L"BUTTON", Tr(L"保存", L"Save"), WS_TABSTOP | BS_DEFPUSHBUTTON, ID_SAVE);
    mk(L"BUTTON", Tr(L"测试查询", L"Test"), WS_TABSTOP, ID_TEST);
    mk(L"BUTTON", Tr(L"删除", L"Delete"), WS_TABSTOP, ID_DEL);
}

static LRESULT CALLBACK Proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: win = h; dpi = GetDpiForWindow(h); Create(); Fonts(); Reload(L""); return 0;
    case WM_SIZE: Place(); return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO*)lp)->ptMinTrackSize = { P(620), P(520) }; return 0;
    case WM_DPICHANGED: {
        dpi = HIWORD(wp); Fonts(); RECT* r = (RECT*)lp;
        SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_CTLCOLORSTATIC: SetBkMode((HDC)wp, TRANSPARENT); return (LRESULT)GetSysColorBrush(COLOR_WINDOW);
    case WM_COMMAND: {
        int id = LOWORD(wp), ev = HIWORD(wp);
        if (armed && id != ID_DEL && (ev == BN_CLICKED || ev == LBN_SELCHANGE)) Disarm();
        if (id == ID_LIST && ev == LBN_SELCHANGE) { cur = (int)SendMessageW(C(ID_LIST), LB_GETCURSEL, 0, 0); Fill(); }
        else if (id == ID_TPL && ev == CBN_SELCHANGE) {
            if (!wcscmp(TplId(), L"custom") && custom.empty()) custom = Lf(Text(ID_CODE)); // 以当前内置模板为起点
            ShowTemplate();
        }
        else if (id == ID_CODE && ev == EN_CHANGE) { if (!wcscmp(TplId(), L"custom")) custom = Lf(Text(ID_CODE)); UpdateDivisor(); }
        else if (ev == BN_CLICKED) {
            if (id == ID_ADD) { cur = -1; Fill(); SetFocus(C(ID_NAME)); }
            else if (id == ID_SAVE) OnSave();
            else if (id == ID_TEST) OnTest();
            else if (id == ID_DEL) OnDelete();
            else if (id == ID_CLOSE) DestroyWindow(h);
        }
        return 0;
    }
    case WM_APP_TESTED: {
        std::unique_ptr<TestJob> j((TestJob*)lp);
        if (j->run != testRun) return 0;
        if (!j->r.ok) { Say(Pick(j->r.status, j->r.statusEn)); return 0; }
        const Item& it = j->r.items[0];
        std::wstring s = std::wstring(Tr(L"查询成功：余额 ", L"OK: balance ")) + it.valueText;
        for (auto& x : { Pick(it.subText, it.subTextEn), Pick(j->r.extra, j->r.extraEn) }) if (!x.empty()) s += L" · " + x;
        Say(s);
        return 0;
    }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static int Run(HINSTANCE hi, HWND ownerWnd) {
    owner = ownerWnd;
    if (HWND old = FindWindowW(L"UsageWidgetRelaySites", nullptr)) { ShowWindow(old, SW_RESTORE); SetForegroundWindow(old); return 0; }
    INITCOMMONCONTROLSEX ic{ sizeof(ic), ICC_STANDARD_CLASSES }; InitCommonControlsEx(&ic);
    WNDCLASSW wc = {}; wc.lpfnWndProc = Proc; wc.hInstance = hi; wc.hIcon = LoadIconW(hi, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW); wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW); wc.lpszClassName = L"UsageWidgetRelaySites";
    RegisterClassW(&wc);
    UINT d = GetDpiForSystem(); int w = MulDiv(720, d, 96), h = MulDiv(620, d, 96);
    RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    HWND hw = CreateWindowExW(WS_EX_CONTROLPARENT, wc.lpszClassName, Tr(L"中转站管理", L"Relay sites"), WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        wa.left + (wa.right - wa.left - w) / 2, wa.top + std::max(0, (int)(wa.bottom - wa.top - h) / 2), w, h, nullptr, nullptr, hi, nullptr);
    if (!hw) return 1;
    Place(); ShowWindow(hw, SW_SHOW); SetForegroundWindow(hw);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) if (!IsDialogMessageW(hw, &m)) { TranslateMessage(&m); DispatchMessageW(&m); }
    return 0;
}
} // namespace sm
