#pragma once

#include <Geode/Geode.hpp>
#include "EditorWorkBudget.hpp"
#include <chrono>
#if defined(_WIN32)
#include <windows.h>
#else
#include <Geode/cocos/robtop/keyboard_dispatcher/CCKeyboardDispatcher.h>
#endif

namespace picker::platform {
inline bool memoryPressure() {
#if defined(_WIN32)
    static bool pressure=false;
    static auto next=std::chrono::steady_clock::time_point{};
    auto now=std::chrono::steady_clock::now();
    if (now>=next) {
        next=now+std::chrono::seconds(2);
        MEMORYSTATUSEX status{};status.dwLength=sizeof(status);
        pressure=GlobalMemoryStatusEx(&status) && picker::work::lowMemory(status.ullAvailPhys,status.dwMemoryLoad);
    }
    return pressure;
#else
    return false;
#endif
}
enum class Key { Ctrl, Shift, Alt, LeftButton, MiddleButton, Left, Right, Down, Up };
inline bool held(Key key) {
    using enum Key;
#if defined(_WIN32)
    switch (key) {
    case Ctrl:return (GetKeyState(VK_CONTROL)&0x8000)!=0;
    case Shift:return (GetKeyState(VK_SHIFT)&0x8000)!=0;
    case Alt:return (GetKeyState(VK_MENU)&0x8000)!=0;
    case LeftButton:return (GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;
    case MiddleButton:return (GetAsyncKeyState(VK_MBUTTON)&0x8000)!=0;
    case Left:return (GetAsyncKeyState(VK_LEFT)&0x8000)!=0;
    case Right:return (GetAsyncKeyState(VK_RIGHT)&0x8000)!=0;
    case Down:return (GetAsyncKeyState(VK_DOWN)&0x8000)!=0;
    case Up:return (GetAsyncKeyState(VK_UP)&0x8000)!=0;
    }
#else
    auto keyboard=cocos2d::CCKeyboardDispatcher::get();
    if (!keyboard) return false;
    if (key==Ctrl) return keyboard->m_bControlPressed;
    if (key==Shift) return keyboard->m_bShiftPressed;
    if (key==Alt) return keyboard->m_bAltPressed;
#endif
    return false;
}
}
