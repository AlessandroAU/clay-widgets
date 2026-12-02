#ifndef CLAY_WIDGETS_MENU_H
#define CLAY_WIDGETS_MENU_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before menu.h"
#endif

// A drop-down menu, as used in a menu bar. Lay several BeginMenu blocks out in a
// horizontal row to form the bar; each renders a clickable title and, while
// open, a floating panel of items beneath it. Usage:
//
//   CLAY(CLAY_ID("MenuBar"), { ...horizontal row... }) {
//       if (ClayWidgets_BeginMenu(&ui, CLAY_ID("FileMenu"), CLAY_STRING("File"))) {
//           if (ClayWidgets_MenuItem(&ui, CLAY_ID("New"),  CLAY_STRING("New")))  { ... }
//           if (ClayWidgets_MenuItem(&ui, CLAY_ID("Open"), CLAY_STRING("Open"))) { ... }
//           ClayWidgets_MenuSeparator(&ui);
//           if (ClayWidgets_MenuItem(&ui, CLAY_ID("Quit"), CLAY_STRING("Quit"))) { ... }
//           ClayWidgets_EndMenu(&ui);
//       }
//   }
//
// Only one menu is open at a time (menus are popups, and share that one slot
// with combo dropdowns and context menus). Clicking a title toggles it; once
// any menu is open, moving the pointer onto another title switches to it. A
// menu closes when an item is chosen, when the pointer presses outside it, or
// on Escape. MenuItem returns true on the frame it is chosen (and closes the
// menu).
bool ClayWidgets_BeginMenu(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String title);
void ClayWidgets_EndMenu(ClayWidgets_Context *ctx);
bool ClayWidgets_MenuItem(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String label);
// A menu item with a check box before its label, for a setting the menu toggles
// ("Show grid", "Start at login"). Choosing it flips *value, returns true and
// closes the menu, as MenuItem does.
bool ClayWidgets_MenuCheckItem(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String label, bool *value);
void ClayWidgets_MenuSeparator(ClayWidgets_Context *ctx);

// Right-click context menu. Uses the same MenuItem / MenuSeparator rows as the
// menu bar, but the panel floats at a stored cursor position instead of under a
// title. Typical use:
//
//   // after declaring some region element with id CLAY_ID("Canvas"):
//   if (ClayWidgets_RightClicked(&ui, CLAY_ID("Canvas"))) {
//       ClayWidgets_OpenContextMenu(&ui, CLAY_ID("CanvasMenu"), ui.input.mouseX, ui.input.mouseY);
//   }
//   if (ClayWidgets_BeginContextMenu(&ui, CLAY_ID("CanvasMenu"))) {
//       if (ClayWidgets_MenuItem(&ui, CLAY_ID("CtxCut"),  CLAY_STRING("Cut")))  { ... }
//       if (ClayWidgets_MenuItem(&ui, CLAY_ID("CtxCopy"), CLAY_STRING("Copy"))) { ... }
//       ClayWidgets_EndContextMenu(&ui);
//   }
//
// The menu closes when an item is chosen, on a left press outside it, or on
// Escape.
bool ClayWidgets_RightClicked(ClayWidgets_Context *ctx, Clay_ElementId id);
void ClayWidgets_OpenContextMenu(ClayWidgets_Context *ctx, Clay_ElementId menuId, float x, float y);
bool ClayWidgets_BeginContextMenu(ClayWidgets_Context *ctx, Clay_ElementId menuId);
void ClayWidgets_EndContextMenu(ClayWidgets_Context *ctx);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

static Clay_ElementId ClayWidgets__MenuDropdownId(Clay_ElementId id) {
    return ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsMenuDropdown"), 0);
}

// Whether `id` is one of the menu bar's titles, as of this frame or the last.
static bool ClayWidgets__IsMenuTrigger(const ClayWidgets_Context *ctx, uint32_t id) {
    int32_t count = ClayWidgets__MaxI32(ctx->menuTriggerCount, ctx->menuTriggerCountPrev);
    for (int32_t i = 0; id != 0 && i < count; ++i) {
        if (ctx->menuTriggers[i] == id) return true;
    }
    return false;
}

// Keyboard navigation inside an open menu. Its items are real focus stops (so
// the semantic adapter sees them focused), collected into ctx->menuItems as
// they are declared; the arrow keys then move focus through last frame's list.
static void ClayWidgets__MenuNavigation(ClayWidgets_Context *ctx, uint32_t id) {
    ctx->menuOpening = ctx->menuNavigationId != id;
    if (ctx->menuOpening) {
        ctx->menuNavigationId = id;
    } else if (ctx->menuItemCount > 0) {
        int32_t index = -1;
        for (int32_t i = 0; i < ctx->menuItemCount; ++i) if (ctx->menuItems[i] == ctx->focusedId) index = i;
        if (ClayWidgets__NavigateIndex(ctx, id, ctx->menuItemCount, &index, CLAY_WIDGETS__NAV_WRAP, NULL, NULL)) {
            ctx->focusedId = ctx->menuItems[index];
        }
    }
    ctx->menuItemCount = 0;
}

bool ClayWidgets_BeginMenu(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String title) {
    if (!ctx) {
        return false;
    }

    Clay_ElementId dropdownId = ClayWidgets__MenuDropdownId(id);
    if (ctx->menuTriggerCount < 32) ctx->menuTriggers[ctx->menuTriggerCount++] = id.id;

    // Left/Right hand an open menu over to its neighbour on the bar.
    if (ClayWidgets__PopupIsOpen(ctx, id) && ctx->menuTriggerCountPrev > 1 && (ctx->input.keyLeft || ctx->input.keyRight)) {
        for (int32_t i = 0; i < ctx->menuTriggerCountPrev; ++i) if (ctx->menuTriggers[i] == id.id) {
            int32_t next = (i + (ctx->input.keyLeft ? ctx->menuTriggerCountPrev - 1 : 1)) % ctx->menuTriggerCountPrev;
            Clay_ElementId neighbour = CLAY__INIT(Clay_ElementId) CLAY__DEFAULT_STRUCT;
            neighbour.id = ctx->menuTriggers[next];
            ClayWidgets__OpenPopup(ctx, neighbour, neighbour.id);
            ctx->focusedId = neighbour.id;
            ctx->input.keyLeft = ctx->input.keyRight = false;
            break;
        }
    }

    bool overTrigger = ClayWidgets__Hovered(ctx, id);
    if (overTrigger) {
        ClayWidgets__SetCursor(ctx, CLAY_WIDGETS_CURSOR_POINTER);
    }
    bool focused = ClayWidgets__RegisterFocusable(ctx, id, overTrigger);
    if (focused && (ClayWidgets__ActivateFocused(ctx, id) || ctx->input.keyDown)) {
        ClayWidgets__OpenPopup(ctx, id, id.id);
    }

    // Click toggles this menu; while a *different* menu is open, hovering this
    // title switches to it (classic menu-bar behavior).
    if (ClayWidgets__ConsumeClick(ctx, overTrigger)) {
        if (ClayWidgets__PopupIsOpen(ctx, id)) {
            ClayWidgets__ClosePopup(ctx, false);
        } else {
            ClayWidgets__OpenPopup(ctx, id, id.id);
        }
    } else if (overTrigger && !ClayWidgets__PopupIsOpen(ctx, id) && ClayWidgets__IsMenuTrigger(ctx, ctx->openPopupId)) {
        ClayWidgets__OpenPopup(ctx, id, id.id);
    }

    // Escape hands focus back to the title; a press outside title and panel
    // just closes.
    bool isOpen = ClayWidgets__PopupIsOpen(ctx, id) && ClayWidgets__KeepPopupOpen(ctx, dropdownId, id);

    ClayWidgets__RowColors colors = ClayWidgets__RowColorsFor(ctx, false, isOpen || overTrigger);
    CLAY(id, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_FIT(0, 0), .height = CLAY_SIZING_FIT(0, 0) },
            .padding = {
                .left = ctx->theme.spacing.md,
                .right = ctx->theme.spacing.md,
                .top = ctx->theme.spacing.sm,
                .bottom = ctx->theme.spacing.sm,
            },
            .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER },
        },
        .backgroundColor = colors.background,
        .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusSm),
        .transition = ClayWidgets__ColorTransition(ctx),
    }) {
        ClayWidgets__TextLine(ctx, title, colors.text);
    }

    if (!isOpen) {
        if (ctx->menuNavigationId == id.id) ctx->menuNavigationId = 0;
        return false;
    }

    // Floating item panel, hung 4px under (or over) the title.
    ClayWidgets__PopupPlacement placement = ClayWidgets__PlacePopup(ctx, id, dropdownId, 180.0f, 180.0f, 4.0f);
    Clay_ElementDeclaration panel = ClayWidgets__PopupPanelDeclaration(ctx);
    panel.layout.sizing.width = CLAY_SIZING_FIT(180, ctx->layoutDimensions.width);
    panel.layout.sizing.height = CLAY_SIZING_FIT(0, placement.maxHeight);
    panel.layout.padding = CLAY_PADDING_ALL(ctx->theme.spacing.xs);
    panel.floating.offset = CLAY__INIT(Clay_Vector2) { placement.shiftX, placement.up ? -4.0f : 4.0f };
    panel.floating.parentId = id.id;
    panel.floating.attachPoints.element = placement.up ? CLAY_ATTACH_POINT_LEFT_BOTTOM : CLAY_ATTACH_POINT_LEFT_TOP;
    panel.floating.attachPoints.parent = placement.up ? CLAY_ATTACH_POINT_LEFT_TOP : CLAY_ATTACH_POINT_LEFT_BOTTOM;
    panel.floating.attachTo = CLAY_ATTACH_TO_ELEMENT_WITH_ID;
    if (!ClayWidgets__BeginPopupPanel(ctx, dropdownId, panel)) {
        return false;
    }
    ClayWidgets__MenuNavigation(ctx, id.id);
    return true;
}

void ClayWidgets_EndMenu(ClayWidgets_Context *ctx) {
    if (ctx) {
        ClayWidgets__EndPopupPanel(ctx);
    }
}

// One menu row: its interaction, then its layout. `checked` is null for a plain
// item; otherwise the row leads with a check box showing *checked. Inside a
// disabled scope the row is greyed out and skipped by the keyboard.
static bool ClayWidgets__MenuRow(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String label, const bool *checked,
    Clay_String shortcut) {
    bool disabled = ctx->disabledDepth > 0;
    ClayWidgets__Interaction interaction = ClayWidgets__InteractRow(ctx, id);
    bool clicked = interaction.clicked;
    if (!disabled && ctx->menuOpening && ctx->menuItemCount == 0) {
        ctx->focusedId = id.id; // a menu opens with its first item focused
    }
    bool focused = ClayWidgets__RegisterFocusable(ctx, id, interaction.over);
    if (!disabled) {
        if (ctx->menuItemCount < CLAY_WIDGETS_MAX_FOCUSABLES) ctx->menuItems[ctx->menuItemCount++] = id.id;
        if (!ctx->menuOpening && ClayWidgets__ActivateFocused(ctx, id)) clicked = true;
    }
    if (clicked) {
        // Choosing an item dismisses the menu it lives in (bar or context) and
        // hands focus back to where it came from.
        ClayWidgets__ClosePopup(ctx, true);
        ctx->menuNavigationId = 0;
        focused = false;
    } else if (focused) {
        Clay_ElementId panel = CLAY__INIT(Clay_ElementId) CLAY__DEFAULT_STRUCT;
        panel.id = ctx->popupPanelId;
        ClayWidgets__ScrollIntoView(id, panel);
    }

    bool highlighted = interaction.over || focused;
    ClayWidgets__RowColors colors = ClayWidgets__RowColorsFor(ctx, false, highlighted);
    CLAY(id, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
            .padding = {
                .left = ctx->theme.spacing.sm,
                .right = ctx->theme.spacing.lg,
                .top = ctx->theme.spacing.sm,
                .bottom = ctx->theme.spacing.sm,
            },
            .childGap = ctx->theme.spacing.sm,
            .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
        },
        .backgroundColor = colors.background,
        .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusSm),
        .transition = ClayWidgets__ColorTransition(ctx),
    }) {
        if (checked) {
            // The check box ClayWidgets_Checkbox draws, sized to the menu text.
            ClayWidgets__CheckMark(ctx, ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsMenuCheck"), 0),
                (float)ctx->theme.fontSizeBody, *checked, false);
        }
        ClayWidgets__TextLine(ctx, label, colors.text);
        if (shortcut.length > 0) {
            CLAY_AUTO_ID({ .layout = { .sizing = { .width = CLAY_SIZING_GROW(0) } } }) {}
            ClayWidgets__TextLine(ctx, shortcut, highlighted ? ctx->theme.onSelectionColor : ctx->theme.textMutedColor);
        }
    }

    ClayWidgets__Describe(ctx, id, checked ? CLAY_WIDGETS_ROLE_CHECKBOX : CLAY_WIDGETS_ROLE_MENU_ITEM, label,
        checked && *checked, false);
    return clicked;
}

bool ClayWidgets_MenuItem(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String label) {
    return ctx && ClayWidgets__MenuRow(ctx, id, label, NULL, CLAY_STRING(""));
}

bool ClayWidgets_MenuCheckItem(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String label, bool *value) {
    if (!ctx || !value || !ClayWidgets__MenuRow(ctx, id, label, value, CLAY_STRING(""))) {
        return false;
    }
    *value = !*value;
    return true;
}

void ClayWidgets_MenuSeparator(ClayWidgets_Context *ctx) {
    if (!ctx) {
        return;
    }
    CLAY_AUTO_ID({
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(1) },
            .padding = { .left = ctx->theme.spacing.xs, .right = ctx->theme.spacing.xs },
        },
    }) {
        CLAY_AUTO_ID({
            .layout = { .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(1) } },
            .backgroundColor = ctx->theme.borderColor,
        }) {}
    }
}

bool ClayWidgets_RightClicked(ClayWidgets_Context *ctx, Clay_ElementId id) {
    return ctx && ctx->input.pointerRightPressed && Clay_PointerOver(id);
}

void ClayWidgets_OpenContextMenu(ClayWidgets_Context *ctx, Clay_ElementId menuId, float x, float y) {
    if (!ctx) {
        return;
    }
    // The panel's size isn't known until it has been laid out once, so reserve
    // a rough band here; BeginContextMenu re-clamps with the real size.
    const float estWidth = 190.0f;
    const float estHeight = 180.0f;
    ctx->contextMenuX = ClayWidgets__Clamp(x, 0.0f, fmaxf(0.0f, ctx->layoutDimensions.width - estWidth));
    ctx->contextMenuY = ClayWidgets__Clamp(y, 0.0f, fmaxf(0.0f, ctx->layoutDimensions.height - estHeight));
    ClayWidgets__OpenPopup(ctx, menuId, ctx->focusedId);
}

bool ClayWidgets_BeginContextMenu(ClayWidgets_Context *ctx, Clay_ElementId menuId) {
    if (!ctx) {
        return false;
    }
    // Escape, a left press outside the panel, or choosing an item closes it.
    // Right-clicks are the caller's business (they reopen the menu elsewhere).
    Clay_ElementId panelId = ClayWidgets__ChildId(menuId, CLAY_STRING("ClayWidgetsContextMenuPanel"), 0);
    Clay_ElementId noAnchor = CLAY__INIT(Clay_ElementId) CLAY__DEFAULT_STRUCT;
    if (!ClayWidgets__PopupIsOpen(ctx, menuId) || !ClayWidgets__KeepPopupOpen(ctx, panelId, noAnchor)) {
        if (ctx->menuNavigationId == menuId.id) ctx->menuNavigationId = 0;
        return false;
    }

    Clay_ElementData previous = Clay_GetElementData(panelId);
    if (previous.found) {
        ctx->contextMenuX = ClayWidgets__Clamp(ctx->contextMenuX, 0, fmaxf(0, ctx->layoutDimensions.width - previous.boundingBox.width));
        ctx->contextMenuY = ClayWidgets__Clamp(ctx->contextMenuY, 0, fmaxf(0, ctx->layoutDimensions.height - previous.boundingBox.height));
    }
    Clay_ElementDeclaration panel = ClayWidgets__PopupPanelDeclaration(ctx);
    panel.layout.sizing.width = CLAY_SIZING_FIT(180, ctx->layoutDimensions.width);
    panel.layout.sizing.height = CLAY_SIZING_FIT(0, fmaxf(1, ctx->layoutDimensions.height - ctx->contextMenuY));
    panel.layout.padding = CLAY_PADDING_ALL(ctx->theme.spacing.xs);
    panel.floating.offset = CLAY__INIT(Clay_Vector2) { ctx->contextMenuX, ctx->contextMenuY };
    panel.floating.attachPoints.element = CLAY_ATTACH_POINT_LEFT_TOP;
    panel.floating.attachPoints.parent = CLAY_ATTACH_POINT_LEFT_TOP;
    panel.floating.attachTo = CLAY_ATTACH_TO_ROOT;
    if (!ClayWidgets__BeginPopupPanel(ctx, panelId, panel)) {
        return false;
    }
    ClayWidgets__MenuNavigation(ctx, menuId.id);
    return true;
}

void ClayWidgets_EndContextMenu(ClayWidgets_Context *ctx) {
    if (ctx) {
        ClayWidgets__EndPopupPanel(ctx);
    }
}

#endif

#endif
