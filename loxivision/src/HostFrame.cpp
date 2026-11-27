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
}
#endif


