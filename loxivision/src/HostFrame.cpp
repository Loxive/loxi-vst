// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#include "HostFrame.h"

#if defined(_WIN32)
 #define NOMINMAX
 #define WIN32_LEAN_AND_MEAN
 #include <windows.h>

namespace hostframe
{
bool strip(void* nativeHandle, State& s)
{
    auto child = (HWND) nativeHandle;
    if (child == nullptr || ! IsWindow(child)) return false;

    HWND top = GetAncestor(child, GA_ROOT);
    if (top == nullptr) return false;

    const LONG_PTR style = GetWindowLongPtr(top, GWL_STYLE);
    if ((style & WS_CAPTION) != WS_CAPTION) return false;          // no title bar to remove

    s.top = top; s.style = (long long) style; s.stripped = true;
    SetWindowLongPtr(top, GWL_STYLE, style & ~(LONG_PTR) WS_CAPTION);   // keeps the sizing border if there is one
    SetWindowPos(top, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);

    if (child != top)                                              // make the plugin fill the room the title bar left
    {
        RECT rc {};
        GetClientRect(top, &rc);
        SetWindowPos(child, nullptr, 0, 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    return true;
}

void restore(State& s)
{
    if (! s.stripped) return;
    auto top = (HWND) s.top;
    if (top != nullptr && IsWindow(top))
    {
        SetWindowLongPtr(top, GWL_STYLE, (LONG_PTR) s.style);
        SetWindowPos(top, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
    s = {};
}

void startDrag(const State& s)
{
    auto top = (HWND) s.top;
    if (! s.stripped || top == nullptr || ! IsWindow(top)) return;
    ReleaseCapture();
    SendMessage(top, WM_NCLBUTTONDOWN, HTCAPTION, 0);              // the standard "drag this window" request
}

void requestClose(const State& s)
{
    auto top = (HWND) s.top;
    if (s.stripped && top != nullptr && IsWindow(top)) PostMessage(top, WM_CLOSE, 0, 0);
}

namespace
{
struct FindMain { HWND self; HWND best; long long bestArea; DWORD pid; };

BOOL CALLBACK findHostMain(HWND h, LPARAM lp)
{
    auto* c = reinterpret_cast<FindMain*>(lp);
    DWORD pid = 0; GetWindowThreadProcessId(h, &pid);
    if (pid != c->pid || h == c->self || GetWindow(h, GW_OWNER) != nullptr) return TRUE;   // other process, ours, or an owned child window
    WINDOWPLACEMENT wp {}; wp.length = sizeof(wp);
    if (! GetWindowPlacement(h, &wp)) return TRUE;
    if (! IsWindowVisible(h) && ! IsIconic(h)) return TRUE;
    const long long area = (long long) (wp.rcNormalPosition.right - wp.rcNormalPosition.left) * (wp.rcNormalPosition.bottom - wp.rcNormalPosition.top);
    if (area > c->bestArea) { c->bestArea = area; c->best = h; }
    return TRUE;
}
}

void followHostMinimize(void* nativeHandle, bool& hiddenByHost, bool enabled)
{
    auto child = (HWND) nativeHandle;
    if (child == nullptr || ! IsWindow(child)) return;
    HWND top = GetAncestor(child, GA_ROOT);
    if (top == nullptr) return;

    FindMain c { top, nullptr, 0, GetCurrentProcessId() };
    EnumWindows(findHostMain, reinterpret_cast<LPARAM>(&c));      // the host's main window = the biggest other top-level window
    const bool hostMinimised = enabled && c.best != nullptr && IsIconic(c.best) != FALSE;

    if (hostMinimised && ! hiddenByHost) { ShowWindow(top, SW_HIDE); hiddenByHost = true; }
    else if (! hostMinimised && hiddenByHost) { ShowWindow(top, SW_SHOWNOACTIVATE); hiddenByHost = false; }
}

void setTopmost(void* nativeHandle, bool on)
{
    auto child = (HWND) nativeHandle;
    if (child == nullptr || ! IsWindow(child)) return;
    HWND top = GetAncestor(child, GA_ROOT);
    if (top == nullptr) return;
    SetWindowPos(top, on ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}
}

#else   // other platforms: nothing to do, the host keeps its own title bar
namespace hostframe
{
bool strip(void*, State&) { return false; }
void restore(State&) {}
void startDrag(const State&) {}
void requestClose(const State&) {}
void setTopmost(void*, bool) {}
void followHostMinimize(void*, bool&, bool) {}
}
#endif





