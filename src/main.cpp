// include windows scheisse
#include <windows.h>
#include <dwmapi.h>
#include <commctrl.h>
#pragma comment(lib, "Dwmapi.lib")
#pragma comment(lib, "comctl32.lib")
#include "resource.h"

#include <uxtheme.h>
#pragma comment(lib, "UxTheme.lib")

#include <ctime>
#include <string>
#include <unordered_map>
#include <algorithm>
#include <cwctype>
#include <fstream>
#include <shlobj.h>

#include <shobjidl_core.h>  // for IVirtualDesktopManager
// (atlbase.h removed: CComPtr was unused and ATL is not installed)


// define IDs
#define ID_LIST_TODO            101
#define ID_BUTTON_EDIT_TODO     102
#define ID_BUTTON_ADD           103
#define ID_BUTTON_REMOVE        104
#define ID_BUTTON_DONE          105
#define ID_LIST_DONE            106
#define ID_LABEL_TODO           107
#define ID_LABEL_TODONE         108
#define ID_BUTTON_EDIT          109
#define ID_BUTTON_TODONE        110

#define ID_BUTTON_CIRCLE        120  // needs multiple IDs (-> until ID_BUTTON_CIRCLE + NUM_CIRCLE_BUTTONS)
#define NUM_CIRCLE_BUTTONS      5

// handles
HWND hListTodo, hListTodone, hEditTodo, hButtonAdd, hButtonRemove, hButtonEdit, hButtonDone, hLabelTodo, hLabelTodone, hButtonTodone;
HWND hButtonCircle[NUM_CIRCLE_BUTTONS];

HBRUSH hBrushBackground = CreateSolidBrush(RGB(30, 30, 30));
HBRUSH hBrushButtonBackground = CreateSolidBrush(RGB(50, 50, 50));
HBRUSH hBrushButtonBackgroundOutline = CreateSolidBrush(RGB(100, 100, 100));

HFONT hFont = NULL;

HANDLE hMutex;

std::unordered_map<int, HICON> hIcons;

// HICON hIconApp = NULL;
// HICON hIconPlus = NULL;
// HICON hIconDone = NULL;
// HICON hIconDelete = NULL;
// HICON hIconEdit = NULL;
// HICON hIconDown = NULL;
// HICON hIconUp = NULL;

// HICON hIconCircles[NUM_CIRCLE_BUTTONS] = {};
int circleSelect = NUM_CIRCLE_BUTTONS - 1;

// files
std::wstring fTodo = L"todo";
std::wstring fTodone = L"todone";
std::wstring fExtension = L".txt";

// define sizes
const int ICON_SIZE = 16;
const int FONT_SIZE = 18;
const int MARGIN = 10;
const int LABEL_X_OFFSET = 10;
const int MAX_WIDTH = 360;
const int LABEL_HEIGHT = 20;
const int EDIT_HEIGHT = 25;
const int BUTTON_SIZE = 25;
const int LIST_HEIGHT = 200;

// todone state
bool sTodone = FALSE;

// trim function
std::wstring Trim(const std::wstring& str) {
    size_t start = 0;
    size_t end = str.size();

    while (start < end && iswspace(str[start])) start++;
    while (end > start && iswspace(str[end - 1])) end--;

    return str.substr(start, end - start);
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

// get filename with circle
std::wstring GetFileName(const std::wstring& basename) {
    return basename + L"_" + std::to_wstring(circleSelect) + fExtension;
}

// save list to file
void SaveListToFile(const std::wstring& filename, HWND hListBox) {
    // get app data folder
    std::wstring folder = GetAppDataFolder();
    if (folder.empty()) return;

    std::wstring fullPath = folder + L"\\" + filename;

    std::wofstream outFile(fullPath, std::ios::out | std::ios::trunc);
    if (!outFile.is_open()) return;

    // save list
    int count = SendMessage(hListBox, LB_GETCOUNT, 0, 0);
    for (int i = 0; i < count; i++) {
        wchar_t buffer[256];
        SendMessage(hListBox, LB_GETTEXT, i, (LPARAM)buffer);
        outFile << buffer << L"\n";
    }

    outFile.close();
}

// load ListBox from file
void LoadListFromFile(const std::wstring& filename, HWND hListBox) {
    // clear existing items in list
    SendMessage(hListBox, LB_RESETCONTENT, 0, 0);

    // get app data folder
    std::wstring folder = GetAppDataFolder();
    if (folder.empty()) return;

    std::wstring fullPath = folder + L"\\" + filename;

    std::wifstream inFile(fullPath);
    if (!inFile.is_open()) return;

    // write list
    std::wstring line;
    while (std::getline(inFile, line)) {
        if (!line.empty()) {
            SendMessage(hListBox, LB_ADDSTRING, 0, (LPARAM)line.c_str());
        }
    }

    inFile.close();
}

// get text from edit field
std::wstring GetEditText(HWND hEdit) {
    int len = GetWindowTextLengthW(hEdit);
    std::wstring text(len, L'\0');
    GetWindowTextW(hEdit, &text[0], len + 1);
    return Trim(text);
}

// get text from list item
std::wstring GetListItemText(HWND hListBox, int index) {
    int len = (int)SendMessage(hListBox, LB_GETTEXTLEN, index, 0);
    if (len == LB_ERR || len <= 0) return L"";

    std::wstring text(len, L'\0');
    SendMessage(hListBox, LB_GETTEXT, index, (LPARAM)&text[0]);
    return Trim(text);
}

// add a task
void AddTask(HWND hwnd) {
    std::wstring task = GetEditText(hEditTodo);

    if (!task.empty()) {
        SendMessage(hListTodo, LB_INSERTSTRING, 0, (LPARAM)task.c_str());
        SaveListToFile(GetFileName(fTodo), hListTodo);
    }
    SetWindowText(hEditTodo, L"");
}

// remove a task
void RemoveTask() {
    int index = SendMessage(hListTodo, LB_GETCURSEL, 0, 0);
    if (index != LB_ERR) {
        SendMessage(hListTodo, LB_DELETESTRING, index, 0);
        SaveListToFile(GetFileName(fTodo), hListTodo);
    }
}

// mark a task as done
void MarkTaskDone() {
    int index = SendMessage(hListTodo, LB_GETCURSEL, 0, 0);
    if (index != LB_ERR) {
        std::wstring task = GetListItemText(hListTodo, index);

        std::time_t t = std::time(nullptr);
        std::tm localTime;
        localtime_s(&localTime, &t);

        wchar_t dateStr[16];
        swprintf(dateStr, 16, L"%02d.%02d.%02d", localTime.tm_mday, localTime.tm_mon + 1, localTime.tm_year % 100);

        std::wstring doneTask = L"[" + std::wstring(dateStr) + L"] " + task;

        SendMessage(hListTodo, LB_DELETESTRING, index, 0);
        SendMessage(hListTodone, LB_INSERTSTRING, 0, (LPARAM)doneTask.c_str());

        SaveListToFile(GetFileName(fTodo), hListTodo);
        SaveListToFile(GetFileName(fTodone), hListTodone);
    }
}

// edit a task
void EditTask() {
    int index = SendMessage(hListTodo, LB_GETCURSEL, 0, 0);
    if (index != LB_ERR) {
        std::wstring task = GetListItemText(hListTodo, index);
        SendMessage(hListTodo, LB_DELETESTRING, index, 0);

        SetWindowText(hEditTodo, task.c_str());
        SetFocus(hEditTodo);

        SaveListToFile(GetFileName(fTodo), hListTodo);
    }
}

// initialize font
void InitFont(HWND hwnd) {
    NONCLIENTMETRICS ncm = { sizeof(NONCLIENTMETRICS) };
    SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);

    int lfHeight = ScaleByDPI(hwnd, FONT_SIZE);
    ncm.lfMessageFont.lfHeight = -lfHeight;

    if (hFont) DeleteObject(hFont);
    hFont = CreateFontIndirect(&ncm.lfMessageFont);
}

// apply the default system font
void SetFont(HWND hwnd) {
    if (hFont) {
        SendMessage(hwnd, WM_SETFONT, (WPARAM)hFont, TRUE);
    }
}

// apply color of title bar
void SetTitleBarColor(HWND hwnd) {
    DWORD color = RGB(30, 30, 30); // dark title bar color
    DwmSetWindowAttribute(hwnd, DWMWA_CAPTION_COLOR, &color, sizeof(color));

    DWORD textColor = RGB(255, 255, 255); // white title bar text
    DwmSetWindowAttribute(hwnd, DWMWA_TEXT_COLOR, &textColor, sizeof(textColor));
}

// apply dark color theme to all elements
void ApplyDarkThemeToChildren(HWND hwndParent) {
    HWND child = GetWindow(hwndParent, GW_CHILD);
    while (child) {
        SetFont(child);
        SetWindowTheme(child, L"DarkMode_Explorer", NULL);
        child = GetWindow(child, GW_HWNDNEXT);
    }
}

// edit Box
LRESULT CALLBACK EditSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, UINT_PTR, DWORD_PTR) {
    switch (msg) {
        case WM_KEYDOWN:
            if (wParam == VK_RETURN) {
                AddTask(GetParent(hwnd));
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

// get outline of list box with desired with and height
RECT GetAdjustedWindowRect(HWND hwnd, int clientWidth, int clientHeight) {
    RECT rc = { 0, 0, clientWidth, clientHeight };
    DWORD style = GetWindowLong(hwnd, GWL_STYLE);
    DWORD exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
    AdjustWindowRectEx(&rc, style, FALSE, exStyle);
    return rc;
}

// rescale layout controls
void RescaleLayoutControls(HWND hwnd, bool fullRedraw) {
    // get DPI scaled versions of scales
    int margin = ScaleByDPI(hwnd, MARGIN);
    int labelXoffset = ScaleByDPI(hwnd, LABEL_X_OFFSET);
    int maxWidth = ScaleByDPI(hwnd, MAX_WIDTH);
    int labelHeight = ScaleByDPI(hwnd, LABEL_HEIGHT);
    int editHeight = ScaleByDPI(hwnd, EDIT_HEIGHT);
    int buttonSize = ScaleByDPI(hwnd, BUTTON_SIZE);
    int listHeight = ScaleByDPI(hwnd, LIST_HEIGHT);

    int yOffset = 0;

    if (fullRedraw) {
        InitFont(hwnd);
    }

    // buton todone
    int xButtonOffset = maxWidth - margin - buttonSize;
    if (fullRedraw) {
        MoveWindow(hButtonTodone, xButtonOffset, yOffset, buttonSize, buttonSize, TRUE);
        SendMessage(hButtonTodone, WM_SETFONT, (WPARAM)hFont, TRUE);
    }
    xButtonOffset -= 2 * margin + buttonSize;

    // buttons circle
    for (int i = 0; i < NUM_CIRCLE_BUTTONS; i++) {
        if (fullRedraw) {
            MoveWindow(hButtonCircle[i], xButtonOffset, yOffset, buttonSize, buttonSize, TRUE);
            SendMessage(hButtonCircle[i], WM_SETFONT, (WPARAM)hFont, TRUE);
        }
        xButtonOffset -= margin + buttonSize;
    }

    // label todo
    if (fullRedraw) {
        MoveWindow(hLabelTodo, margin + labelXoffset, yOffset, maxWidth - xButtonOffset, labelHeight, TRUE);
        SendMessage(hLabelTodo, WM_SETFONT, (WPARAM)hFont, TRUE);
    }
    yOffset += labelHeight + margin;

    // list box todo
    if (fullRedraw) {
        SendMessage(hListTodo, WM_SETFONT, (WPARAM)hFont, TRUE);
    }
    RECT rcTodo = GetAdjustedWindowRect(hListTodo, maxWidth - (buttonSize + 3 * margin), listHeight);
    if (fullRedraw) {
        MoveWindow(hListTodo, margin, yOffset, rcTodo.right - rcTodo.left, rcTodo.bottom - rcTodo.top, TRUE);
    }

    int yOffsetListCenterButton = yOffset + ((rcTodo.bottom - rcTodo.top) - 2 * margin) / 2 - buttonSize / 2;
    // button remove
    if (fullRedraw) {
        MoveWindow(hButtonRemove, maxWidth - margin - buttonSize, yOffsetListCenterButton - (margin + buttonSize), buttonSize, buttonSize, TRUE);
        SendMessage(hButtonRemove, WM_SETFONT, (WPARAM)hFont, TRUE);
    }

    // button edit
    if (fullRedraw) {
        MoveWindow(hButtonEdit, maxWidth - margin - buttonSize, yOffsetListCenterButton, buttonSize, buttonSize, TRUE);
        SendMessage(hButtonEdit, WM_SETFONT, (WPARAM)hFont, TRUE);
    }

    // button done
    if (fullRedraw) {
        MoveWindow(hButtonDone, maxWidth - margin - buttonSize, yOffsetListCenterButton + (margin + buttonSize), buttonSize, buttonSize, TRUE);
        SendMessage(hButtonDone, WM_SETFONT, (WPARAM)hFont, TRUE);
    }
    yOffset += (rcTodo.bottom - rcTodo.top) + margin;

    // edit todo
    if (fullRedraw) {
        MoveWindow(hEditTodo, margin, yOffset, maxWidth - (buttonSize + 3 * margin), editHeight, TRUE);
        SendMessage(hEditTodo, WM_SETFONT, (WPARAM)hFont, TRUE);
    }

    // button add
    if (fullRedraw) {
        MoveWindow(hButtonAdd, maxWidth - margin - buttonSize, yOffset, buttonSize, buttonSize, TRUE);
        SendMessage(hButtonAdd, WM_SETFONT, (WPARAM)hFont, TRUE);
    }
    yOffset += editHeight;


    if (sTodone) {
        // label todone
        MoveWindow(hLabelTodone, margin + labelXoffset, yOffset, maxWidth - (margin + labelXoffset), labelHeight, TRUE);
        SendMessage(hLabelTodone, WM_SETFONT, (WPARAM)hFont, TRUE);

        yOffset += labelHeight + margin;

        // list box todone
        SendMessage(hListTodone, WM_SETFONT, (WPARAM)hFont, TRUE);
        RECT rcTodone = GetAdjustedWindowRect(hListTodo, maxWidth - 2 * margin, listHeight);
        MoveWindow(hListTodone, margin, yOffset, rcTodone.right - rcTodone.left, rcTodone.bottom - rcTodone.top, TRUE);

        yOffset += (rcTodone.bottom - rcTodone.top) + margin;
    } else {
        // hide widgets
        MoveWindow(hLabelTodone, 100000, 100000, 0, 0, TRUE);
        MoveWindow(hListTodone, 100000, 100000, 0, 0, TRUE);

        yOffset += margin;
    }

    RECT rcWindow = { 0, 0, maxWidth, yOffset };
    AdjustWindowRectEx(&rcWindow, WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE, WS_EX_TOPMOST);
    SetWindowPos(hwnd, NULL, 0, 0, rcWindow.right - rcWindow.left, rcWindow.bottom - rcWindow.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

// togle todoen
void ToggleTodone(HWND hwnd) {
    sTodone = !sTodone;
    InvalidateRect(hButtonTodone, NULL, TRUE);
    RescaleLayoutControls(hwnd, FALSE);
}

// change selected circle
void SelectedCircle(int circleIdx) {
    InvalidateRect(hButtonCircle[circleSelect], NULL, TRUE);
    InvalidateRect(hButtonCircle[circleIdx], NULL, TRUE);

    circleSelect = circleIdx;

    // load contents of files
    LoadListFromFile(GetFileName(fTodo), hListTodo);
    LoadListFromFile(GetFileName(fTodone), hListTodone);
}

// window procedure
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        // create elements on window
        case WM_CREATE: {
            InitFont(hwnd);

            // label todo
            hLabelTodo = CreateWindow(L"STATIC", L"TODO Tasks:", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd,
                                      (HMENU)ID_LABEL_TODO, NULL, NULL);
            // buttons circle 
            for (int i = 0; i < NUM_CIRCLE_BUTTONS; i++) {
                hButtonCircle[i] = CreateWindow(L"BUTTON", L"Circle", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd,
                                                (HMENU)(ID_BUTTON_CIRCLE + i), NULL, NULL);
            }

            // buton todone
            hButtonTodone = CreateWindow(L"BUTTON", L"Todone", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd,
                                         (HMENU)ID_BUTTON_TODONE, NULL, NULL);
            // list box todo
            hListTodo = CreateWindow(L"LISTBOX", NULL, WS_CHILD | WS_VISIBLE | WS_BORDER | LBS_NOTIFY | WS_VSCROLL | LBS_DISABLENOSCROLL, 0, 0, 0, 0, hwnd,
                                     (HMENU)ID_LIST_TODO, NULL, NULL);
            // button remove
            hButtonRemove = CreateWindow(L"BUTTON", L"Remove", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd,
                                         (HMENU)ID_BUTTON_REMOVE, NULL, NULL);
            // button edit
            hButtonEdit = CreateWindow(L"BUTTON", L"Edit", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd,
                                       (HMENU)ID_BUTTON_EDIT, NULL, NULL);
            // button done
            hButtonDone = CreateWindow(L"BUTTON", L"Done", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd,
                                       (HMENU)ID_BUTTON_DONE, NULL, NULL);
            // edit todo
            hEditTodo = CreateWindow(L"EDIT", NULL, WS_CHILD | WS_VISIBLE | WS_BORDER, 0, 0, 0, 0, hwnd,
                                     (HMENU)ID_BUTTON_EDIT_TODO, NULL, NULL);
            SetWindowSubclass(hEditTodo, EditSubclassProc, 0, 0);
            // button add
            hButtonAdd = CreateWindow(L"BUTTON", L"Add", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, 0, 0, 0, 0, hwnd,
                                      (HMENU)ID_BUTTON_ADD, NULL, NULL);
            // label todone
            hLabelTodone = CreateWindow(L"STATIC", L"TODONE Tasks:", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, hwnd,
                                        (HMENU)ID_LABEL_TODONE, NULL, NULL);
            // list box todone
            hListTodone = CreateWindow(L"LISTBOX", NULL, WS_CHILD | WS_VISIBLE | WS_BORDER | LBS_NOTIFY | WS_VSCROLL | LBS_DISABLENOSCROLL | LBS_NOSEL, 0, 0, 0, 0, hwnd,
                                       (HMENU)ID_LIST_DONE, NULL, NULL);

            // rescale
            RescaleLayoutControls(hwnd, TRUE);

            // set colors
            SetTitleBarColor(hwnd);
            ApplyDarkThemeToChildren(hwnd);

            // load contents of files
            LoadListFromFile(GetFileName(fTodo), hListTodo);
            LoadListFromFile(GetFileName(fTodone), hListTodone);

            break;
        }

        // commands
        case WM_COMMAND: {
            int selectedId = (int)LOWORD(wParam);

            switch (selectedId) {
                case ID_BUTTON_ADD: AddTask(hwnd); break;
                case ID_BUTTON_REMOVE: RemoveTask(); break;
                case ID_BUTTON_DONE: MarkTaskDone(); break;
                case ID_BUTTON_EDIT: EditTask(); break;
                case ID_BUTTON_TODONE: ToggleTodone(hwnd); break;
            }

            if (selectedId >= ID_BUTTON_CIRCLE && selectedId < ID_BUTTON_CIRCLE + NUM_CIRCLE_BUTTONS) {
                SelectedCircle(selectedId - ID_BUTTON_CIRCLE);
                UpdateWindow(hwnd);
                SetFocus(hEditTodo);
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
            if (wParam != WA_INACTIVE) {
                SetFocus(hEditTodo);
            }
            break;

        // quit
        case WM_DESTROY:
            // destroy all objects
            DeleteObject(hBrushBackground);
            DeleteObject(hBrushButtonBackground);
            DeleteObject(hBrushButtonBackgroundOutline);

            DeleteObject(hFont);

            for (auto it = hIcons.begin(); it != hIcons.end(); ) {
                DestroyIcon(it->second);
                it = hIcons.erase(it);
            }

            PostQuitMessage(0);
            break;

        // drawing
        case WM_DRAWITEM: {
            LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lParam;
            HDC hdc = dis->hDC;
            RECT rc = dis->rcItem;

            if (dis->CtlID == ID_BUTTON_ADD ||
                dis->CtlID == ID_BUTTON_REMOVE ||
                dis->CtlID == ID_BUTTON_DONE ||
                dis->CtlID == ID_BUTTON_EDIT || 
                dis->CtlID == ID_BUTTON_TODONE ||
                (dis->CtlID >= ID_BUTTON_CIRCLE && dis->CtlID < ID_BUTTON_CIRCLE + NUM_CIRCLE_BUTTONS)
                )
            {
                FillRect(hdc, &rc, hBrushButtonBackground); // background
                int iconSize = ScaleByDPI(hwnd, ICON_SIZE);

                int x = rc.left + (rc.right - rc.left - iconSize) / 2;
                int y = rc.top + (rc.bottom - rc.top - iconSize) / 2;

                if (dis->CtlID == ID_BUTTON_ADD && hIcons.find(ID_ICON_PLUS) != hIcons.end()) {
                    DrawIconEx(hdc, x, y, hIcons[ID_ICON_PLUS], iconSize, iconSize, 0, NULL, DI_NORMAL);
                } else if (dis->CtlID == ID_BUTTON_REMOVE && hIcons.find(ID_ICON_DELETE) != hIcons.end()) {
                    DrawIconEx(hdc, x, y, hIcons[ID_ICON_DELETE], iconSize, iconSize, 0, NULL, DI_NORMAL);
                } else if (dis->CtlID == ID_BUTTON_DONE && hIcons.find(ID_ICON_DONE) != hIcons.end()) {
                    DrawIconEx(hdc, x, y, hIcons[ID_ICON_DONE], iconSize, iconSize, 0, NULL, DI_NORMAL);
                } else if (dis->CtlID == ID_BUTTON_EDIT && hIcons.find(ID_ICON_EDIT) != hIcons.end()) {
                    DrawIconEx(hdc, x, y, hIcons[ID_ICON_EDIT], iconSize, iconSize, 0, NULL, DI_NORMAL);
                } else if (dis->CtlID == ID_BUTTON_TODONE && hIcons.find(ID_ICON_DOWN) != hIcons.end() && hIcons.find(ID_ICON_UP) != hIcons.end()) {
                    if (sTodone) {
                        DrawIconEx(hdc, x, y, hIcons[ID_ICON_UP], iconSize, iconSize, 0, NULL, DI_NORMAL);
                    } else {
                        DrawIconEx(hdc, x, y, hIcons[ID_ICON_DOWN], iconSize, iconSize, 0, NULL, DI_NORMAL);
                    }
                } else if (dis->CtlID >= ID_BUTTON_CIRCLE && dis->CtlID < ID_BUTTON_CIRCLE + NUM_CIRCLE_BUTTONS &&
                           hIcons.find(ID_ICON_CIRCLE + (int)dis->CtlID - ID_BUTTON_CIRCLE) != hIcons.end()) {
                    int circleIdx = (int)dis->CtlID - ID_BUTTON_CIRCLE;
                    HICON hIconCircle = hIcons[ID_ICON_CIRCLE + circleIdx];
                    if (circleIdx == circleSelect) {
                        FrameRect(hdc, &rc, hBrushButtonBackgroundOutline);
                    }
                    if (hIconCircle) {
                        DrawIconEx(hdc, x, y, hIconCircle, iconSize, iconSize, 0, NULL, DI_NORMAL);
                    }
                } else {
                    SetTextColor(hdc, RGB(255, 255, 255)); // white text
                    SetBkMode(hdc, TRANSPARENT);
                    wchar_t text[256];
                    GetWindowText(dis->hwndItem, text, 256);
                    DrawText(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                }
            }

            return TRUE;
        }

        // DPI change
        case WM_DPICHANGED:
        {
            RECT* const prcNewWindow = (RECT*)lParam;
            SetWindowPos(hwnd, NULL,
                         prcNewWindow->left,
                         prcNewWindow->top,
                         prcNewWindow->right - prcNewWindow->left,
                         prcNewWindow->bottom - prcNewWindow->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            RescaleLayoutControls(hwnd, TRUE);
        }
        break;

        // colors
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC hdcStatic = (HDC)wParam;
            SetBkMode(hdcStatic, TRANSPARENT);
            SetTextColor(hdcStatic, RGB(255, 255, 255));
            return (LRESULT)hBrushBackground; // uses system background color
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

    // load all icons
    loadHIcon(hInst, ID_ICON_APP);
    loadHIcon(hInst, ID_ICON_PLUS);
    loadHIcon(hInst, ID_ICON_DONE);
    loadHIcon(hInst, ID_ICON_DELETE);
    loadHIcon(hInst, ID_ICON_EDIT);
    loadHIcon(hInst, ID_ICON_DOWN);
    loadHIcon(hInst, ID_ICON_UP);

    for (int i = 0; i < NUM_CIRCLE_BUTTONS; i++) {
        loadHIcon(hInst, ID_ICON_CIRCLE + i);
    }

    WNDCLASS wc = {};
    wc.hbrBackground = (HBRUSH)CreateSolidBrush(RGB(30, 30, 30)); // dark background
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

    CloseHandle(hMutex);
    CoUninitialize();
    return 0;
}
