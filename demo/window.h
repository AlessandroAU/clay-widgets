#ifndef CLAY_WIDGETS_DEMO_WINDOW_H
#define CLAY_WIDGETS_DEMO_WINDOW_H

#ifndef __EMSCRIPTEN__
#define GLFW_INCLUDE_NONE
#include "external/glfw/include/GLFW/glfw3.h"

namespace {

// GLFW window and cursor coordinates share a unit, including on Retina displays.
// Anchor each gesture in screen coordinates so moving the window under the mouse
// doesn't feed its own movement back into the next frame.
static int UpdateWindowFrame(const ClayWidgets_Context &ui, int cursor) {
    static bool dragging = false, restoreOnDrag = false;
    static int edgeX, edgeY, startX, startY, startWidth, startHeight;
    static double pressX, pressY;
    GLFWwindow *window = glfwGetCurrentContext();
    int x, y, width, height;
    double mouseX, mouseY;
    glfwGetWindowPos(window, &x, &y);
    glfwGetWindowSize(window, &width, &height);
    glfwGetCursorPos(window, &mouseX, &mouseY);
    const double screenX = x + mouseX, screenY = y + mouseY;
    const bool maximized = IsWindowMaximized();

    if (!ui.input.pointerDown || !IsWindowFocused()) dragging = false;
    if (!dragging) {
        if (ui.modalCount || ui.openPopupId || ui.activeId ||
            mouseX < 0 || mouseY < 0 || mouseX >= width || mouseY >= height) return cursor;
        const double gripX = 5.0 * width / GetScreenWidth();
        const double gripY = 5.0 * height / GetScreenHeight();
        edgeX = edgeY = 0;
        if (!maximized) {
            edgeX = mouseX < gripX ? -1 : mouseX >= width - gripX ? 1 : 0;
            if (mouseY >= height - gripY) edgeY = 1;
            else if (edgeX && mouseY < gripY) edgeY = -1;
        }
        // The header's drag area includes the padding between it and the top of the window.
        Clay_ElementData header = Clay_GetElementData(CLAY_ID("Header"));
        bool overHeader = header.found && ui.input.mouseY < header.boundingBox.y + header.boundingBox.height &&
            !Clay_PointerOver(CLAY_ID("HeaderThemeSeg")) && !Clay_PointerOver(CLAY_ID("WindowControls"));
        if (!edgeX && !edgeY && !overHeader) return cursor;
        if (ui.input.pointerPressed) {
            dragging = true;
            restoreOnDrag = maximized;
            pressX = screenX; pressY = screenY;
            startX = x; startY = y; startWidth = width; startHeight = height;
        }
    }
    if (dragging) {
        int dx = (int)std::lround(screenX - pressX), dy = (int)std::lround(screenY - pressY);
        if (restoreOnDrag) {
            if (maximized) {
                if (std::abs(dx) + std::abs(dy) < 4) return cursor;
                RestoreWindow();
                glfwGetWindowPos(window, &x, &y);
                glfwGetWindowSize(window, &width, &height);
            }
            // Some window managers restore asynchronously. Use the restored width
            // to keep the same fraction of the header under the pointer.
            if (glfwGetWindowAttrib(window, GLFW_MAXIMIZED)) return cursor;
            startX = (int)std::lround(pressX - (pressX - startX) * width / startWidth);
            startWidth = width;
            startHeight = height;
            restoreOnDrag = false;
        }
        int w = edgeX ? std::max(320, startWidth + edgeX * dx) : startWidth;
        int h = edgeY ? std::max(220, startHeight + edgeY * dy) : startHeight;
        bool move = !edgeX && !edgeY;
        int left = startX + (move ? dx : edgeX < 0 ? startWidth - w : 0);
        int top = startY + (move ? dy : edgeY < 0 ? startHeight - h : 0);
        if (left != x || top != y) glfwSetWindowPos(window, left, top);
        if (w != width || h != height) glfwSetWindowSize(window, w, h);
    }
    if (edgeX && edgeY) return edgeX == edgeY ? MOUSE_CURSOR_RESIZE_NWSE : MOUSE_CURSOR_RESIZE_NESW;
    return edgeX ? MOUSE_CURSOR_RESIZE_EW : edgeY ? MOUSE_CURSOR_RESIZE_NS : cursor;
}

// Mask the completed frame, including floating menus and modal scrims. The
// compositor receives premultiplied edge pixels and an opaque interior.
static void RoundWindowCorners(float scale) {
    float radius = IsWindowMaximized() ? 0.0f : 12.0f;
    rlSetBlendFactorsSeparate(RL_ZERO, RL_SRC_ALPHA, RL_ONE, RL_ZERO, RL_FUNC_ADD, RL_FUNC_ADD);
    BeginBlendMode(BLEND_CUSTOM_SEPARATE);
    DrawRectangleRoundedSDF({0, 0, (float)GetScreenWidth(), (float)GetScreenHeight()},
        CLAY_CORNER_RADIUS(radius), 0, WHITE, BLANK, scale);
    EndBlendMode();
}

} // namespace
#endif
#endif
