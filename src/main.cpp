// include windows scheisse
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <commctrl.h>
#include <commdlg.h>
#include <uxtheme.h>
#include <shlobj.h>
#include <shobjidl_core.h>  // for IVirtualDesktopManager
#include <objidl.h>
#include <gdiplus.h>
#pragma comment(lib, "Dwmapi.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "UxTheme.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "comdlg32.lib")
#include "resource.h"

#include <ctime>
#include <string>
#include <vector>
#include <unordered_map>
#include <cwctype>


// define IDs
#define ID_LIST_TODO            101
#define ID_EDIT_TODO            102
#define ID_BUTTON_ADD           103
#define ID_BUTTON_REMOVE        104
#define ID_BUTTON_DONE          105
#define ID_LIST_DONE            106
#define ID_LABEL_TODO           107
#define ID_LABEL_TODONE         108
#define ID_BUTTON_TODONE        110
#define ID_BUTTON_UP            111
#define ID_BUTTON_DOWN          112
#define ID_BUTTON_NOTE          113
#define ID_EDIT_NOTE            114
#define ID_EDIT_SEARCH          115
#define ID_BUTTON_RESTORE       116
#define ID_BUTTON_DELETE        117

#define ID_BUTTON_TAB           120  // needs multiple IDs (-> until ID_BUTTON_TAB + MAX_TABS)
#define MAX_TABS                7

// tab context menu
#define IDM_TAB_NEW             200
#define IDM_TAB_RENAME          201
#define IDM_TAB_LEFT            202
#define IDM_TAB_RIGHT           203
#define IDM_TAB_DELETE          204
#define IDM_COLOR_CUSTOM        205
#define IDM_COLOR_BASE          220  // + palette index

// colors
const COLORREF COL_BACKGROUND = RGB(30, 30, 30);
const COLORREF COL_BUTTON = RGB(50, 50, 50);
const COLORREF COL_BUTTON_PRESSED = RGB(70, 70, 70);
const COLORREF COL_OUTLINE = RGB(100, 100, 100);
const COLORREF COL_SELECTED = RGB(58, 58, 58);
const COLORREF COL_SEPARATOR = RGB(45, 45, 45);
const COLORREF COL_TEXT = RGB(255, 255, 255);
const COLORREF COL_TEXT_DONE = RGB(200, 200, 200);
const COLORREF COL_DIM = RGB(140, 140, 140);

// palette for tab colors (same colors as the old circle icons)
struct PaletteColor { const wchar_t* name; COLORREF color; };
const PaletteColor PALETTE[] = {
    { L"Purple",    RGB(0x68, 0x5D, 0xA4) },
    { L"Cyan",      RGB(0x00, 0xAD, 0xC1) },
    { L"Green",     RGB(0x9B, 0xC4, 0x37) },
    { L"Orange",    RGB(0xF3, 0x93, 0x45) },
    { L"Pink",      RGB(0xEA, 0x55, 0x8F) },
    { L"Yellow",    RGB(0xFE, 0xC9, 0x27) },
    { L"Red",       RGB(0xCB, 0x26, 0x49) },
    { L"Magenta",   RGB(0xBD, 0x44, 0x92) },
    { L"Violet",    RGB(0x9A, 0x5A, 0x9F) },
    { L"Blue",      RGB(0x00, 0x84, 0xC2) },
    { L"Dark blue", RGB(0x00, 0x66, 0x99) },
    { L"Teal",      RGB(0x00, 0xAD, 0x91) },
};
const int NUM_PALETTE = sizeof(PALETTE) / sizeof(PALETTE[0]);

// define sizes (units: 1 unit = 1 pixel at 144 DPI / 150% scaling)
const int ICON_SIZE = 16;
const int FONT_SIZE = 18;
const int SMALL_FONT_SIZE = 15;
const int MARGIN = 10;
const int LABEL_X_OFFSET = 10;
const int MAX_WIDTH = 360;
const int LABEL_HEIGHT = 20;
const int EDIT_HEIGHT = 25;
const int BUTTON_SIZE = 25;
const int LIST_HEIGHT = 200;
const int TAB_GAP = 5;
const int NOTE_HEIGHT = 75;
const int SEARCH_WIDTH = 130;
const int ITEM_PAD_X = 6;
const int ITEM_PAD_Y = 4;

// ---------------------------------------------------------------------------
// data
// ---------------------------------------------------------------------------

struct Task {
    std::wstring text;
    std::wstring note;
    std::wstring created;   // "YYYY-MM-DD HH:MM" (empty = unknown)
    std::wstring done;      // "YYYY-MM-DD HH:MM" or "YYYY-MM-DD" (only for done tasks)
};

struct Tab {
    std::wstring name;
    COLORREF color = RGB(0x68, 0x5D, 0xA4);
    std::vector<Task> todo;
    std::vector<Task> done;
};

std::vector<Tab> tabs;
int curTab = 0;
bool showDone = false;

// input mode of the edit box
enum InputMode { MODE_NONE, MODE_EDIT_TASK, MODE_RENAME_TAB };
InputMode inputMode = MODE_NONE;
int editIndex = -1;         // index of the task being edited

bool noteOpen = false;      // note field visible

// ---------------------------------------------------------------------------
// window handles & GDI objects
// ---------------------------------------------------------------------------

HWND hMainWnd;
HWND hListTodo, hListTodone, hEditTodo, hEditNote, hEditSearch, hLabelTodo, hLabelTodone;
HWND hButtonAdd, hButtonNote, hButtonRemove, hButtonDone, hButtonUp, hButtonDown, hButtonTodone;
HWND hButtonRestore, hButtonDelete;
HWND hTooltip;
std::vector<HWND> hTabButtons;

HBRUSH hBrushBackground = CreateSolidBrush(COL_BACKGROUND);
HBRUSH hBrushButtonBackground = CreateSolidBrush(COL_BUTTON);
HBRUSH hBrushButtonPressed = CreateSolidBrush(COL_BUTTON_PRESSED);
HBRUSH hBrushButtonBackgroundOutline = CreateSolidBrush(COL_OUTLINE);
HBRUSH hBrushSelected = CreateSolidBrush(COL_SELECTED);
HBRUSH hBrushSeparator = CreateSolidBrush(COL_SEPARATOR);

HFONT hFont = NULL;
HFONT hFontSmall = NULL;

HANDLE hMutex;
ULONG_PTR gdiplusToken = 0;

std::unordered_map<int, HICON> hIcons;

// hovered list item (for tooltips)
HWND hoverList = NULL;
int hoverIndex = -1;
std::wstring tooltipText;

// glyphs drawn in code
enum Glyph { GLYPH_NOTE };

// ---------------------------------------------------------------------------
// helpers
// ---------------------------------------------------------------------------

// trim function
std::wstring Trim(const std::wstring& str) {
    size_t start = 0;
    size_t end = str.size();

    while (start < end && iswspace(str[start])) start++;
    while (end > start && iswspace(str[end - 1])) end--;

    return str.substr(start, end - start);
}

// "\r\n" (edit control) -> "\n" (storage)
std::wstring StripCR(const std::wstring& s) {
    std::wstring r;
    r.reserve(s.size());
    for (wchar_t c : s) if (c != L'\r') r += c;
    return r;
}

// "\n" (storage) -> "\r\n" (edit control)
std::wstring ToEditNewlines(const std::wstring& s) {
    std::wstring r;
    r.reserve(s.size());
    for (wchar_t c : s) {
        if (c == L'\n') r += L'\r';
        r += c;
    }
    return r;
}

std::wstring ToLower(std::wstring s) {
    if (!s.empty()) CharLowerBuffW(&s[0], (DWORD)s.size());
    return s;
}

// get DPI
UINT GetDPI(HWND hwnd) {
    if (hwnd == NULL) {
        return GetDpiForSystem();
    }
    else {
        return GetDpiForWindow(hwnd);
    }
}

// DPI scaling
int ScaleByDPI(HWND hwnd, int value) {
    UINT dpi = GetDPI(hwnd);
    return MulDiv(value, dpi, 144);
}

// DPI scaling for the main window
int S(int value) {
    return ScaleByDPI(hMainWnd, value);
}

// current time "YYYY-MM-DD HH:MM"
std::wstring NowString() {
    std::time_t t = std::time(nullptr);
    std::tm lt;
    localtime_s(&lt, &t);
    wchar_t buf[32];
    swprintf(buf, 32, L"%04d-%02d-%02d %02d:%02d", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min);
    return buf;
}

// timestamp for file names "YYYYMMDD-HHMMSS"
std::wstring FileTimestamp() {
    std::time_t t = std::time(nullptr);
    std::tm lt;
    localtime_s(&lt, &t);
    wchar_t buf[32];
    swprintf(buf, 32, L"%04d%02d%02d-%02d%02d%02d", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, lt.tm_hour, lt.tm_min, lt.tm_sec);
    return buf;
}

// "YYYY-MM-DD..." -> "DD.MM.YY"
std::wstring ShortDate(const std::wstring& s) {
    if (s.size() < 10) return L"?";
    return s.substr(8, 2) + L"." + s.substr(5, 2) + L"." + s.substr(2, 2);
}

// "YYYY-MM-DD HH:MM" -> "DD.MM.YYYY HH:MM"
std::wstring LongDate(const std::wstring& s) {
    if (s.size() < 10) return L"unknown";
    std::wstring r = s.substr(8, 2) + L"." + s.substr(5, 2) + L"." + s.substr(0, 4);
    if (s.size() >= 16) r += L" " + s.substr(11, 5);
    return r;
}

std::wstring ColorToHex(COLORREF c) {
    wchar_t buf[16];
    swprintf(buf, 16, L"#%02X%02X%02X", GetRValue(c), GetGValue(c), GetBValue(c));
    return buf;
}

bool HexToColor(const std::wstring& s, COLORREF& out) {
    if (s.size() != 7 || s[0] != L'#') return false;
    for (size_t i = 1; i < 7; i++) if (!iswxdigit(s[i])) return false;
    unsigned long v = wcstoul(s.c_str() + 1, nullptr, 16);
    out = RGB((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF);
    return true;
}

// ---------------------------------------------------------------------------
// files & encoding
// ---------------------------------------------------------------------------

std::string ToUtf8(const std::wstring& w) {
    if (w.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), NULL, 0, NULL, NULL);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, NULL, NULL);
    return s;
}

// decode bytes with a code page; strict = fail on invalid sequences
bool DecodeBytes(const std::string& bytes, UINT codePage, bool strict, std::wstring& out) {
    out.clear();
    if (bytes.empty()) return true;
    DWORD flags = strict ? MB_ERR_INVALID_CHARS : 0;
    int n = MultiByteToWideChar(codePage, flags, bytes.data(), (int)bytes.size(), NULL, 0);
    if (n <= 0) return false;
    out.resize(n);
    MultiByteToWideChar(codePage, flags, bytes.data(), (int)bytes.size(), &out[0], n);
    return true;
}

std::string StripUtf8Bom(const std::string& s) {
    if (s.size() >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF) {
        return s.substr(3);
    }
    return s;
}

bool FileExists(const std::wstring& path) {
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

bool ReadFileBytes(const std::wstring& path, std::string& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;

    LARGE_INTEGER size;
    if (!GetFileSizeEx(h, &size) || size.QuadPart > 64 * 1024 * 1024) {
        CloseHandle(h);
        return false;
    }

    out.resize((size_t)size.QuadPart);
    DWORD read = 0;
    bool ok = out.empty() || (ReadFile(h, &out[0], (DWORD)out.size(), &read, NULL) && read == out.size());
    CloseHandle(h);
    return ok;
}

// write to a temp file first, then replace the target -> never a half-written file
bool WriteFileAtomic(const std::wstring& path, const std::string& data) {
    std::wstring tmp = path + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return false;

    DWORD written = 0;
    bool ok = data.empty() || (WriteFile(h, data.data(), (DWORD)data.size(), &written, NULL) && written == data.size());
    ok = ok && FlushFileBuffers(h);
    CloseHandle(h);

    if (ok) ok = MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    if (!ok) DeleteFileW(tmp.c_str());
    return ok;
}

// get AppData folder
std::wstring GetAppDataFolder() {
    wchar_t path[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, path))) {
        std::wstring appFolder = std::wstring(path) + L"\\TodoApp";

        // create folder if it doesn't exist
        CreateDirectoryW(appFolder.c_str(), NULL);
        return appFolder;
    }
    return L"";
}

std::wstring GetDataFilePath() {
    std::wstring folder = GetAppDataFolder();
    if (folder.empty()) return L"";
    return folder + L"\\data.json";
}

// ---------------------------------------------------------------------------
// minimal JSON
// ---------------------------------------------------------------------------

struct JVal {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    bool b = false;
    double num = 0;
    std::wstring str;
    std::vector<JVal> arr;
    std::vector<std::wstring> keys;     // object keys
    std::vector<JVal> vals;             // object values

    const JVal* Get(const wchar_t* key) const {
        if (type != Object) return nullptr;
        for (size_t i = 0; i < keys.size(); i++) {
            if (keys[i] == key) return &vals[i];
        }
        return nullptr;
    }

    std::wstring GetString(const wchar_t* key) const {
        const JVal* v = Get(key);
        return (v && v->type == String) ? v->str : L"";
    }
};

class JsonParser {
public:
    explicit JsonParser(const std::wstring& text) : s(text) {}

    bool Parse(JVal& out) {
        pos = 0;
        if (!Value(out, 0)) return false;
        SkipWs();
        return pos == s.size();
    }

private:
    const std::wstring& s;
    size_t pos = 0;

    void SkipWs() {
        while (pos < s.size() && (s[pos] == L' ' || s[pos] == L'\t' || s[pos] == L'\n' || s[pos] == L'\r')) pos++;
    }

    bool Literal(const wchar_t* lit) {
        size_t n = wcslen(lit);
        if (s.compare(pos, n, lit) == 0) {
            pos += n;
            return true;
        }
        return false;
    }

    bool Value(JVal& v, int depth) {
        if (depth > 32) return false;
        SkipWs();
        if (pos >= s.size()) return false;

        wchar_t c = s[pos];
        if (c == L'{') return Object(v, depth);
        if (c == L'[') return Array(v, depth);
        if (c == L'"') { v.type = JVal::String; return String(v.str); }
        if (Literal(L"true")) { v.type = JVal::Bool; v.b = true; return true; }
        if (Literal(L"false")) { v.type = JVal::Bool; v.b = false; return true; }
        if (Literal(L"null")) { v.type = JVal::Null; return true; }
        return Number(v);
    }

    bool Number(JVal& v) {
        size_t start = pos;
        while (pos < s.size() && (iswdigit(s[pos]) || s[pos] == L'-' || s[pos] == L'+' || s[pos] == L'.' || s[pos] == L'e' || s[pos] == L'E')) pos++;
        if (pos == start) return false;
        v.type = JVal::Number;
        v.num = _wtof(s.substr(start, pos - start).c_str());
        return true;
    }

    bool String(std::wstring& out) {
        pos++;  // opening quote
        while (pos < s.size()) {
            wchar_t c = s[pos++];
            if (c == L'"') return true;
            if (c != L'\\') {
                out += c;
                continue;
            }
            if (pos >= s.size()) return false;
            wchar_t e = s[pos++];
            switch (e) {
                case L'"':  out += L'"'; break;
                case L'\\': out += L'\\'; break;
                case L'/':  out += L'/'; break;
                case L'b':  out += L'\b'; break;
                case L'f':  out += L'\f'; break;
                case L'n':  out += L'\n'; break;
                case L'r':  out += L'\r'; break;
                case L't':  out += L'\t'; break;
                case L'u': {
                    if (pos + 4 > s.size()) return false;
                    unsigned code = 0;
                    for (int k = 0; k < 4; k++) {
                        wchar_t h = s[pos++];
                        code <<= 4;
                        if (h >= L'0' && h <= L'9') code |= h - L'0';
                        else if (h >= L'a' && h <= L'f') code |= h - L'a' + 10;
                        else if (h >= L'A' && h <= L'F') code |= h - L'A' + 10;
                        else return false;
                    }
                    out += (wchar_t)code;  // UTF-16: surrogate pairs come as two \u escapes
                    break;
                }
                default: return false;
            }
        }
        return false;
    }

    bool Array(JVal& v, int depth) {
        pos++;
        v.type = JVal::Array;
        SkipWs();
        if (pos < s.size() && s[pos] == L']') { pos++; return true; }
        while (true) {
            v.arr.emplace_back();
            if (!Value(v.arr.back(), depth + 1)) return false;
            SkipWs();
            if (pos >= s.size()) return false;
            if (s[pos] == L',') { pos++; continue; }
            if (s[pos] == L']') { pos++; return true; }
            return false;
        }
    }

    bool Object(JVal& v, int depth) {
        pos++;
        v.type = JVal::Object;
        SkipWs();
        if (pos < s.size() && s[pos] == L'}') { pos++; return true; }
        while (true) {
            SkipWs();
            if (pos >= s.size() || s[pos] != L'"') return false;
            std::wstring key;
            if (!String(key)) return false;
            SkipWs();
            if (pos >= s.size() || s[pos] != L':') return false;
            pos++;
            v.keys.push_back(key);
            v.vals.emplace_back();
            if (!Value(v.vals.back(), depth + 1)) return false;
            SkipWs();
            if (pos >= s.size()) return false;
            if (s[pos] == L',') { pos++; continue; }
            if (s[pos] == L'}') { pos++; return true; }
            return false;
        }
    }
};

std::wstring JsonString(const std::wstring& s) {
    std::wstring r = L"\"";
    for (wchar_t c : s) {
        switch (c) {
            case L'"':  r += L"\\\""; break;
            case L'\\': r += L"\\\\"; break;
            case L'\n': r += L"\\n"; break;
            case L'\r': r += L"\\r"; break;
            case L'\t': r += L"\\t"; break;
            default:
                if (c < 0x20) {
                    wchar_t buf[8];
                    swprintf(buf, 8, L"\\u%04x", (unsigned)c);
                    r += buf;
                }
                else {
                    r += c;
                }
        }
    }
    return r + L"\"";
}

// ---------------------------------------------------------------------------
// save / load / migrate
// ---------------------------------------------------------------------------

std::wstring TasksToJson(const std::vector<Task>& tasks, bool isDone) {
    std::wstring j;
    for (size_t i = 0; i < tasks.size(); i++) {
        const Task& t = tasks[i];
        j += (i ? L"," : L"");
        j += L"\n        {\"text\": " + JsonString(t.text) + L", \"note\": " + JsonString(t.note) + L", \"created\": " + JsonString(t.created);
        if (isDone) j += L", \"done\": " + JsonString(t.done);
        j += L"}";
    }
    if (!tasks.empty()) j += L"\n      ";
    return j;
}

bool SaveData() {
    std::wstring path = GetDataFilePath();
    if (path.empty()) return false;

    std::wstring j = L"{\n  \"version\": 1,\n";
    j += L"  \"selectedTab\": " + std::to_wstring(curTab) + L",\n";
    j += L"  \"showDone\": " + std::wstring(showDone ? L"true" : L"false") + L",\n";
    j += L"  \"tabs\": [";
    for (size_t i = 0; i < tabs.size(); i++) {
        const Tab& t = tabs[i];
        j += (i ? L"," : L"");
        j += L"\n    {\n";
        j += L"      \"name\": " + JsonString(t.name) + L",\n";
        j += L"      \"color\": " + JsonString(ColorToHex(t.color)) + L",\n";
        j += L"      \"todo\": [" + TasksToJson(t.todo, false) + L"],\n";
        j += L"      \"done\": [" + TasksToJson(t.done, true) + L"]\n";
        j += L"    }";
    }
    j += L"\n  ]\n}\n";

    bool ok = WriteFileAtomic(path, ToUtf8(j));

    // warn once per session if saving fails
    static bool warned = false;
    if (!ok && !warned) {
        warned = true;
        MessageBoxW(hMainWnd, (L"Could not save your tasks to:\n" + path).c_str(), L"TODO", MB_OK | MB_ICONWARNING);
    }
    return ok;
}

std::vector<Task> TasksFromJson(const JVal* arr, bool isDone) {
    std::vector<Task> tasks;
    if (!arr || arr->type != JVal::Array) return tasks;
    for (const JVal& v : arr->arr) {
        Task t;
        t.text = Trim(v.GetString(L"text"));
        t.note = StripCR(v.GetString(L"note"));
        t.created = v.GetString(L"created");
        if (isDone) t.done = v.GetString(L"done");
        if (!t.text.empty()) tasks.push_back(t);
    }
    return tasks;
}

bool ParseData(const std::wstring& text) {
    JVal root;
    JsonParser parser(text);
    if (!parser.Parse(root) || root.type != JVal::Object) return false;

    const JVal* jtabs = root.Get(L"tabs");
    if (!jtabs || jtabs->type != JVal::Array) return false;

    std::vector<Tab> loaded;
    for (const JVal& jt : jtabs->arr) {
        if (loaded.size() >= MAX_TABS) break;
        Tab t;
        t.name = jt.GetString(L"name");
        if (t.name.empty()) t.name = L"Tab " + std::to_wstring(loaded.size() + 1);
        if (!HexToColor(jt.GetString(L"color"), t.color)) t.color = PALETTE[loaded.size() % NUM_PALETTE].color;
        t.todo = TasksFromJson(jt.Get(L"todo"), false);
        t.done = TasksFromJson(jt.Get(L"done"), true);
        loaded.push_back(t);
    }

    tabs = loaded;
    const JVal* sel = root.Get(L"selectedTab");
    curTab = (sel && sel->type == JVal::Number) ? (int)sel->num : 0;
    const JVal* sd = root.Get(L"showDone");
    showDone = sd && sd->type == JVal::Bool && sd->b;
    return true;
}

// read an old .txt list (UTF-8 if valid, otherwise Windows-1252 as the old app wrote it)
bool ReadOldLines(const std::wstring& path, std::vector<std::wstring>& lines) {
    std::string bytes;
    if (!ReadFileBytes(path, bytes)) return false;
    bytes = StripUtf8Bom(bytes);

    std::wstring text;
    if (!DecodeBytes(bytes, CP_UTF8, true, text)) DecodeBytes(bytes, 1252, false, text);

    lines.clear();
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find(L'\n', start);
        if (end == std::wstring::npos) end = text.size();
        std::wstring line = Trim(text.substr(start, end - start));
        if (!line.empty()) lines.push_back(line);
        start = end + 1;
    }
    return true;
}

std::wstring OldFileName(const std::wstring& base, int idx) {
    return base + L"_" + std::to_wstring(idx) + L".txt";
}

// import todo_N.txt / todone_N.txt (old format, 5 circles)
bool MigrateOldFiles(const std::wstring& folder) {
    std::vector<Tab> migrated;
    bool found = false;

    // old circles were laid out right to left -> circle 4 was the leftmost
    for (int oldIdx = 4; oldIdx >= 0; oldIdx--) {
        Tab tab;
        tab.name = L"Tab " + std::to_wstring(5 - oldIdx);
        tab.color = PALETTE[oldIdx].color;

        std::vector<std::wstring> lines;
        if (ReadOldLines(folder + L"\\" + OldFileName(L"todo", oldIdx), lines)) {
            found = true;
            for (const std::wstring& line : lines) {
                tab.todo.push_back({ line, L"", L"", L"" });
            }
        }

        if (ReadOldLines(folder + L"\\" + OldFileName(L"todone", oldIdx), lines)) {
            found = true;
            for (const std::wstring& line : lines) {
                Task t;
                // "[dd.mm.yy] text"
                if (line.size() > 11 && line[0] == L'[' && line[3] == L'.' && line[6] == L'.' && line[9] == L']') {
                    t.done = L"20" + line.substr(7, 2) + L"-" + line.substr(4, 2) + L"-" + line.substr(1, 2);
                    t.text = Trim(line.substr(10));
                }
                else {
                    t.text = line;
                }
                if (!t.text.empty()) tab.done.push_back(t);
            }
        }

        migrated.push_back(tab);
    }

    if (!found) return false;
    tabs = migrated;
    curTab = 0;
    showDone = false;
    return true;
}

// move the old .txt files into a backup folder after a successful migration
void BackupOldFiles(const std::wstring& folder) {
    std::wstring backup = folder + L"\\old_txt_backup";
    CreateDirectoryW(backup.c_str(), NULL);
    for (int i = 0; i < 5; i++) {
        for (const wchar_t* base : { L"todo", L"todone" }) {
            std::wstring name = OldFileName(base, i);
            std::wstring src = folder + L"\\" + name;
            if (FileExists(src)) {
                MoveFileExW(src.c_str(), (backup + L"\\" + name).c_str(), MOVEFILE_REPLACE_EXISTING);
            }
        }
    }
}

// load data.json, or migrate the old files; returns false if the app should not start
bool LoadOrMigrate() {
    std::wstring folder = GetAppDataFolder();
    if (folder.empty()) {
        MessageBoxW(NULL, L"Could not find the AppData folder.", L"TODO", MB_OK | MB_ICONERROR);
        return false;
    }
    std::wstring path = folder + L"\\data.json";

    if (FileExists(path)) {
        std::string bytes;
        if (!ReadFileBytes(path, bytes)) {
            // don't start: we would overwrite the file with an empty list
            MessageBoxW(NULL, (L"Could not read:\n" + path + L"\n\nIs it opened in another program?").c_str(), L"TODO", MB_OK | MB_ICONERROR);
            return false;
        }

        std::wstring text;
        if (DecodeBytes(StripUtf8Bom(bytes), CP_UTF8, true, text) && ParseData(text)) {
            // ok
        }
        else {
            // keep the broken file, start fresh
            std::wstring broken = folder + L"\\data.broken-" + FileTimestamp() + L".json";
            MoveFileExW(path.c_str(), broken.c_str(), MOVEFILE_REPLACE_EXISTING);
            MessageBoxW(NULL, (L"data.json could not be read and was renamed to:\n" + broken + L"\n\nStarting with an empty list.").c_str(),
                        L"TODO", MB_OK | MB_ICONWARNING);
            tabs.clear();
        }
    }
    else if (MigrateOldFiles(folder)) {
        if (SaveData()) BackupOldFiles(folder);
    }

    if (tabs.empty()) {
        Tab t;
        t.name = L"Todo";
        t.color = PALETTE[0].color;
        tabs.push_back(t);
    }
    if (curTab < 0 || curTab >= (int)tabs.size()) curTab = 0;
    return true;
}

// ---------------------------------------------------------------------------
// drawing helpers
// ---------------------------------------------------------------------------

// initialize fonts
void InitFont(HWND hwnd) {
    NONCLIENTMETRICS ncm = { sizeof(NONCLIENTMETRICS) };
    SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);

    if (hFont) DeleteObject(hFont);
    if (hFontSmall) DeleteObject(hFontSmall);

    ncm.lfMessageFont.lfHeight = -ScaleByDPI(hwnd, FONT_SIZE);
    hFont = CreateFontIndirect(&ncm.lfMessageFont);

    ncm.lfMessageFont.lfHeight = -ScaleByDPI(hwnd, SMALL_FONT_SIZE);
    hFontSmall = CreateFontIndirect(&ncm.lfMessageFont);
}

// apply color of title bar
void SetTitleBarColor(HWND hwnd) {
    DWORD color = COL_BACKGROUND; // dark title bar color
    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &color, sizeof(color));

    DWORD textColor = COL_TEXT; // white title bar text
    DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, &textColor, sizeof(textColor));
}

// apply font and dark color theme to all elements
void ApplyDarkThemeToChildren(HWND hwndParent) {
    HWND child = GetWindow(hwndParent, GW_CHILD);
    while (child) {
        SendMessage(child, WM_SETFONT, (WPARAM)hFont, TRUE);
        SetWindowTheme(child, L"DarkMode_Explorer", NULL);
        child = GetWindow(child, GW_HWNDNEXT);
    }
}

// dark context menus (undocumented uxtheme API, Windows 10 1903+)
void EnableDarkMenus() {
    HMODULE ux = LoadLibraryExW(L"uxtheme.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!ux) return;
    typedef int (WINAPI* SetPreferredAppModeFn)(int);
    typedef void (WINAPI* FlushMenuThemesFn)();
    SetPreferredAppModeFn setMode = (SetPreferredAppModeFn)GetProcAddress(ux, MAKEINTRESOURCEA(135));
    FlushMenuThemesFn flush = (FlushMenuThemesFn)GetProcAddress(ux, MAKEINTRESOURCEA(136));
    if (setMode) setMode(2);  // force dark
    if (flush) flush();
}

Gdiplus::Color ToGdiColor(COLORREF c) {
    return Gdiplus::Color(255, GetRValue(c), GetGValue(c), GetBValue(c));
}

// anti-aliased filled circle
void DrawCircle(HDC hdc, int cx, int cy, int diameter, COLORREF color) {
    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
    Gdiplus::SolidBrush brush(ToGdiColor(color));
    float d = (float)diameter;
    g.FillEllipse(&brush, cx - d / 2, cy - d / 2, d, d);
}

// small line icons drawn in code
void DrawGlyph(HDC hdc, int cx, int cy, int size, Glyph glyph) {
    Gdiplus::Graphics g(hdc);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);

    float s = (float)size;
    float x0 = cx - s / 2, y0 = cy - s / 2;
    Gdiplus::Pen pen(Gdiplus::Color(255, 0x8C, 0x8C, 0x8C), s / 8);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);

    if (glyph == GLYPH_NOTE) {
        // three text lines
        g.DrawLine(&pen, x0 + s * 0.15f, y0 + s * 0.25f, x0 + s * 0.85f, y0 + s * 0.25f);
        g.DrawLine(&pen, x0 + s * 0.15f, y0 + s * 0.50f, x0 + s * 0.85f, y0 + s * 0.50f);
        g.DrawLine(&pen, x0 + s * 0.15f, y0 + s * 0.75f, x0 + s * 0.60f, y0 + s * 0.75f);
    }
}

// circle bitmap with alpha (for the color menu)
HBITMAP CreateCircleBitmap(int size, COLORREF color) {
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = size;
    bi.bmiHeader.biHeight = -size;  // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP hbm = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!hbm) return NULL;
    memset(bits, 0, size * size * 4);

    Gdiplus::Bitmap bmp(size, size, size * 4, PixelFormat32bppPARGB, (BYTE*)bits);
    Gdiplus::Graphics g(&bmp);
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    Gdiplus::SolidBrush brush(ToGdiColor(color));
    g.FillEllipse(&brush, 1.0f, 1.0f, size - 2.0f, size - 2.0f);
    return hbm;
}

// ---------------------------------------------------------------------------
// lists
// ---------------------------------------------------------------------------

std::vector<Task>& TodoTasks() { return tabs[curTab].todo; }
std::vector<Task>& DoneTasks() { return tabs[curTab].done; }

const Task* GetListTask(UINT ctlId, int dataIdx) {
    std::vector<Task>& v = (ctlId == ID_LIST_TODO) ? TodoTasks() : DoneTasks();
    if (dataIdx < 0 || dataIdx >= (int)v.size()) return nullptr;
    return &v[dataIdx];
}

// task index of the selected item, -1 if none
int GetSelectedTaskIndex(HWND hList) {
    int sel = (int)SendMessage(hList, LB_GETCURSEL, 0, 0);
    if (sel == LB_ERR) return -1;
    return (int)SendMessage(hList, LB_GETITEMDATA, sel, 0);
}

// geometry of one list item (relative to its top left corner)
struct ItemLayout {
    RECT date = {};
    RECT text = {};
    RECT note = {};
    int height = 0;
};

ItemLayout LayoutTaskItem(HDC hdc, bool isDone, const Task& t, int width) {
    ItemLayout L;
    int padX = S(ITEM_PAD_X), padY = S(ITEM_PAD_Y);
    int left = padX;
    int right = width - padX;

    TEXTMETRIC tm;
    HFONT old = (HFONT)SelectObject(hdc, hFont);
    GetTextMetrics(hdc, &tm);
    int lineHeight = tm.tmHeight;

    if (isDone) {
        SelectObject(hdc, hFontSmall);
        SIZE sz;
        GetTextExtentPoint32W(hdc, L"00.00.00", 8, &sz);
        L.date = { padX, padY, padX + sz.cx, padY + lineHeight };
        left = padX + sz.cx + S(8);
    }

    SelectObject(hdc, hFont);
    RECT rt = { left, padY, right, padY };
    DrawTextW(hdc, t.text.c_str(), -1, &rt, DT_CALCRECT | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX);
    rt.right = right;
    if (rt.bottom - rt.top < lineHeight) rt.bottom = rt.top + lineHeight;
    L.text = rt;
    int y = rt.bottom;

    if (!t.note.empty()) {
        SelectObject(hdc, hFontSmall);
        RECT rn = { left, y + S(1), right, y + S(1) };
        DrawTextW(hdc, t.note.c_str(), -1, &rn, DT_CALCRECT | DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX);
        rn.right = right;
        L.note = rn;
        y = rn.bottom;
    }

    SelectObject(hdc, old);
    L.height = y + padY;
    return L;
}

void MeasureTaskItem(LPMEASUREITEMSTRUCT mis) {
    HWND hList = (mis->CtlID == ID_LIST_TODO) ? hListTodo : hListTodone;
    const Task* t = GetListTask(mis->CtlID, (int)mis->itemData);
    if (!t) {
        mis->itemHeight = S(EDIT_HEIGHT);
        return;
    }

    RECT rc;
    GetClientRect(hList, &rc);
    HDC hdc = GetDC(hList);
    ItemLayout L = LayoutTaskItem(hdc, mis->CtlID == ID_LIST_DONE, *t, rc.right - rc.left);
    ReleaseDC(hList, hdc);

    mis->itemHeight = L.height > 255 ? 255 : L.height;  // list box limit
}

void DrawTaskItem(LPDRAWITEMSTRUCT dis) {
    if (dis->itemID == (UINT)-1) return;
    if (!(dis->itemAction & (ODA_DRAWENTIRE | ODA_SELECT))) return;  // no focus rectangle

    const Task* t = GetListTask(dis->CtlID, (int)dis->itemData);
    if (!t) return;

    bool isDone = dis->CtlID == ID_LIST_DONE;
    bool selected = (dis->itemState & ODS_SELECTED) != 0;
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;

    int saved = SaveDC(hdc);
    IntersectClipRect(hdc, rc.left, rc.top, rc.right, rc.bottom);

    FillRect(hdc, &rc, selected ? hBrushSelected : hBrushBackground);

    ItemLayout L = LayoutTaskItem(hdc, isDone, *t, rc.right - rc.left);
    OffsetRect(&L.date, rc.left, rc.top);
    OffsetRect(&L.text, rc.left, rc.top);
    OffsetRect(&L.note, rc.left, rc.top);

    SetBkMode(hdc, TRANSPARENT);

    if (isDone) {
        SelectObject(hdc, hFontSmall);
        SetTextColor(hdc, COL_DIM);
        DrawTextW(hdc, ShortDate(t->done).c_str(), -1, &L.date, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    }

    SelectObject(hdc, hFont);
    SetTextColor(hdc, isDone ? COL_TEXT_DONE : COL_TEXT);
    DrawTextW(hdc, t->text.c_str(), -1, &L.text, DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX);

    if (!t->note.empty()) {
        SelectObject(hdc, hFontSmall);
        SetTextColor(hdc, COL_DIM);
        DrawTextW(hdc, t->note.c_str(), -1, &L.note, DT_WORDBREAK | DT_EDITCONTROL | DT_NOPREFIX);
    }

    // separator line
    RECT sep = { rc.left + S(ITEM_PAD_X), rc.bottom - 1, rc.right - S(ITEM_PAD_X), rc.bottom };
    FillRect(hdc, &sep, hBrushSeparator);

    // task currently being edited -> outline in tab color
    if (!isDone && inputMode == MODE_EDIT_TASK && (int)dis->itemData == editIndex) {
        HBRUSH hb = CreateSolidBrush(tabs[curTab].color);
        FrameRect(hdc, &rc, hb);
        RECT inner = rc;
        InflateRect(&inner, -1, -1);
        FrameRect(hdc, &inner, hb);
        DeleteObject(hb);
    }

    RestoreDC(hdc, saved);
}

void UpdateLabels() {
    if (inputMode == MODE_RENAME_TAB) {
        SetWindowTextW(hLabelTodo, L"Rename tab:");
    }
    else {
        std::wstring s = tabs[curTab].name + L" (" + std::to_wstring(TodoTasks().size()) + L")";
        SetWindowTextW(hLabelTodo, s.c_str());
    }

    int shown = (int)SendMessage(hListTodone, LB_GETCOUNT, 0, 0);
    int total = (int)DoneTasks().size();
    std::wstring d = L"Done (" + std::to_wstring(shown);
    if (shown != total) d += L" of " + std::to_wstring(total);
    d += L")";
    SetWindowTextW(hLabelTodone, d.c_str());
}

// get text from edit field
std::wstring GetEditText(HWND hEdit) {
    int len = GetWindowTextLengthW(hEdit);
    std::wstring text(len, L'\0');
    if (len > 0) GetWindowTextW(hEdit, &text[0], len + 1);
    return text;
}

// rebuild both list boxes from the data of the current tab
void ScrollListTo(HWND hList, int top);

void RefreshLists() {
    // keep the scroll positions
    int topTodo = (int)SendMessage(hListTodo, LB_GETTOPINDEX, 0, 0);
    int topDone = (int)SendMessage(hListTodone, LB_GETTOPINDEX, 0, 0);

    SendMessage(hListTodo, WM_SETREDRAW, FALSE, 0);
    SendMessage(hListTodo, LB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < TodoTasks().size(); i++) {
        SendMessage(hListTodo, LB_ADDSTRING, 0, (LPARAM)i);
    }
    SendMessage(hListTodo, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(hListTodo, NULL, TRUE);

    std::wstring query = ToLower(Trim(GetEditText(hEditSearch)));
    SendMessage(hListTodone, WM_SETREDRAW, FALSE, 0);
    SendMessage(hListTodone, LB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < DoneTasks().size(); i++) {
        const Task& t = DoneTasks()[i];
        // search text, note and both dates (e.g. "24.11.", "11.2026", "2026-11")
        if (!query.empty()) {
            std::wstring haystack = t.text + L"\n" + t.note + L"\n" + LongDate(t.created) + L"\n" + LongDate(t.done) + L"\n" +
                                    ShortDate(t.done) + L"\n" + t.created + L"\n" + t.done;
            if (ToLower(haystack).find(query) == std::wstring::npos) continue;
        }
        SendMessage(hListTodone, LB_ADDSTRING, 0, (LPARAM)i);
    }
    SendMessage(hListTodone, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(hListTodone, NULL, TRUE);

    ScrollListTo(hListTodo, topTodo);
    ScrollListTo(hListTodone, topDone);

    hoverIndex = -1;
    UpdateLabels();
}

// ---------------------------------------------------------------------------
// layout
// ---------------------------------------------------------------------------

// get outline of list box with desired with and height
RECT GetAdjustedWindowRect(HWND hwnd, int clientWidth, int clientHeight) {
    RECT rc = { 0, 0, clientWidth, clientHeight };
    DWORD style = GetWindowLong(hwnd, GWL_STYLE);
    DWORD exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
    AdjustWindowRectEx(&rc, style, FALSE, exStyle);
    return rc;
}

// place buttons in a column, vertically centered next to a list
void PlaceButtonColumn(HWND* buttons, int count, int x, int top, int height) {
    int b = S(BUTTON_SIZE), m = S(MARGIN);
    int total = count * b + (count - 1) * m;
    int y = top + (height - total) / 2;
    for (int i = 0; i < count; i++) {
        MoveWindow(buttons[i], x, y, b, b, TRUE);
        y += b + m;
    }
}

void LayoutControls(HWND hwnd) {
    // get DPI scaled versions of scales
    int margin = S(MARGIN);
    int labelXoffset = S(LABEL_X_OFFSET);
    int maxWidth = S(MAX_WIDTH);
    int labelHeight = S(LABEL_HEIGHT);
    int buttonSize = S(BUTTON_SIZE);
    int listHeight = S(LIST_HEIGHT);
    int tabGap = S(TAB_GAP);

    // labels are as tall as the font's line height (incl. descenders like g, p, parentheses)
    HDC hdc = GetDC(hwnd);
    HFONT oldFont = (HFONT)SelectObject(hdc, hFont);
    TEXTMETRIC tm;
    GetTextMetrics(hdc, &tm);
    SelectObject(hdc, oldFont);
    ReleaseDC(hwnd, hdc);
    int labelTextHeight = tm.tmHeight;

    // edit boxes: text line + inner padding + 1px border on each side, at least EDIT_HEIGHT
    int editHeight = tm.tmHeight + 2 * GetSystemMetricsForDpi(SM_CYBORDER, GetDPI(hwnd)) + S(6);
    if (editHeight < S(EDIT_HEIGHT)) editHeight = S(EDIT_HEIGHT);

    int yOffset = 0;
    int xRight = maxWidth - margin - buttonSize;  // x of the right button column

    // button todone
    MoveWindow(hButtonTodone, xRight, yOffset, buttonSize, buttonSize, TRUE);

    // tab buttons (left to right, right aligned next to the todone button)
    int n = (int)hTabButtons.size();
    int tabsLeft = xRight - 2 * margin - (n * buttonSize + (n - 1) * tabGap);
    for (int i = 0; i < n; i++) {
        MoveWindow(hTabButtons[i], tabsLeft + i * (buttonSize + tabGap), yOffset, buttonSize, buttonSize, TRUE);
    }

    // label todo
    MoveWindow(hLabelTodo, margin + labelXoffset, yOffset + (buttonSize - labelTextHeight) / 2,
               tabsLeft - margin - (margin + labelXoffset), labelTextHeight, TRUE);
    yOffset += labelHeight + margin;

    // list box todo + button column
    RECT rcList = GetAdjustedWindowRect(hListTodo, maxWidth - (buttonSize + 3 * margin), listHeight);
    int listWidth = rcList.right - rcList.left;
    int listOuterHeight = rcList.bottom - rcList.top;
    MoveWindow(hListTodo, margin, yOffset, listWidth, listOuterHeight, TRUE);

    HWND todoButtons[] = { hButtonUp, hButtonDown, hButtonRemove, hButtonDone };
    PlaceButtonColumn(todoButtons, 4, xRight, yOffset, listOuterHeight);
    yOffset += listOuterHeight + margin;

    // edit todo + note button + add button
    int xNote = xRight - tabGap - buttonSize;
    MoveWindow(hEditTodo, margin, yOffset, xNote - 2 * margin, editHeight, TRUE);
    int yEditButtons = yOffset + (editHeight - buttonSize) / 2;  // centered next to the (possibly taller) edit box
    MoveWindow(hButtonNote, xNote, yEditButtons, buttonSize, buttonSize, TRUE);
    MoveWindow(hButtonAdd, xRight, yEditButtons, buttonSize, buttonSize, TRUE);
    yOffset += editHeight;

    // note field
    if (noteOpen) {
        yOffset += tabGap;
        MoveWindow(hEditNote, margin, yOffset, xNote - 2 * margin, S(NOTE_HEIGHT), TRUE);
        ShowWindow(hEditNote, SW_SHOW);
        yOffset += S(NOTE_HEIGHT);
    }
    else {
        ShowWindow(hEditNote, SW_HIDE);
    }

    // done section is always laid out (also while hidden), so its items are measured with the right width
    int yDone = yOffset + margin;

    // label todone + search
    int searchWidth = S(SEARCH_WIDTH);
    int xSearch = margin + listWidth - searchWidth;
    MoveWindow(hLabelTodone, margin + labelXoffset, yDone + (editHeight - labelTextHeight) / 2,
               xSearch - margin - (margin + labelXoffset), labelTextHeight, TRUE);
    MoveWindow(hEditSearch, xSearch, yDone, searchWidth, editHeight, TRUE);
    yDone += editHeight + tabGap;

    // list box todone + button column
    MoveWindow(hListTodone, margin, yDone, listWidth, listOuterHeight, TRUE);
    HWND doneButtons[] = { hButtonRestore, hButtonDelete };
    PlaceButtonColumn(doneButtons, 2, xRight, yDone, listOuterHeight);
    yDone += listOuterHeight + margin;

    yOffset = showDone ? yDone : yOffset + margin;

    int doneCmd = showDone ? SW_SHOW : SW_HIDE;
    for (HWND h : { hLabelTodone, hEditSearch, hListTodone, hButtonRestore, hButtonDelete }) {
        ShowWindow(h, doneCmd);
    }

    RECT rcWindow = { 0, 0, maxWidth, yOffset };
    AdjustWindowRectExForDpi(&rcWindow, WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE, WS_EX_TOPMOST, GetDPI(hwnd));
    SetWindowPos(hwnd, NULL, 0, 0, rcWindow.right - rcWindow.left, rcWindow.bottom - rcWindow.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

// ---------------------------------------------------------------------------
// subclasses
// ---------------------------------------------------------------------------

// buttons: ignore keyboard (no accidental actions via space/enter on a focused button)
LRESULT CALLBACK ButtonSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR) {
    switch (msg) {
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_CHAR:
            return 0;
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

void CommitInput();

// edit box: enter adds / saves
LRESULT CALLBACK EditSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR) {
    switch (msg) {
        case WM_KEYDOWN:
            if (wParam == VK_RETURN) {
                CommitInput();
                return 0;
            }
            break;
        case WM_CHAR:
            if (wParam == VK_RETURN) {
                return 0;
            }
            break;
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

// edit boxes: gray placeholder text while empty and not focused
LRESULT CALLBACK CueSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR refData) {
    switch (msg) {
        case WM_PAINT: {
            LRESULT r = DefSubclassProc(hwnd, msg, wParam, lParam);
            if (GetWindowTextLengthW(hwnd) == 0 && GetFocus() != hwnd) {
                HDC hdc = GetDC(hwnd);
                HFONT old = (HFONT)SelectObject(hdc, hFont);
                SetTextColor(hdc, COL_DIM);
                SetBkMode(hdc, TRANSPARENT);
                RECT rc;
                SendMessage(hwnd, EM_GETRECT, 0, (LPARAM)&rc);
                DrawTextW(hdc, (const wchar_t*)refData, -1, &rc, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_NOPREFIX);
                SelectObject(hdc, old);
                ReleaseDC(hwnd, hdc);
            }
            return r;
        }
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            InvalidateRect(hwnd, NULL, TRUE);
            break;
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

// list boxes: track hovered item for the tooltip
// ---------------------------------------------------------------------------
// list scrolling
// list boxes with variable item heights scroll badly on their own: they scroll until the last
// item is at the top and then jump back. so scrolling is done here, limited to the last
// position where the list is still filled, and the scrollbar is sized to match.
// ---------------------------------------------------------------------------

// largest top index at which the items below still fill the list
int MaxTopIndex(HWND hList) {
    int count = (int)SendMessage(hList, LB_GETCOUNT, 0, 0);
    if (count <= 0) return 0;

    RECT rc;
    GetClientRect(hList, &rc);
    int height = rc.bottom - rc.top;
    int sum = 0;
    for (int i = count - 1; i >= 0; i--) {
        sum += (int)SendMessage(hList, LB_GETITEMHEIGHT, i, 0);
        if (sum > height) return (i + 1 < count) ? i + 1 : count - 1;
    }
    return 0;
}

// number of items fully visible from the current top
int VisibleItemCount(HWND hList) {
    int count = (int)SendMessage(hList, LB_GETCOUNT, 0, 0);
    int top = (int)SendMessage(hList, LB_GETTOPINDEX, 0, 0);
    RECT rc;
    GetClientRect(hList, &rc);
    int height = rc.bottom - rc.top, sum = 0, n = 0;
    for (int i = top; i < count; i++) {
        sum += (int)SendMessage(hList, LB_GETITEMHEIGHT, i, 0);
        if (sum > height) break;
        n++;
    }
    return n > 0 ? n : 1;
}

// scrollbar: range = items, page = items that fit at the end -> thumb reaches the bottom at MaxTopIndex
void UpdateListScrollbar(HWND hList) {
    int count = (int)SendMessage(hList, LB_GETCOUNT, 0, 0);
    int maxTop = MaxTopIndex(hList);
    SCROLLINFO si = { sizeof(si) };
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS | SIF_DISABLENOSCROLL;
    si.nMin = 0;
    si.nMax = count > 0 ? count - 1 : 0;
    si.nPage = (UINT)(count > 0 ? count - maxTop : 1);
    si.nPos = (int)SendMessage(hList, LB_GETTOPINDEX, 0, 0);
    SetScrollInfo(hList, SB_VERT, &si, TRUE);
}

bool scrollingList = false;  // guard: LB_SETTOPINDEX goes through the subclass again

void ScrollListTo(HWND hList, int top) {
    int maxTop = MaxTopIndex(hList);
    if (top > maxTop) top = maxTop;
    if (top < 0) top = 0;
    scrollingList = true;
    if ((int)SendMessage(hList, LB_GETTOPINDEX, 0, 0) != top) SendMessage(hList, LB_SETTOPINDEX, top, 0);
    scrollingList = false;
    UpdateListScrollbar(hList);
}

// list boxes: own scrolling + track hovered item for the tooltip
LRESULT CALLBACK ListSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR) {
    switch (msg) {
        case WM_MOUSEWHEEL: {
            static int wheelRemainder = 0;
            UINT lines = 3;
            SystemParametersInfo(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
            wheelRemainder += GET_WHEEL_DELTA_WPARAM(wParam);
            int notches = wheelRemainder / WHEEL_DELTA;  // touchpads send small deltas
            wheelRemainder %= WHEEL_DELTA;
            if (notches != 0) {
                int step = (lines == WHEEL_PAGESCROLL) ? VisibleItemCount(hwnd) : (int)lines;
                int top = (int)SendMessage(hwnd, LB_GETTOPINDEX, 0, 0);
                ScrollListTo(hwnd, top - notches * step);
            }
            return 0;
        }

        case WM_VSCROLL: {
            int top = (int)SendMessage(hwnd, LB_GETTOPINDEX, 0, 0);
            switch (LOWORD(wParam)) {
                case SB_LINEUP:   top -= 1; break;
                case SB_LINEDOWN: top += 1; break;
                case SB_PAGEUP:   top -= VisibleItemCount(hwnd); break;
                case SB_PAGEDOWN: top += VisibleItemCount(hwnd); break;
                case SB_TOP:      top = 0; break;
                case SB_BOTTOM:   top = MaxTopIndex(hwnd); break;
                case SB_THUMBTRACK:
                case SB_THUMBPOSITION: {
                    SCROLLINFO si = { sizeof(si), SIF_TRACKPOS };
                    GetScrollInfo(hwnd, SB_VERT, &si);
                    top = si.nTrackPos;
                    break;
                }
                default: return 0;
            }
            ScrollListTo(hwnd, top);
            return 0;
        }

        case WM_MOUSEMOVE: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            DWORD res = (DWORD)SendMessage(hwnd, LB_ITEMFROMPOINT, 0, lParam);
            int idx = HIWORD(res) ? -1 : (int)LOWORD(res);
            if (idx >= 0) {
                RECT rcItem;
                if (SendMessage(hwnd, LB_GETITEMRECT, idx, (LPARAM)&rcItem) == LB_ERR || !PtInRect(&rcItem, pt)) idx = -1;
            }
            if (idx != hoverIndex || hwnd != hoverList) {
                hoverIndex = idx;
                hoverList = hwnd;
                SendMessage(hTooltip, TTM_POP, 0, 0);
            }
            break;
        }

        // the list box scrolls by itself here (selection, arrow keys, drag select) -> correct afterwards
        case WM_KEYDOWN:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_TIMER:
        case LB_SETCURSEL:
        case LB_SETTOPINDEX: {
            LRESULT r = DefSubclassProc(hwnd, msg, wParam, lParam);
            if (!scrollingList) ScrollListTo(hwnd, (int)SendMessage(hwnd, LB_GETTOPINDEX, 0, 0));
            return r;
        }
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

// ---------------------------------------------------------------------------
// actions
// ---------------------------------------------------------------------------

void RedrawControl(int id) {
    HWND h = GetDlgItem(hMainWnd, id);
    if (h) InvalidateRect(h, NULL, FALSE);
}

void SetNoteOpen(bool open) {
    if (noteOpen == open) return;
    noteOpen = open;
    LayoutControls(hMainWnd);
    RedrawControl(ID_BUTTON_NOTE);
}

void ClearInputs() {
    SetWindowTextW(hEditTodo, L"");
    SetWindowTextW(hEditNote, L"");
    SetNoteOpen(false);
}

// leave edit / rename mode without changes
void CancelMode() {
    if (inputMode == MODE_NONE) return;
    inputMode = MODE_NONE;
    editIndex = -1;
    ClearInputs();
    RedrawControl(ID_BUTTON_ADD);
    InvalidateRect(hListTodo, NULL, TRUE);
    UpdateLabels();
}

// add a task, or save the edited task / tab name
void CommitInput() {
    std::wstring text = Trim(GetEditText(hEditTodo));
    std::wstring note = Trim(StripCR(GetEditText(hEditNote)));

    if (inputMode == MODE_RENAME_TAB) {
        if (!text.empty()) tabs[curTab].name = text;
        CancelMode();
        SaveData();
        return;
    }

    if (inputMode == MODE_EDIT_TASK) {
        if (!text.empty() && editIndex >= 0 && editIndex < (int)TodoTasks().size()) {
            TodoTasks()[editIndex].text = text;
            TodoTasks()[editIndex].note = note;
        }
        CancelMode();
        SaveData();
        RefreshLists();
        return;
    }

    if (text.empty()) return;
    TodoTasks().insert(TodoTasks().begin(), Task{ text, note, NowString(), L"" });
    ClearInputs();
    SaveData();
    RefreshLists();
}

// start editing the selected task (it stays in the list until saved)
// double click on the task being edited again -> cancel
void StartEditTask() {
    int idx = GetSelectedTaskIndex(hListTodo);
    if (idx < 0) return;
    if (inputMode == MODE_EDIT_TASK && idx == editIndex) {
        CancelMode();
        return;
    }
    CancelMode();

    inputMode = MODE_EDIT_TASK;
    editIndex = idx;
    const Task& t = TodoTasks()[idx];
    SetWindowTextW(hEditTodo, t.text.c_str());
    SetWindowTextW(hEditNote, ToEditNewlines(t.note).c_str());
    SetNoteOpen(!t.note.empty());

    SetFocus(hEditTodo);
    SendMessage(hEditTodo, EM_SETSEL, t.text.size(), t.text.size());
    RedrawControl(ID_BUTTON_ADD);
    InvalidateRect(hListTodo, NULL, TRUE);
}

void StartRenameTab() {
    CancelMode();
    inputMode = MODE_RENAME_TAB;
    SetWindowTextW(hEditTodo, tabs[curTab].name.c_str());
    SetFocus(hEditTodo);
    SendMessage(hEditTodo, EM_SETSEL, 0, -1);
    RedrawControl(ID_BUTTON_ADD);
    UpdateLabels();
}

void RemoveTask() {
    int idx = GetSelectedTaskIndex(hListTodo);
    if (idx < 0) return;
    if (inputMode == MODE_EDIT_TASK) CancelMode();
    TodoTasks().erase(TodoTasks().begin() + idx);
    SaveData();
    RefreshLists();
}

// mark a task as done
void MarkTaskDone() {
    int idx = GetSelectedTaskIndex(hListTodo);
    if (idx < 0) return;
    if (inputMode == MODE_EDIT_TASK) CancelMode();

    Task t = TodoTasks()[idx];
    t.done = NowString();
    TodoTasks().erase(TodoTasks().begin() + idx);
    DoneTasks().insert(DoneTasks().begin(), t);
    SaveData();
    RefreshLists();
}

// move selected task up (-1) or down (+1)
void MoveTask(int dir) {
    int idx = GetSelectedTaskIndex(hListTodo);
    int target = idx + dir;
    if (idx < 0 || target < 0 || target >= (int)TodoTasks().size()) return;
    if (inputMode == MODE_EDIT_TASK) CancelMode();

    std::swap(TodoTasks()[idx], TodoTasks()[target]);
    SaveData();
    RefreshLists();
    SendMessage(hListTodo, LB_SETCURSEL, target, 0);
}

// put a done task back into the todo list
void RestoreTask() {
    int idx = GetSelectedTaskIndex(hListTodone);
    if (idx < 0) return;
    if (inputMode == MODE_EDIT_TASK) CancelMode();

    Task t = DoneTasks()[idx];
    t.done.clear();
    DoneTasks().erase(DoneTasks().begin() + idx);
    TodoTasks().insert(TodoTasks().begin(), t);
    SaveData();
    RefreshLists();
}

void DeleteDoneTask() {
    int idx = GetSelectedTaskIndex(hListTodone);
    if (idx < 0) return;
    DoneTasks().erase(DoneTasks().begin() + idx);
    SaveData();
    RefreshLists();
}

// toggle todone
void ToggleTodone(HWND hwnd) {
    showDone = !showDone;
    RedrawControl(ID_BUTTON_TODONE);
    LayoutControls(hwnd);
    SaveData();
}

// ---------------------------------------------------------------------------
// tabs
// ---------------------------------------------------------------------------

void RedrawTabButtons() {
    for (HWND h : hTabButtons) InvalidateRect(h, NULL, FALSE);
}

HWND CreateButton(HWND parent, int id);
void RemoveTooltip(HWND ctl);

void RebuildTabButtons(HWND hwnd) {
    for (HWND h : hTabButtons) {
        RemoveTooltip(h);
        DestroyWindow(h);
    }
    hTabButtons.clear();

    for (size_t i = 0; i < tabs.size(); i++) {
        hTabButtons.push_back(CreateButton(hwnd, ID_BUTTON_TAB + (int)i));
    }
    LayoutControls(hwnd);
}

// change selected tab
void SelectTab(int idx) {
    if (idx < 0 || idx >= (int)tabs.size()) return;
    CancelMode();
    curTab = idx;
    RedrawTabButtons();
    RefreshLists();
    ScrollListTo(hListTodo, 0);
    ScrollListTo(hListTodone, 0);
    SaveData();
}

COLORREF NextUnusedColor() {
    for (int k = 0; k < NUM_PALETTE; k++) {
        bool used = false;
        for (const Tab& t : tabs) used = used || (t.color == PALETTE[k].color);
        if (!used) return PALETTE[k].color;
    }
    return PALETTE[tabs.size() % NUM_PALETTE].color;
}

void HandleTabMenuCommand(HWND hwnd, int tabIdx, int cmd) {
    if (cmd >= IDM_COLOR_BASE && cmd < IDM_COLOR_BASE + NUM_PALETTE) {
        tabs[tabIdx].color = PALETTE[cmd - IDM_COLOR_BASE].color;
        RedrawTabButtons();
        InvalidateRect(hListTodo, NULL, TRUE);
        SaveData();
        return;
    }

    switch (cmd) {
        case IDM_COLOR_CUSTOM: {
            static COLORREF customColors[16] = {};
            CHOOSECOLORW cc = { sizeof(cc) };
            cc.hwndOwner = hwnd;
            cc.rgbResult = tabs[tabIdx].color;
            cc.lpCustColors = customColors;
            cc.Flags = CC_RGBINIT | CC_FULLOPEN;
            if (ChooseColorW(&cc)) {
                tabs[tabIdx].color = cc.rgbResult;
                RedrawTabButtons();
                SaveData();
            }
            break;
        }
        case IDM_TAB_RENAME:
            SelectTab(tabIdx);
            StartRenameTab();
            break;
        case IDM_TAB_LEFT:
        case IDM_TAB_RIGHT: {
            int other = tabIdx + (cmd == IDM_TAB_LEFT ? -1 : 1);
            if (other < 0 || other >= (int)tabs.size()) break;
            CancelMode();
            std::swap(tabs[tabIdx], tabs[other]);
            if (curTab == tabIdx) curTab = other;
            else if (curTab == other) curTab = tabIdx;
            RedrawTabButtons();
            SaveData();
            break;
        }
        case IDM_TAB_NEW: {
            if (tabs.size() >= MAX_TABS) break;
            Tab t;
            t.name = L"Tab " + std::to_wstring(tabs.size() + 1);
            t.color = NextUnusedColor();
            tabs.push_back(t);
            RebuildTabButtons(hwnd);
            SelectTab((int)tabs.size() - 1);
            StartRenameTab();
            break;
        }
        case IDM_TAB_DELETE: {
            if (tabs.size() <= 1) break;
            const Tab& t = tabs[tabIdx];
            std::wstring msg = L"Delete tab \"" + t.name + L"\" with " + std::to_wstring(t.todo.size()) + L" open and " +
                               std::to_wstring(t.done.size()) + L" done tasks?\n\nThis cannot be undone.";
            if (MessageBoxW(hwnd, msg.c_str(), L"Delete tab", MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES) break;

            CancelMode();
            tabs.erase(tabs.begin() + tabIdx);
            if (curTab > tabIdx || curTab >= (int)tabs.size()) curTab--;
            if (curTab < 0) curTab = 0;
            RebuildTabButtons(hwnd);
            RedrawTabButtons();
            RefreshLists();
            SaveData();
            break;
        }
    }
}

void ShowTabMenu(HWND hwnd, int tabIdx, POINT pt) {
    HMENU menu = CreatePopupMenu();
    HMENU colors = CreatePopupMenu();
    std::vector<HBITMAP> bitmaps;

    int bmpSize = GetSystemMetricsForDpi(SM_CYMENUCHECK, GetDPI(hwnd));
    for (int k = 0; k < NUM_PALETTE; k++) {
        UINT flags = MF_STRING | (tabs[tabIdx].color == PALETTE[k].color ? MF_CHECKED : 0);
        AppendMenuW(colors, flags, IDM_COLOR_BASE + k, PALETTE[k].name);
        HBITMAP bmp = CreateCircleBitmap(bmpSize, PALETTE[k].color);
        if (bmp) {
            MENUITEMINFOW mii = { sizeof(mii) };
            mii.fMask = MIIM_BITMAP;
            mii.hbmpItem = bmp;
            SetMenuItemInfoW(colors, IDM_COLOR_BASE + k, FALSE, &mii);
            bitmaps.push_back(bmp);
        }
    }
    AppendMenuW(colors, MF_SEPARATOR, 0, NULL);
    AppendMenuW(colors, MF_STRING, IDM_COLOR_CUSTOM, L"Custom...");

    int n = (int)tabs.size();
    AppendMenuW(menu, MF_STRING, IDM_TAB_RENAME, L"Rename");
    AppendMenuW(menu, MF_POPUP, (UINT_PTR)colors, L"Color");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING | (tabIdx == 0 ? MF_GRAYED : 0), IDM_TAB_LEFT, L"Move left");
    AppendMenuW(menu, MF_STRING | (tabIdx == n - 1 ? MF_GRAYED : 0), IDM_TAB_RIGHT, L"Move right");
    AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(menu, MF_STRING | (n >= MAX_TABS ? MF_GRAYED : 0), IDM_TAB_NEW, L"New tab");
    AppendMenuW(menu, MF_STRING | (n <= 1 ? MF_GRAYED : 0), IDM_TAB_DELETE, L"Delete tab...");

    int cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, 0, hwnd, NULL);
    DestroyMenu(menu);  // also destroys the submenu
    for (HBITMAP b : bitmaps) DeleteObject(b);

    if (cmd) HandleTabMenuCommand(hwnd, tabIdx, cmd);
}

// ---------------------------------------------------------------------------
// owner-drawn buttons
// ---------------------------------------------------------------------------

void DrawIconCentered(HDC hdc, const RECT& rc, int iconId) {
    auto it = hIcons.find(iconId);
    if (it == hIcons.end() || !it->second) return;
    int iconSize = S(ICON_SIZE);
    int x = rc.left + (rc.right - rc.left - iconSize) / 2;
    int y = rc.top + (rc.bottom - rc.top - iconSize) / 2;
    DrawIconEx(hdc, x, y, it->second, iconSize, iconSize, 0, NULL, DI_NORMAL);
}

void DrawButton(LPDRAWITEMSTRUCT dis) {
    HDC hdc = dis->hDC;
    RECT rc = dis->rcItem;
    int id = (int)dis->CtlID;
    bool pressed = (dis->itemState & ODS_SELECTED) != 0;
    int cx = (rc.left + rc.right) / 2;
    int cy = (rc.top + rc.bottom) / 2;
    int iconSize = S(ICON_SIZE);

    FillRect(hdc, &rc, pressed ? hBrushButtonPressed : hBrushButtonBackground);

    // tab circles
    if (id >= ID_BUTTON_TAB && id < ID_BUTTON_TAB + (int)tabs.size()) {
        int idx = id - ID_BUTTON_TAB;
        if (idx == curTab) FrameRect(hdc, &rc, hBrushButtonBackgroundOutline);
        DrawCircle(hdc, cx, cy, iconSize * 7 / 8, tabs[idx].color);
        return;
    }

    // active state outline
    if (id == ID_BUTTON_NOTE && noteOpen) FrameRect(hdc, &rc, hBrushButtonBackgroundOutline);

    switch (id) {
        case ID_BUTTON_ADD:     DrawIconCentered(hdc, rc, inputMode != MODE_NONE ? ID_ICON_DONE : ID_ICON_PLUS); break;
        case ID_BUTTON_REMOVE:
        case ID_BUTTON_DELETE:  DrawIconCentered(hdc, rc, ID_ICON_DELETE); break;
        case ID_BUTTON_DONE:    DrawIconCentered(hdc, rc, ID_ICON_DONE); break;
        case ID_BUTTON_UP:      DrawIconCentered(hdc, rc, ID_ICON_UP); break;
        case ID_BUTTON_DOWN:    DrawIconCentered(hdc, rc, ID_ICON_DOWN); break;
        case ID_BUTTON_TODONE:  DrawIconCentered(hdc, rc, showDone ? ID_ICON_UP : ID_ICON_DOWN); break;
        case ID_BUTTON_NOTE:    DrawIconCentered(hdc, rc, ID_ICON_NOTE); break;
        case ID_BUTTON_RESTORE: DrawIconCentered(hdc, rc, ID_ICON_RESTORE); break;
    }
}

// ---------------------------------------------------------------------------
// window procedure
// ---------------------------------------------------------------------------

// tooltip window (tools are added per control, text comes from FillTooltip)
void CreateTooltip(HWND hwnd) {
    hTooltip = CreateWindowEx(WS_EX_TOPMOST, TOOLTIPS_CLASS, NULL, WS_POPUP | TTS_NOPREFIX | TTS_ALWAYSTIP,
                              CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, hwnd, NULL, GetModuleHandle(NULL), NULL);
    SetWindowTheme(hTooltip, L"DarkMode_Explorer", NULL);
    SendMessage(hTooltip, TTM_SETMAXTIPWIDTH, 0, S(400));
}

void AddTooltip(HWND ctl) {
    TOOLINFOW ti = {};
    ti.cbSize = TTTOOLINFOW_V2_SIZE;
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd = hMainWnd;
    ti.uId = (UINT_PTR)ctl;
    ti.lpszText = LPSTR_TEXTCALLBACKW;
    SendMessage(hTooltip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
}

void RemoveTooltip(HWND ctl) {
    TOOLINFOW ti = {};
    ti.cbSize = TTTOOLINFOW_V2_SIZE;
    ti.hwnd = hMainWnd;
    ti.uId = (UINT_PTR)ctl;
    SendMessage(hTooltip, TTM_DELTOOLW, 0, (LPARAM)&ti);
}

HWND CreateButton(HWND parent, int id) {
    HWND h = CreateWindow(L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, parent, (HMENU)(INT_PTR)id, NULL, NULL);
    SetWindowSubclass(h, ButtonSubclassProc, 0, 0);
    AddTooltip(h);
    return h;
}

HWND CreateList(HWND parent, int id) {
    HWND h = CreateWindow(L"LISTBOX", NULL,
                          WS_CHILD | WS_VISIBLE | WS_BORDER | WS_VSCROLL | LBS_NOTIFY | LBS_DISABLENOSCROLL |
                          LBS_OWNERDRAWVARIABLE | LBS_NOINTEGRALHEIGHT,
                          0, 0, 0, 0, parent, (HMENU)(INT_PTR)id, NULL, NULL);
    SetWindowSubclass(h, ListSubclassProc, 0, 0);
    AddTooltip(h);
    return h;
}

// tooltip text of a button
std::wstring ButtonTooltip(int id) {
    if (id >= ID_BUTTON_TAB && id < ID_BUTTON_TAB + (int)tabs.size()) {
        return tabs[id - ID_BUTTON_TAB].name + L"\nRight-click for options";
    }
    switch (id) {
        case ID_BUTTON_TODONE:  return showDone ? L"Hide done tasks" : L"Show done tasks";
        case ID_BUTTON_UP:      return L"Move up";
        case ID_BUTTON_DOWN:    return L"Move down";
        case ID_BUTTON_REMOVE:  return L"Delete task";
        case ID_BUTTON_DONE:    return L"Mark as done";
        case ID_BUTTON_NOTE:    return noteOpen ? L"Hide note" : L"Add note";
        case ID_BUTTON_RESTORE: return L"Move back to todo";
        case ID_BUTTON_DELETE:  return L"Delete done task";
        case ID_EDIT_SEARCH:    return L"Search text, note, created or done date\n(e.g. \"24.11.\", \"11.2026\")";
        case ID_BUTTON_ADD:
            if (inputMode == MODE_EDIT_TASK) return L"Save changes";
            if (inputMode == MODE_RENAME_TAB) return L"Save tab name";
            return L"Add task";
    }
    return L"";
}

// tooltip text for the hovered list item / button
void FillTooltip(NMTTDISPINFOW* info) {
    tooltipText.clear();
    HWND ctl = (HWND)info->hdr.idFrom;

    if (ctl == hListTodo || ctl == hListTodone) {
        if (hoverIndex >= 0 && ctl == hoverList) {
            bool isDone = ctl == hListTodone;
            int dataIdx = (int)SendMessage(ctl, LB_GETITEMDATA, hoverIndex, 0);
            const Task* t = GetListTask(isDone ? ID_LIST_DONE : ID_LIST_TODO, dataIdx);
            if (t) {
                tooltipText = L"Created: " + LongDate(t->created);
                if (isDone) tooltipText += L"\nDone: " + LongDate(t->done);
                else tooltipText += L"\nDouble-click to edit";
            }
        }
    }
    else {
        tooltipText = ButtonTooltip(GetDlgCtrlID(ctl));
    }
    info->lpszText = tooltipText.empty() ? (LPWSTR)L"" : &tooltipText[0];
}

bool IsButtonId(int id) {
    switch (id) {
        case ID_BUTTON_ADD: case ID_BUTTON_REMOVE: case ID_BUTTON_DONE: case ID_BUTTON_TODONE: case ID_BUTTON_UP:
        case ID_BUTTON_DOWN: case ID_BUTTON_NOTE: case ID_BUTTON_RESTORE: case ID_BUTTON_DELETE:
            return true;
    }
    return id >= ID_BUTTON_TAB && id < ID_BUTTON_TAB + (int)tabs.size();
}

void OnCommand(HWND hwnd, int id, int code) {
    // double click on a task -> edit it (again -> cancel)
    if (id == ID_LIST_TODO && code == LBN_DBLCLK) {
        StartEditTask();
        return;
    }

    if (id == ID_EDIT_SEARCH && code == EN_CHANGE) {
        RefreshLists();
        ScrollListTo(hListTodone, 0);
        return;
    }

    // buttons only from here on. check the ID: other controls' notification codes overlap
    // with BN_* (e.g. LBN_KILLFOCUS == BN_DOUBLECLICKED == 5)
    if (!IsButtonId(id)) return;
    if (code != BN_CLICKED && code != BN_DOUBLECLICKED) return;  // owner-draw buttons send a fast 2nd click as double click

    switch (id) {
        case ID_BUTTON_ADD:     CommitInput(); break;
        case ID_BUTTON_UP:      MoveTask(-1); break;
        case ID_BUTTON_DOWN:    MoveTask(1); break;
        case ID_BUTTON_DONE:    MarkTaskDone(); break;
        case ID_BUTTON_RESTORE: RestoreTask(); break;
        case ID_BUTTON_TODONE:  ToggleTodone(hwnd); break;

        case ID_BUTTON_NOTE:
            SetNoteOpen(!noteOpen);
            if (noteOpen) {
                SetFocus(hEditNote);
                return;
            }
            break;

        case ID_BUTTON_REMOVE:  RemoveTask(); break;
        case ID_BUTTON_DELETE:  DeleteDoneTask(); break;

        default:
            if (id >= ID_BUTTON_TAB && id < ID_BUTTON_TAB + (int)tabs.size()) {
                SelectTab(id - ID_BUTTON_TAB);
            }
            break;
    }

    // don't leave focus on a button
    SetFocus(hEditTodo);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        // create elements on window
        case WM_CREATE: {
            hMainWnd = hwnd;
            InitFont(hwnd);
            CreateTooltip(hwnd);  // before the controls, they register themselves

            hLabelTodo = CreateWindow(L"STATIC", L"", WS_CHILD | WS_VISIBLE | SS_ENDELLIPSIS | SS_NOPREFIX, 0, 0, 0, 0, hwnd,
                                      (HMENU)ID_LABEL_TODO, NULL, NULL);
            hButtonTodone = CreateButton(hwnd, ID_BUTTON_TODONE);

            hListTodo = CreateList(hwnd, ID_LIST_TODO);
            hButtonUp = CreateButton(hwnd, ID_BUTTON_UP);
            hButtonDown = CreateButton(hwnd, ID_BUTTON_DOWN);
            hButtonRemove = CreateButton(hwnd, ID_BUTTON_REMOVE);
            hButtonDone = CreateButton(hwnd, ID_BUTTON_DONE);

            hEditTodo = CreateWindow(L"EDIT", NULL, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd,
                                     (HMENU)ID_EDIT_TODO, NULL, NULL);
            SetWindowSubclass(hEditTodo, EditSubclassProc, 0, 0);
            SetWindowSubclass(hEditTodo, CueSubclassProc, 1, (DWORD_PTR)L"new task...");
            hButtonNote = CreateButton(hwnd, ID_BUTTON_NOTE);
            hButtonAdd = CreateButton(hwnd, ID_BUTTON_ADD);

            hEditNote = CreateWindow(L"EDIT", NULL, WS_CHILD | WS_BORDER | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, 0, 0, 0, 0, hwnd,
                                     (HMENU)ID_EDIT_NOTE, NULL, NULL);
            SetWindowSubclass(hEditNote, CueSubclassProc, 1, (DWORD_PTR)L"note (optional)...");

            hLabelTodone = CreateWindow(L"STATIC", L"", WS_CHILD | SS_ENDELLIPSIS | SS_NOPREFIX, 0, 0, 0, 0, hwnd,
                                        (HMENU)ID_LABEL_TODONE, NULL, NULL);
            hEditSearch = CreateWindow(L"EDIT", NULL, WS_CHILD | WS_BORDER | ES_AUTOHSCROLL, 0, 0, 0, 0, hwnd,
                                       (HMENU)ID_EDIT_SEARCH, NULL, NULL);
            SetWindowSubclass(hEditSearch, CueSubclassProc, 1, (DWORD_PTR)L"search...");
            AddTooltip(hEditSearch);
            hListTodone = CreateList(hwnd, ID_LIST_DONE);
            hButtonRestore = CreateButton(hwnd, ID_BUTTON_RESTORE);
            hButtonDelete = CreateButton(hwnd, ID_BUTTON_DELETE);

            RebuildTabButtons(hwnd);  // also does the layout

            // set colors
            SetTitleBarColor(hwnd);
            ApplyDarkThemeToChildren(hwnd);

            RefreshLists();
            break;
        }

        case WM_COMMAND:
            OnCommand(hwnd, (int)LOWORD(wParam), (int)HIWORD(wParam));
            break;

        // right click on a tab circle (or the header) -> tab menu
        case WM_CONTEXTMENU: {
            POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
            if (pt.x == -1 && pt.y == -1) break;  // keyboard menu key -> ignore
            HWND src = (HWND)wParam;
            for (size_t i = 0; i < hTabButtons.size(); i++) {
                if (src == hTabButtons[i]) {
                    ShowTabMenu(hwnd, (int)i, pt);
                    return 0;
                }
            }
            if (src == hwnd) {
                POINT client = pt;
                ScreenToClient(hwnd, &client);
                if (client.y < S(BUTTON_SIZE)) ShowTabMenu(hwnd, curTab, pt);
            }
            break;
        }

        case WM_NOTIFY: {
            LPNMHDR hdr = (LPNMHDR)lParam;
            if (hdr->hwndFrom == hTooltip && hdr->code == TTN_GETDISPINFOW) {
                FillTooltip((NMTTDISPINFOW*)lParam);
            }
            break;
        }

        // on showing -> focus input
        case WM_SIZE:
            if (wParam == SIZE_RESTORED) {
                SetFocus(hEditTodo);
                SendMessage(hEditTodo, EM_SETSEL, 0, -1);
            }
            break;
        case WM_ACTIVATE:
            if (LOWORD(wParam) != WA_INACTIVE) {
                SetFocus(hEditTodo);
            }
            break;

        // quit
        case WM_DESTROY:
            // destroy all objects
            for (HBRUSH b : { hBrushBackground, hBrushButtonBackground, hBrushButtonPressed, hBrushButtonBackgroundOutline,
                              hBrushSelected, hBrushSeparator }) {
                DeleteObject(b);
            }

            DeleteObject(hFont);
            DeleteObject(hFontSmall);

            for (auto it = hIcons.begin(); it != hIcons.end(); ) {
                DestroyIcon(it->second);
                it = hIcons.erase(it);
            }

            PostQuitMessage(0);
            break;

        case WM_MEASUREITEM: {
            LPMEASUREITEMSTRUCT mis = (LPMEASUREITEMSTRUCT)lParam;
            if (mis->CtlType == ODT_LISTBOX) {
                MeasureTaskItem(mis);
                return TRUE;
            }
            break;
        }

        // drawing
        case WM_DRAWITEM: {
            LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
            if (dis->CtlType == ODT_LISTBOX) DrawTaskItem(dis);
            else if (dis->CtlType == ODT_BUTTON) DrawButton(dis);
            return TRUE;
        }

        // DPI change
        case WM_DPICHANGED: {
            RECT* const prcNewWindow = (RECT*)lParam;
            SetWindowPos(hwnd, NULL,
                         prcNewWindow->left,
                         prcNewWindow->top,
                         prcNewWindow->right - prcNewWindow->left,
                         prcNewWindow->bottom - prcNewWindow->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            InitFont(hwnd);
            ApplyDarkThemeToChildren(hwnd);
            LayoutControls(hwnd);
            RefreshLists();  // re-measure items
            SendMessage(hTooltip, TTM_SETMAXTIPWIDTH, 0, S(400));
            InvalidateRect(hwnd, NULL, TRUE);
            break;
        }

        // colors
        case WM_CTLCOLOREDIT: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, COL_TEXT);
            SetBkColor(hdc, COL_BACKGROUND);
            return (LRESULT)hBrushBackground;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
        case WM_CTLCOLORLISTBOX: {
            HDC hdc = (HDC)wParam;
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, COL_TEXT);
            return (LRESULT)hBrushBackground;
        }

        // received moving to different desktop
        case WM_COPYDATA: {
            PCOPYDATASTRUCT pcds = (PCOPYDATASTRUCT)lParam;
            if (pcds->dwData == 1 && pcds->cbData == sizeof(GUID)) {
                GUID desktopId;
                memcpy(&desktopId, pcds->lpData, sizeof(GUID));

                SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)new GUID(desktopId));

                // post custom message to move the window asynchronously
                PostMessage(hwnd, WM_APP + 1, 0, 0);
                return TRUE;
            }
            break;
        }

        // actually move to different desktop
        case WM_APP + 1: {
            GUID* desktopIdPtr = (GUID*)GetWindowLongPtr(hwnd, GWLP_USERDATA);
            if (desktopIdPtr) {
                IVirtualDesktopManager* pVDM = nullptr;
                if (SUCCEEDED(CoCreateInstance(CLSID_VirtualDesktopManager, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&pVDM)))) {
                    pVDM->MoveWindowToDesktop(hwnd, *desktopIdPtr);
                    pVDM->Release();
                }
                delete desktopIdPtr;
                SetWindowLongPtr(hwnd, GWLP_USERDATA, 0);

                SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                ShowWindow(hwnd, SW_RESTORE);
                SetForegroundWindow(hwnd);
            }
            break;
        }

        default:
            return DefWindowProc(hwnd, msg, wParam, lParam);
    }
    return 0;
}

// load icon
void loadHIcon(HINSTANCE hInst, int id) {
    hIcons[id] = LoadIcon(hInst, MAKEINTRESOURCE(id));
}

// check if application is already running and set it to current desktop
bool CheckAppRunningAndMove() {
    hMutex = CreateMutex(NULL, TRUE, L"TODOAppInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        // another instance exists -> bring it to current desktop
        HWND hwndMain = FindWindow(L"TODO", NULL);
        if (hwndMain) {

            // create short-lived window to get current desktop
            HWND hwndTemp = CreateWindowEx(0, L"STATIC", L"", WS_POPUP | WS_VISIBLE, -100000, -100000, 1, 1, NULL, NULL, GetModuleHandle(NULL), NULL);

            IVirtualDesktopManager* pVDM = nullptr;
            if (SUCCEEDED(CoCreateInstance(CLSID_VirtualDesktopManager, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&pVDM)))) {
                GUID currentDesktop = {};
                pVDM->GetWindowDesktopId(hwndTemp, &currentDesktop);

                // Send the desktop ID to the running instance
                COPYDATASTRUCT cds{};
                cds.dwData = 1;
                cds.cbData = sizeof(GUID);
                cds.lpData = &currentDesktop;

                SendMessage(hwndMain, WM_COPYDATA, (WPARAM)NULL, (LPARAM)&cds);
                pVDM->Release();
            }

            DestroyWindow(hwndTemp);
        }

        CloseHandle(hMutex);
        CoUninitialize();

        return true;
    }
    return false;
}

// WinMain - entry point
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrevInst, LPSTR args, int nCmdShow) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    // check if is already opened
    if (CheckAppRunningAndMove()) {
        return 0;
    }

    // load tasks (or migrate the old .txt files)
    if (!LoadOrMigrate()) {
        CloseHandle(hMutex);
        CoUninitialize();
        return 1;
    }

    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_WIN95_CLASSES };
    InitCommonControlsEx(&icc);

    Gdiplus::GdiplusStartupInput gdiplusInput;
    Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusInput, NULL);

    EnableDarkMenus();

    // load all icons
    loadHIcon(hInst, ID_ICON_APP);
    loadHIcon(hInst, ID_ICON_PLUS);
    loadHIcon(hInst, ID_ICON_DONE);
    loadHIcon(hInst, ID_ICON_DELETE);
    loadHIcon(hInst, ID_ICON_DOWN);
    loadHIcon(hInst, ID_ICON_UP);
    loadHIcon(hInst, ID_ICON_RESTORE);
    loadHIcon(hInst, ID_ICON_NOTE);

    WNDCLASS wc = {};
    wc.hbrBackground = hBrushBackground; // dark background
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hInstance = hInst;
    wc.lpszClassName = L"TODO";
    wc.lpfnWndProc = WndProc;
    wc.hIcon = hIcons[ID_ICON_APP];

    // open app
    if (!RegisterClass(&wc)) return -1;

    // work area = primary screen minus taskbar (wherever it is docked)
    RECT rcWork;
    if (!SystemParametersInfo(SPI_GETWORKAREA, 0, &rcWork, 0)) {
        rcWork = { 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
    }

    HWND hwnd = CreateWindowEx(WS_EX_TOPMOST, L"TODO", L"TODO", WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE,
                               rcWork.right - ScaleByDPI(NULL, 390), rcWork.top + ScaleByDPI(NULL, 10), ScaleByDPI(NULL, 380), ScaleByDPI(NULL, 510),
                               NULL, NULL, hInst, (LPVOID)hInst);

    SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)hIcons[ID_ICON_APP]);
    SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)hIcons[ID_ICON_APP]);

    MSG msg = {};
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    Gdiplus::GdiplusShutdown(gdiplusToken);
    CloseHandle(hMutex);
    CoUninitialize();
    return 0;
}
