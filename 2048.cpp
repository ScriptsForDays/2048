#include "2048.h"

#include <dwmapi.h>

#include <string>
#include <vector>

namespace
{
    constexpr wchar_t WindowClassName[] = L"2048WindowClass";
    constexpr wchar_t AppIconResourceName[] = L"APP_ICON";
    constexpr int BoardSizePixels = 512;
    constexpr int TileGap = 12;

    constexpr COLORREF Background = RGB(24, 25, 28);
    constexpr COLORREF Panel = RGB(40, 42, 47);
    constexpr COLORREF BoardBackground = RGB(54, 56, 61);
    constexpr COLORREF Accent = RGB(242, 157, 65);
    constexpr COLORREF PrimaryText = RGB(245, 242, 235);
    constexpr COLORREF MutedText = RGB(170, 173, 180);

    using DwmSetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);

    // DwmSetWindowAttribute is loaded at runtime so no non-Windows DLL needs to ship with the game.
    void EnableDarkTitleBar(HWND hwnd)
    {
        HMODULE dwmapi = LoadLibraryW(L"dwmapi.dll");
        if (dwmapi == nullptr)
            return;

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wcast-function-type"
#endif
        auto setWindowAttribute = reinterpret_cast<DwmSetWindowAttributeFn>(
            GetProcAddress(dwmapi, "DwmSetWindowAttribute"));
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

        if (setWindowAttribute != nullptr)
        {
            BOOL darkMode = TRUE;
            setWindowAttribute(hwnd, 20, &darkMode, sizeof(darkMode));
            setWindowAttribute(hwnd, 19, &darkMode, sizeof(darkMode));
        }
        FreeLibrary(dwmapi);
    }

    HFONT MakeFont(int height, int weight, const wchar_t* face)
    {
        return CreateFontW(height, 0, 0, 0, weight, FALSE, FALSE, FALSE,
            DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_SWISS, face);
    }

    void FillRoundedRect(HDC hdc, const RECT& rect, COLORREF color, int radius)
    {
        HBRUSH brush = CreateSolidBrush(color);
        HPEN pen = CreatePen(PS_SOLID, 1, color);
        HGDIOBJ oldBrush = SelectObject(hdc, brush);
        HGDIOBJ oldPen = SelectObject(hdc, pen);
        RoundRect(hdc, rect.left, rect.top, rect.right, rect.bottom, radius, radius);
        SelectObject(hdc, oldBrush);
        SelectObject(hdc, oldPen);
        DeleteObject(brush);
        DeleteObject(pen);
    }

    void DrawCenteredText(HDC hdc, const RECT& rect, const wchar_t* text, COLORREF color)
    {
        SetTextColor(hdc, color);
        DrawTextW(hdc, text, -1, const_cast<RECT*>(&rect), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    RECT PlayButtonRect(const RECT& client)
    {
        const int center = (client.right - client.left) / 2;
        return { center - 132, 335, center + 132, 393 };
    }

    RECT RestartButtonRect(const RECT& client)
    {
        const int center = (client.right - client.left) / 2;
        return { center - 132, 400, center + 132, 458 };
    }

    RECT BackButtonRect(const RECT& client)
    {
        const int center = (client.right - client.left) / 2;
        return { center - 110, 555, center + 110, 605 };
    }

    RECT BackToGameButtonRect(const RECT& client)
    {
        const int center = (client.right - client.left) / 2;
        return { center - 110, 495, center + 110, 545 };
    }

    RECT ControlsButtonRect(const RECT& client)
    {
        return { client.right - 66, 22, client.right - 22, 66 };
    }

    void DrawControlsButton(HDC hdc, const RECT& rect)
    {
        FillRoundedRect(hdc, rect, Panel, 14);

        // Render the small icon at four times its displayed size, then downsample it.
        // GDI's normal one-pixel strokes look jagged at this scale.
        constexpr int scale = 4;
        constexpr int iconSize = 28;
        const int scaledSize = iconSize * scale;
        const int iconLeft = rect.left + (rect.right - rect.left - iconSize) / 2;
        const int iconTop = rect.top + (rect.bottom - rect.top - iconSize) / 2;

        HDC iconDc = CreateCompatibleDC(hdc);
        HBITMAP bitmap = CreateCompatibleBitmap(hdc, scaledSize, scaledSize);
        HGDIOBJ oldBitmap = SelectObject(iconDc, bitmap);
        HBRUSH backgroundBrush = CreateSolidBrush(Panel);
        RECT iconRect = { 0, 0, scaledSize, scaledSize };
        FillRect(iconDc, &iconRect, backgroundBrush);
        DeleteObject(backgroundBrush);

        HPEN linePen = CreatePen(PS_SOLID, 6, PrimaryText);
        HGDIOBJ oldPen = SelectObject(iconDc, linePen);
        HBRUSH knobBrush = CreateSolidBrush(Accent);
        HGDIOBJ oldBrush = SelectObject(iconDc, knobBrush);

        constexpr int knobPositions[] = { 19, 10, 22 };
        for (int index = 0; index < 3; ++index)
        {
            const int y = (7 + index * 7) * scale;
            MoveToEx(iconDc, 3 * scale, y, nullptr);
            LineTo(iconDc, 25 * scale, y);

            const int knobX = knobPositions[index] * scale;
            const int radius = 4 * scale;
            Ellipse(iconDc, knobX - radius, y - radius, knobX + radius, y + radius);
        }

        SelectObject(iconDc, oldPen);
        SelectObject(iconDc, oldBrush);
        DeleteObject(linePen);
        DeleteObject(knobBrush);

        const int oldStretchMode = SetStretchBltMode(hdc, HALFTONE);
        SetBrushOrgEx(hdc, 0, 0, nullptr);
        StretchBlt(hdc, iconLeft, iconTop, iconSize, iconSize,
            iconDc, 0, 0, scaledSize, scaledSize, SRCCOPY);
        SetStretchBltMode(hdc, oldStretchMode);

        SelectObject(iconDc, oldBitmap);
        DeleteObject(bitmap);
        DeleteDC(iconDc);
    }

    COLORREF TileColor(int value)
    {
        switch (value)
        {
        case 0: return RGB(72, 74, 80);
        case 2: return RGB(238, 228, 218);
        case 4: return RGB(237, 224, 200);
        case 8: return RGB(242, 177, 121);
        case 16: return RGB(245, 149, 99);
        case 32: return RGB(246, 124, 95);
        case 64: return RGB(246, 94, 59);
        case 128: return RGB(237, 207, 114);
        case 256: return RGB(237, 204, 97);
        case 512: return RGB(237, 200, 80);
        case 1024: return RGB(237, 197, 63);
        default: return RGB(237, 194, 46);
        }
    }

    COLORREF TileTextColor(int value)
    {
        return value <= 4 ? RGB(80, 70, 60) : RGB(255, 251, 246);
    }
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    // Windows calls this free function first. Store the Window instance on creation,
    // then forward every later message to the matching C++ object.
    Window* window = nullptr;
    if (uMsg == WM_NCCREATE)
    {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        window = static_cast<Window*>(create->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(window));
        window->m_hWnd = hwnd;
    }
    else
    {
        window = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    return window != nullptr ? window->HandleMessage(uMsg, wParam, lParam)
                             : DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

Window::Window()
    : m_hInstance(GetModuleHandleW(nullptr))
{
    // Register one Unicode window class and pass this object through CreateWindowExW.
    WNDCLASSW wndClass = {};
    wndClass.lpfnWndProc = WindowProc;
    wndClass.hInstance = m_hInstance;
    // Windows selects the closest anti-aliased image from the embedded multi-size ICO.
    m_largeIcon = static_cast<HICON>(LoadImageW(m_hInstance, AppIconResourceName,
        IMAGE_ICON, 64, 64, LR_DEFAULTCOLOR));
    m_smallIcon = static_cast<HICON>(LoadImageW(m_hInstance, AppIconResourceName,
        IMAGE_ICON, 32, 32, LR_DEFAULTCOLOR));
    wndClass.hIcon = m_largeIcon;
    wndClass.hCursor = LoadCursorW(nullptr, IDC_HAND);
    m_backgroundBrush = CreateSolidBrush(Background);
    wndClass.hbrBackground = m_backgroundBrush;
    wndClass.lpszClassName = WindowClassName;
    RegisterClassW(&wndClass);

    const DWORD style = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rect = { 0, 0, 640, 660 };
    AdjustWindowRect(&rect, style, FALSE);

    m_hWnd = CreateWindowExW(0, WindowClassName, L"2048 Game", style,
        250, 100, rect.right - rect.left, rect.bottom - rect.top,
        nullptr, nullptr, m_hInstance, this);

    if (m_hWnd != nullptr)
    {
        SendMessageW(m_hWnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(m_largeIcon));
        SendMessageW(m_hWnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(m_smallIcon));
        EnableDarkTitleBar(m_hWnd);
        ShowWindow(m_hWnd, SW_SHOW);
        UpdateWindow(m_hWnd);
    }
}

Window::~Window()
{
    if (m_largeIcon != nullptr)
        DestroyIcon(m_largeIcon);
    if (m_smallIcon != nullptr)
        DestroyIcon(m_smallIcon);
    if (m_backgroundBrush != nullptr)
        DeleteObject(m_backgroundBrush);
    UnregisterClassW(WindowClassName, m_hInstance);
}

bool Window::ProcessMessages()
{
    // PeekMessage keeps the game loop responsive while no input is waiting.
    MSG msg = {};
    while (PeekMessageW(&msg, nullptr, 0u, 0u, PM_REMOVE))
    {
        if (msg.message == WM_QUIT)
            return false;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return true;
}

LRESULT Window::HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    switch (uMsg)
    {
    case WM_CLOSE:
        DestroyWindow(m_hWnd);
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;

    case WM_ERASEBKGND:
        // Paint() fills the complete off-screen frame, so Windows does not need a separate erase.
        return 1;

    case WM_KEYDOWN:
        // R is intentionally available from every screen, including the game-over page.
        if (wParam == 'R')
        {
            StartNewGame();
            InvalidateRect(m_hWnd, nullptr, FALSE);
            return 0;
        }
        if (m_screen == Screen::Start && (wParam == VK_RETURN || wParam == VK_SPACE))
        {
            StartNewGame();
            InvalidateRect(m_hWnd, nullptr, FALSE);
            return 0;
        }
        if (m_screen == Screen::Controls && wParam == VK_ESCAPE)
        {
            m_screen = m_controlsOpenedFromGame ? Screen::Playing : Screen::Start;
            InvalidateRect(m_hWnd, nullptr, FALSE);
            return 0;
        }
        if (m_screen != Screen::Playing)
            return 0;
        {
            bool moved = false;
            switch (wParam)
            {
            case VK_LEFT:  moved = Move(-1, 0); break;
            case VK_RIGHT: moved = Move(1, 0); break;
            case VK_UP:    moved = Move(0, -1); break;
            case VK_DOWN:  moved = Move(0, 1); break;
            default: return 0;
            }
            if (moved)
            {
                AddRandomTile();
                m_gameOver = !HasAvailableMoves();
                if (m_gameOver)
                    m_screen = Screen::GameOver;
                InvalidateRect(m_hWnd, nullptr, FALSE);
            }
        }
        return 0;

    case WM_LBUTTONUP:
    {
        // Buttons are custom-drawn, so their click regions are tested manually.
        const POINT point = {
            static_cast<int>(static_cast<short>(LOWORD(lParam))),
            static_cast<int>(static_cast<short>(HIWORD(lParam)))
        };
        RECT client = {};
        GetClientRect(m_hWnd, &client);
        const RECT controlsButton = ControlsButtonRect(client);
        const RECT playButton = PlayButtonRect(client);
        const RECT backButton = BackButtonRect(client);
        const RECT backToGameButton = BackToGameButtonRect(client);
        const RECT restartButton = RestartButtonRect(client);

        if (PtInRect(&controlsButton, point))
        {
            m_controlsOpenedFromGame = m_screen == Screen::Playing;
            m_screen = Screen::Controls;
        }
        else if (m_screen == Screen::Start && PtInRect(&playButton, point))
        {
            StartNewGame();
        }
        else if (m_screen == Screen::Controls && PtInRect(&backButton, point))
        {
            m_screen = Screen::Start;
        }
        else if (m_screen == Screen::Controls && m_controlsOpenedFromGame && PtInRect(&backToGameButton, point))
        {
            m_screen = Screen::Playing;
        }
        else if (m_screen == Screen::GameOver && PtInRect(&restartButton, point))
        {
            StartNewGame();
        }
        InvalidateRect(m_hWnd, nullptr, FALSE);
        return 0;
    }

    case WM_PAINT:
    {
        PAINTSTRUCT paint = {};
        HDC hdc = BeginPaint(m_hWnd, &paint);
        Paint(hdc);
        EndPaint(m_hWnd, &paint);
        return 0;
    }
    }

    return DefWindowProcW(m_hWnd, uMsg, wParam, lParam);
}

void Window::StartNewGame()
{
    // A standard 2048 game begins with exactly two randomly placed tiles.
    for (auto& row : m_board)
        row.fill(0);
    m_score = 0;
    m_won = false;
    m_gameOver = false;
    m_screen = Screen::Playing;
    AddRandomTile();
    AddRandomTile();
}

void Window::AddRandomTile()
{
    // 90% of new tiles are 2s; the remaining 10% are 4s.
    std::vector<std::pair<int, int>> emptyCells;
    for (int row = 0; row < BoardSize; ++row)
        for (int column = 0; column < BoardSize; ++column)
            if (m_board[row][column] == 0)
                emptyCells.emplace_back(row, column);

    if (emptyCells.empty())
        return;

    std::uniform_int_distribution<size_t> cellDistribution(0, emptyCells.size() - 1);
    std::bernoulli_distribution valueDistribution(0.1);
    const auto [row, column] = emptyCells[cellDistribution(m_randomEngine)];
    m_board[row][column] = valueDistribution(m_randomEngine) ? 4 : 2;
}

bool Window::Move(int horizontal, int vertical)
{
    // Read each row/column from the destination edge, remove empty spaces,
    // merge adjacent equals once, then write the compacted line back.
    bool changed = false;
    for (int line = 0; line < BoardSize; ++line)
    {
        std::vector<int> values;
        for (int step = 0; step < BoardSize; ++step)
        {
            const int row = horizontal != 0 ? line : (vertical > 0 ? BoardSize - 1 - step : step);
            const int column = horizontal != 0 ? (horizontal > 0 ? BoardSize - 1 - step : step) : line;
            if (m_board[row][column] != 0)
                values.push_back(m_board[row][column]);
        }

        std::vector<int> merged;
        for (size_t index = 0; index < values.size(); ++index)
        {
            if (index + 1 < values.size() && values[index] == values[index + 1])
            {
                const int newValue = values[index] * 2;
                merged.push_back(newValue);
                m_score += newValue;
                m_won = m_won || newValue == 2048;
                ++index;
            }
            else
            {
                merged.push_back(values[index]);
            }
        }

        for (int step = 0; step < BoardSize; ++step)
        {
            const int row = horizontal != 0 ? line : (vertical > 0 ? BoardSize - 1 - step : step);
            const int column = horizontal != 0 ? (horizontal > 0 ? BoardSize - 1 - step : step) : line;
            const int newValue = step < static_cast<int>(merged.size()) ? merged[step] : 0;
            changed = changed || m_board[row][column] != newValue;
            m_board[row][column] = newValue;
        }
    }
    return changed;
}

bool Window::HasAvailableMoves() const
{
    // A move remains possible when an empty cell exists or adjacent tiles match.
    for (int row = 0; row < BoardSize; ++row)
    {
        for (int column = 0; column < BoardSize; ++column)
        {
            const int value = m_board[row][column];
            if (value == 0 || (row + 1 < BoardSize && value == m_board[row + 1][column]) ||
                (column + 1 < BoardSize && value == m_board[row][column + 1]))
                return true;
        }
    }
    return false;
}

void Window::Paint(HDC hdc) const
{
    // Double buffering prevents visible partial redraws and button-click flicker.
    RECT client = {};
    GetClientRect(m_hWnd, &client);
    const int width = client.right - client.left;
    const int height = client.bottom - client.top;

    if (width <= 0 || height <= 0)
        return;

    HDC backBuffer = CreateCompatibleDC(hdc);
    HBITMAP backBufferBitmap = CreateCompatibleBitmap(hdc, width, height);
    if (backBuffer == nullptr || backBufferBitmap == nullptr)
    {
        if (backBufferBitmap != nullptr)
            DeleteObject(backBufferBitmap);
        if (backBuffer != nullptr)
            DeleteDC(backBuffer);
        PaintContent(hdc);
        return;
    }

    HGDIOBJ oldBitmap = SelectObject(backBuffer, backBufferBitmap);
    PaintContent(backBuffer);
    BitBlt(hdc, 0, 0, width, height, backBuffer, 0, 0, SRCCOPY);

    SelectObject(backBuffer, oldBitmap);
    DeleteObject(backBufferBitmap);
    DeleteDC(backBuffer);
}

void Window::PaintContent(HDC hdc) const
{
    // Compose exactly one of the application's screens into the supplied drawing surface.
    RECT client = {};
    GetClientRect(m_hWnd, &client);
    FillRect(hdc, &client, m_backgroundBrush);
    SetBkMode(hdc, TRANSPARENT);

    switch (m_screen)
    {
    case Screen::Start:    PaintStartScreen(hdc, client); break;
    case Screen::Playing:  PaintGameScreen(hdc, client); break;
    case Screen::Controls: PaintControlsScreen(hdc, client); break;
    case Screen::GameOver: PaintGameOverScreen(hdc, client); break;
    }
}

void Window::PaintStartScreen(HDC hdc, const RECT& client) const
{
    HFONT titleFont = MakeFont(76, FW_BOLD, L"Georgia");
    HFONT bodyFont = MakeFont(20, FW_SEMIBOLD, L"Segoe UI");
    HFONT buttonFont = MakeFont(22, FW_BOLD, L"Segoe UI");
    RECT titleRect = { 0, 125, client.right, 215 };
    SelectObject(hdc, titleFont);
    DrawCenteredText(hdc, titleRect, L"2048", PrimaryText);

    RECT subtitleRect = { 0, 225, client.right, 260 };
    SelectObject(hdc, bodyFont);
    DrawCenteredText(hdc, subtitleRect, L"Slide. Combine. Find your biggest tile.", MutedText);

    const RECT playButton = PlayButtonRect(client);
    FillRoundedRect(hdc, playButton, Accent, 18);
    SelectObject(hdc, buttonFont);
    DrawCenteredText(hdc, playButton, L"PLAY GAME", RGB(35, 29, 23));

    RECT hintRect = { 0, 415, client.right, 445 };
    SelectObject(hdc, bodyFont);
    DrawCenteredText(hdc, hintRect, L"Press Enter to play", MutedText);
    DrawControlsButton(hdc, ControlsButtonRect(client));

    DeleteObject(titleFont);
    DeleteObject(bodyFont);
    DeleteObject(buttonFont);
}

void Window::PaintGameScreen(HDC hdc, const RECT& client) const
{
    // The board is sized to occupy the play view rather than sitting in a small panel.
    const int boardLeft = (client.right - BoardSizePixels) / 2;
    const int boardTop = 110;
    const int tileSize = (BoardSizePixels - TileGap * (BoardSize + 1)) / BoardSize;
    const RECT boardRect = { boardLeft, boardTop, boardLeft + BoardSizePixels, boardTop + BoardSizePixels };

    HFONT titleFont = MakeFont(43, FW_BOLD, L"Georgia");
    HFONT infoFont = MakeFont(17, FW_SEMIBOLD, L"Segoe UI");
    HFONT tileFont = MakeFont(32, FW_BOLD, L"Segoe UI");
    SelectObject(hdc, titleFont);
    SetTextColor(hdc, PrimaryText);
    TextOutW(hdc, boardLeft, 26, L"2048", 4);

    SelectObject(hdc, infoFont);
    const std::wstring score = L"SCORE  " + std::to_wstring(m_score);
    SetTextColor(hdc, Accent);
    TextOutW(hdc, boardLeft + 150, 43, score.c_str(), static_cast<int>(score.size()));
    DrawControlsButton(hdc, ControlsButtonRect(client));

    FillRoundedRect(hdc, boardRect, BoardBackground, 18);
    for (int row = 0; row < BoardSize; ++row)
    {
        for (int column = 0; column < BoardSize; ++column)
        {
            const int value = m_board[row][column];
            const int left = boardLeft + TileGap + column * (tileSize + TileGap);
            const int top = boardTop + TileGap + row * (tileSize + TileGap);
            const RECT tileRect = { left, top, left + tileSize, top + tileSize };
            FillRoundedRect(hdc, tileRect, TileColor(value), 10);
            if (value != 0)
            {
                SelectObject(hdc, tileFont);
                const std::wstring text = std::to_wstring(value);
                DrawCenteredText(hdc, tileRect, text.c_str(), TileTextColor(value));
            }
        }
    }

    DeleteObject(titleFont);
    DeleteObject(infoFont);
    DeleteObject(tileFont);
}

void Window::PaintControlsScreen(HDC hdc, const RECT& client) const
{
    // The return options depend on whether the user opened this page during a live game.
    HFONT titleFont = MakeFont(48, FW_BOLD, L"Georgia");
    HFONT bodyFont = MakeFont(21, FW_SEMIBOLD, L"Segoe UI");
    HFONT keyFont = MakeFont(25, FW_BOLD, L"Segoe UI Symbol");
    HFONT buttonFont = MakeFont(19, FW_BOLD, L"Segoe UI");

    RECT title = { 0, 92, client.right, 155 };
    SelectObject(hdc, titleFont);
    DrawCenteredText(hdc, title, L"CONTROLS", PrimaryText);

    const RECT card = { 106, 190, client.right - 106, 470 };
    FillRoundedRect(hdc, card, Panel, 22);
    SelectObject(hdc, keyFont);
    RECT arrows = { card.left, 220, card.right, 280 };
    DrawCenteredText(hdc, arrows, L"ARROW KEYS", Accent);

    SelectObject(hdc, bodyFont);
    RECT moveText = { card.left + 25, 300, card.right - 25, 340 };
    DrawCenteredText(hdc, moveText, L"Use the arrow keys to slide every tile.", PrimaryText);
    RECT mergeText = { card.left + 25, 350, card.right - 25, 390 };
    DrawCenteredText(hdc, mergeText, L"Equal tiles merge once per move.", MutedText);
    RECT restartText = { card.left + 25, 400, card.right - 25, 440 };
    DrawCenteredText(hdc, restartText, L"Press R at any time to restart the game.", Accent);

    const RECT backButton = BackButtonRect(client);
    SelectObject(hdc, buttonFont);
    if (m_controlsOpenedFromGame)
    {
        const RECT backToGameButton = BackToGameButtonRect(client);
        FillRoundedRect(hdc, backToGameButton, Accent, 16);
        DrawCenteredText(hdc, backToGameButton, L"BACK TO GAME", RGB(35, 29, 23));

        FillRoundedRect(hdc, backButton, RGB(74, 77, 84), 16);
        DrawCenteredText(hdc, backButton, L"BACK TO MENU", PrimaryText);
    }
    else
    {
        FillRoundedRect(hdc, backButton, Accent, 16);
        DrawCenteredText(hdc, backButton, L"BACK TO MENU", RGB(35, 29, 23));
    }

    DeleteObject(titleFont);
    DeleteObject(bodyFont);
    DeleteObject(keyFont);
    DeleteObject(buttonFont);
}

void Window::PaintGameOverScreen(HDC hdc, const RECT& client) const
{
    // This is a separate screen so the restart instruction is impossible to miss.
    HFONT titleFont = MakeFont(55, FW_BOLD, L"Georgia");
    HFONT scoreFont = MakeFont(23, FW_SEMIBOLD, L"Segoe UI");
    HFONT buttonFont = MakeFont(21, FW_BOLD, L"Segoe UI");
    HFONT hintFont = MakeFont(18, FW_SEMIBOLD, L"Segoe UI");

    RECT panel = { 76, 150, client.right - 76, 505 };
    FillRoundedRect(hdc, panel, Panel, 26);
    RECT title = { panel.left, 195, panel.right, 270 };
    SelectObject(hdc, titleFont);
    DrawCenteredText(hdc, title, L"GAME OVER", PrimaryText);

    const std::wstring score = L"FINAL SCORE  " + std::to_wstring(m_score);
    RECT scoreRect = { panel.left, 290, panel.right, 330 };
    SelectObject(hdc, scoreFont);
    DrawCenteredText(hdc, scoreRect, score.c_str(), Accent);

    const RECT restartButton = RestartButtonRect(client);
    FillRoundedRect(hdc, restartButton, Accent, 18);
    SelectObject(hdc, buttonFont);
    DrawCenteredText(hdc, restartButton, L"PLAY AGAIN", RGB(35, 29, 23));

    RECT hint = { panel.left, 475, panel.right, 505 };
    SelectObject(hdc, hintFont);
    DrawCenteredText(hdc, hint, L"Press R to restart instantly", MutedText);
    DrawControlsButton(hdc, ControlsButtonRect(client));

    DeleteObject(titleFont);
    DeleteObject(scoreFont);
    DeleteObject(buttonFont);
    DeleteObject(hintFont);
}

// This project intentionally keeps the entry point beside the Window implementation.
// No separate Program.cpp file is needed for a single-window application.
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    Window window;
    while (window.ProcessMessages())
    {
        Sleep(10);
    }
    return 0;
}
