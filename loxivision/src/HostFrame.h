// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Loxive
#pragma once

// Win32 helpers for replacing the window's title bar with our own.
// A plugin normally sits inside a window the host owns; these remove that window's title bar (and put it back
// afterwards), start a drag-move from our own bar, and ask the window to close.
namespace hostframe
{
struct State
{
    void* top = nullptr;            // the top-level window that holds the plugin
    long long style = 0;            // its original style, to restore
    bool stripped = false;
};

bool strip(void* nativeHandle, State& s);        // true if the title bar was removed
void restore(State& s);
void startDrag(const State& s);                  // call from a mouse-down on our bar
void requestClose(const State& s);
void followHostMinimize(void* nativeHandle, bool& hiddenByHost, bool enabled);   // hide with the host when it is minimised
void setTopmost(void* nativeHandle, bool on);    // keep the window above the host's other windows (or release it)
}



