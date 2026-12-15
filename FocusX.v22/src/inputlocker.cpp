#include "inputlocker.h"
#include <QWindow>

#if defined(Q_OS_WIN)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
struct InputLocker::Impl { HHOOK kb = nullptr, ms = nullptr; };
static InputLocker *g_self = nullptr;
static LRESULT CALLBACK KbProc(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION) {
        if (g_self && (w == WM_KEYDOWN || w == WM_SYSKEYDOWN)) {
            const DWORD vk = reinterpret_cast<KBDLLHOOKSTRUCT *>(l)->vkCode;
            if ((vk >= 'A' && vk <= 'Z') || vk == VK_BACK) g_self->emitKey(int(vk));
        }
        return 1;
    }
    return CallNextHookEx(nullptr, code, w, l);
}
static LRESULT CALLBACK MsProc(int code, WPARAM w, LPARAM l) {
    if (code == HC_ACTION) return 1;
    return CallNextHookEx(nullptr, code, w, l);
}
bool InputLocker::hardLockSupported() const { return true; }
bool InputLocker::lock(bool keyboard, bool mouse) {
    unlock();
    g_self = this;
    HINSTANCE hi = GetModuleHandleW(nullptr);
    if (keyboard) d->kb = SetWindowsHookExW(WH_KEYBOARD_LL, KbProc, hi, 0);
    if (mouse) d->ms = SetWindowsHookExW(WH_MOUSE_LL, MsProc, hi, 0);
    m_locked = d->kb || d->ms;
    emit lockedChanged();
    return m_locked;
}
void InputLocker::unlock() {
    if (d->kb) { UnhookWindowsHookEx(d->kb); d->kb = nullptr; }
    if (d->ms) { UnhookWindowsHookEx(d->ms); d->ms = nullptr; }
    if (m_locked) { m_locked = false; emit lockedChanged(); }
}

#elif defined(Q_OS_MACOS)
#include <ApplicationServices/ApplicationServices.h>
struct InputLocker::Impl { CFMachPortRef tap = nullptr; CFRunLoopSourceRef src = nullptr; };
static CGEventRef MacCb(CGEventTapProxy, CGEventType type, CGEventRef ev, void *ud) {
    auto *self = static_cast<InputLocker *>(ud);
    Q_UNUSED(self)
    if (type == kCGEventTapDisabledByTimeout || type == kCGEventTapDisabledByUserInput) return ev;
    return nullptr;   // swallow
}
bool InputLocker::hardLockSupported() const { return true; }
bool InputLocker::lock(bool keyboard, bool mouse) {
    unlock();
    CGEventMask mask = 0;
    if (keyboard) mask |= CGEventMaskBit(kCGEventKeyDown) | CGEventMaskBit(kCGEventKeyUp) | CGEventMaskBit(kCGEventFlagsChanged);
    if (mouse) mask |= CGEventMaskBit(kCGEventLeftMouseDown) | CGEventMaskBit(kCGEventLeftMouseUp)
        | CGEventMaskBit(kCGEventRightMouseDown) | CGEventMaskBit(kCGEventRightMouseUp)
        | CGEventMaskBit(kCGEventMouseMoved) | CGEventMaskBit(kCGEventLeftMouseDragged)
        | CGEventMaskBit(kCGEventRightMouseDragged) | CGEventMaskBit(kCGEventScrollWheel);
    if (!mask) return false;
    d->tap = CGEventTapCreate(kCGSessionEventTap, kCGHeadInsertEventTap, kCGEventTapOptionDefault, mask, MacCb, this);
    if (!d->tap) return false;   // no Accessibility permission -> soft lock only
    d->src = CFMachPortCreateRunLoopSource(kCFAllocatorDefault, d->tap, 0);
    CFRunLoopAddSource(CFRunLoopGetMain(), d->src, kCFRunLoopCommonModes);
    CGEventTapEnable(d->tap, true);
    m_locked = true;
    emit lockedChanged();
    return true;
}
void InputLocker::unlock() {
    if (d->tap) { CGEventTapEnable(d->tap, false); }
    if (d->src) { CFRunLoopRemoveSource(CFRunLoopGetMain(), d->src, kCFRunLoopCommonModes); CFRelease(d->src); d->src = nullptr; }
    if (d->tap) { CFRelease(d->tap); d->tap = nullptr; }
    if (m_locked) { m_locked = false; emit lockedChanged(); }
}

#else
struct InputLocker::Impl {};
bool InputLocker::hardLockSupported() const { return false; }
bool InputLocker::lock(bool, bool) { return false; }
void InputLocker::unlock() {}
#endif

InputLocker::InputLocker(QObject *parent) : QObject(parent), d(new Impl) {}
InputLocker::~InputLocker() { unlock(); delete d; }

void InputLocker::grabWindow(QObject *window, bool on) {
    if (auto *w = qobject_cast<QWindow *>(window)) {
        w->setKeyboardGrabEnabled(on);
        w->setMouseGrabEnabled(on);
    }
}
