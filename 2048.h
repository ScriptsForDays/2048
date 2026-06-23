#pragma once

#ifndef UNICODE
#define UNICODE
#endif

#ifndef _UNICODE
#define _UNICODE
#endif

#include <Windows.h>

#include <array>
#include <random>

LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

class Window
{
public:
    // Creates the native window. The game begins on the start screen.
    Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    ~Window();

    // Runs all queued Windows events. Returns false once the user closes the window.
    bool ProcessMessages();

private:
    static constexpr int BoardSize = 4;

    // The application has distinct menu, gameplay, help, and game-over views.
    enum class Screen
    {
        Start,
        Playing,
        Controls,
        GameOver
    };

    // Handles keyboard, mouse, and paint messages after WindowProc finds this instance.
    LRESULT HandleMessage(UINT uMsg, WPARAM wParam, LPARAM lParam);
    void StartNewGame();
    // Slides one direction, then merges each matching pair exactly once.
    bool Move(int horizontal, int vertical);
    void AddRandomTile();
    bool HasAvailableMoves() const;
    void Paint(HDC hdc) const;
    void PaintContent(HDC hdc) const;
    void PaintStartScreen(HDC hdc, const RECT& client) const;
    void PaintGameScreen(HDC hdc, const RECT& client) const;
    void PaintControlsScreen(HDC hdc, const RECT& client) const;
    void PaintGameOverScreen(HDC hdc, const RECT& client) const;

    HINSTANCE m_hInstance;
    HWND m_hWnd = nullptr;
    // Separate sizes keep the title-bar and taskbar icons sharp at their native scale.
    HICON m_largeIcon = nullptr;
    HICON m_smallIcon = nullptr;
    HBRUSH m_backgroundBrush = nullptr;
    // 0 represents an empty cell; every other value is the tile's displayed number.
    std::array<std::array<int, BoardSize>, BoardSize> m_board{};
    std::mt19937 m_randomEngine{std::random_device{}()};
    int m_score = 0;
    bool m_won = false;
    bool m_gameOver = false;
    // Lets the Controls page return to the same board instead of discarding a live game.
    bool m_controlsOpenedFromGame = false;
    Screen m_screen = Screen::Start;

    friend LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
};
