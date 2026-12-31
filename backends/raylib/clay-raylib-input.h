// Raylib input and cursor translation for clay-widgets. Also available from
// clay-raylib-renderer.h. Read once per frame, before ClayWidgets_BeginFrame.
#ifndef CLAY_WIDGETS_RAYLIB_INPUT_H
#define CLAY_WIDGETS_RAYLIB_INPUT_H

#include <cstddef>
#include <cstring>
#include "clay-widgets/widgets.h"
#include "raylib.h"

inline void AppendUtf8FromCodepoint(char *buffer, int &length, int maxLength, int codepoint) {
    if (!buffer || length < 0 || length > maxLength || codepoint < 0 || codepoint > 0x10FFFF
        || (codepoint >= 0xD800 && codepoint <= 0xDFFF)) return;

    int bytes;
    const char *encoded = CodepointToUTF8(codepoint, &bytes);
    if (bytes <= maxLength - length) {
        std::memcpy(buffer + length, encoded, bytes);
        length += bytes;
    }
}

// Drains raylib's character and key queues. The returned input borrows text
// through EndFrame. Reserve 65 bytes for 16 four-byte characters plus NUL.
template <std::size_t N>
inline ClayWidgets_Input ClayWidgets_RaylibInput(char (&text)[N], float wheelSensitivity = 3.0f) {
    int n = 0;
    for (int c; (c = GetCharPressed());) AppendUtf8FromCodepoint(text, n, (int)N - 1, c);
    text[n] = '\0';
    auto either = [](int a, int b) { return IsKeyDown(a) || IsKeyDown(b); };
    auto repeated = [](int k) { return IsKeyPressed(k) || IsKeyPressedRepeat(k); };
    ClayWidgets_Input in{};
    in.mouseX = (float)GetMouseX();
    in.mouseY = (float)GetMouseY();
    in.pointerDown = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    in.pointerPressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    in.pointerReleased = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
    in.pointerRightPressed = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
    in.deltaTime = GetFrameTime();
    in.textUtf8 = text;
    in.textUtf8Length = n;
    in.controlDown = either(KEY_LEFT_CONTROL, KEY_RIGHT_CONTROL);
    in.shiftDown = either(KEY_LEFT_SHIFT, KEY_RIGHT_SHIFT);
    in.altDown = either(KEY_LEFT_ALT, KEY_RIGHT_ALT);
    in.keyBackspace = repeated(KEY_BACKSPACE);
    in.keyDelete = repeated(KEY_DELETE);
    in.keyHome = IsKeyPressed(KEY_HOME);
    in.keyEnd = IsKeyPressed(KEY_END);
    in.keyLeft = repeated(KEY_LEFT);
    in.keyRight = repeated(KEY_RIGHT);
    in.keyUp = repeated(KEY_UP);
    in.keyDown = repeated(KEY_DOWN);
    in.keyEnter = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER);
    in.keySpace = IsKeyPressed(KEY_SPACE);
    in.keyEscape = IsKeyPressed(KEY_ESCAPE);
    in.keyTab = repeated(KEY_TAB);
    if (in.controlDown) {
        in.keyUndo = IsKeyPressed(KEY_Z) && !in.shiftDown;
        in.keyRedo = IsKeyPressed(KEY_Y) || (IsKeyPressed(KEY_Z) && in.shiftDown);
        in.keySelectAll = IsKeyPressed(KEY_A);
        in.keyCopy = IsKeyPressed(KEY_C);
        in.keyCut = IsKeyPressed(KEY_X);
        in.keyPaste = repeated(KEY_V);
    }
    for (int k; (k = GetKeyPressed());)
        if (k < KEY_LEFT_SHIFT || k > KEY_RIGHT_SUPER) in.shortcutKey = k;
    const Vector2 wheel = GetMouseWheelMoveV();
    in.scrollX = wheel.x * wheelSensitivity;
    in.scrollY = wheel.y * wheelSensitivity;
    return in;
}

inline int ClayWidgets_RaylibCursor(ClayWidgets_Cursor cursor) {
    switch (cursor) {
        case CLAY_WIDGETS_CURSOR_POINTER: return MOUSE_CURSOR_POINTING_HAND;
        case CLAY_WIDGETS_CURSOR_TEXT: return MOUSE_CURSOR_IBEAM;
        case CLAY_WIDGETS_CURSOR_RESIZE_X: return MOUSE_CURSOR_RESIZE_EW;
        case CLAY_WIDGETS_CURSOR_RESIZE_Y: return MOUSE_CURSOR_RESIZE_NS;
        case CLAY_WIDGETS_CURSOR_RESIZE_XY: return MOUSE_CURSOR_RESIZE_NWSE;
        default: return MOUSE_CURSOR_DEFAULT;
    }
}

inline const char *ClayWidgets_RaylibClipboardText(void *) {
    const char *text = GetClipboardText();
    return text ? text : "";
}

#endif
