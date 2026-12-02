#ifndef CLAY_WIDGETS_COMBO_H
#define CLAY_WIDGETS_COMBO_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before combo.h"
#endif

// A combo box (dropdown select). The dropdown caps its height (at ~40% of the
// layout) and scrolls when the item list is longer, opens upward when there is
// not enough room below the trigger, and keeps the keyboard-highlighted item
// scrolled into view. The dropdown is a popup: opening it closes any open menu,
// and Escape or a press outside closes it.
bool ClayWidgets_Combo(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    Clay_String label,
    const Clay_String *items,
    int32_t itemCount,
    int32_t *selectedIndex
);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

// Defined in scroll-bar.h, which widgets.h includes after this file; the
// dropdown reuses it for its own scroll container.
void ClayWidgets_ScrollBar(ClayWidgets_Context *ctx, Clay_ElementId scrollContainerId);

static void ClayWidgets__OpenCombo(ClayWidgets_Context *ctx, Clay_ElementId id, int32_t selectedIndex, int32_t itemCount) {
    ClayWidgets__OpenPopup(ctx, id, id.id);
    ctx->comboHighlightIndex = (selectedIndex >= 0 && selectedIndex < itemCount) ? selectedIndex : 0;
    ctx->comboScrollToHighlight = true;
}

bool ClayWidgets_Combo(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    Clay_String label,
    const Clay_String *items,
    int32_t itemCount,
    int32_t *selectedIndex
) {
    if (!ctx || !items || itemCount <= 0 || !selectedIndex) {
        return false;
    }

    int32_t initial = *selectedIndex;
    Clay_ElementId triggerId = ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsComboTrigger"), 0);
    Clay_ElementId dropdownId = ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsComboDropdown"), 0);

    bool triggerOver = ClayWidgets__Hovered(ctx, triggerId);
    bool dropdownOver = ClayWidgets__Hovered(ctx, dropdownId);
    if (triggerOver || dropdownOver) {
        ClayWidgets__SetCursor(ctx, CLAY_WIDGETS_CURSOR_POINTER);
    }
    bool focused = ClayWidgets__RegisterFocusable(ctx, id, ClayWidgets__Hovered(ctx, id) || triggerOver || dropdownOver);
    bool isOpen = ClayWidgets__PopupIsOpen(ctx, id);
    if (isOpen && ctx->comboHighlightIndex >= itemCount) ctx->comboHighlightIndex = itemCount - 1;

    // Focus moving to another widget closes the dropdown, like Escape or a
    // press outside the trigger and the list.
    if (isOpen && (ctx->disabledDepth || (!focused && ctx->focusedId != 0))) {
        ClayWidgets__ClosePopup(ctx, false);
        isOpen = false;
    }
    if (isOpen && !ClayWidgets__KeepPopupOpen(ctx, dropdownId, triggerId)) {
        isOpen = false;
    }

    if (ClayWidgets__ConsumeClick(ctx, triggerOver)) {
        if (isOpen) {
            ClayWidgets__ClosePopup(ctx, false);
        } else {
            ClayWidgets__OpenCombo(ctx, id, *selectedIndex, itemCount);
        }
        isOpen = !isOpen;
    }

    bool openedByKeyboard = focused && !isOpen && ClayWidgets__ActivateFocused(ctx, id);
    if (openedByKeyboard) {
        ClayWidgets__OpenCombo(ctx, id, *selectedIndex, itemCount);
        isOpen = true;
    }

    // While open the keyboard moves a highlight; Enter or Space commits it.
    if (focused && isOpen) {
        if (ClayWidgets__NavigateIndex(ctx, id.id, itemCount, &ctx->comboHighlightIndex, CLAY_WIDGETS__NAV_WRAP,
                ClayWidgets__ArrayItemText, (void *)items)
            || ctx->input.keyHome || ctx->input.keyEnd) {
            ctx->comboScrollToHighlight = true;
        }
        if ((ctx->input.keyEnter || ctx->input.keySpace) && !openedByKeyboard) {
            if (ctx->comboHighlightIndex >= 0) *selectedIndex = ctx->comboHighlightIndex;
            ClayWidgets__ClosePopup(ctx, false);
            isOpen = false;
        }
    }

    // Resolve item hover and clicks before layout so the choice paints this frame.
    for (int32_t i = 0; isOpen && i < itemCount; i++) {
        ClayWidgets__Interaction item = ClayWidgets__InteractRow(ctx, ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsComboItem"), i));
        if (item.over) {
            ctx->comboHighlightIndex = i;
        }
        if (item.clicked) {
            *selectedIndex = i;
            ClayWidgets__ClosePopup(ctx, false);
            isOpen = false;
        }
    }

    const float fieldHeight = ClayWidgets__FieldHeight(ctx);
    float r = (float)ctx->theme.radiusSm;

    // The dropdown is a scroll container capped at a fraction of the layout
    // height, so a long item list scrolls instead of running off the screen.
    float itemHeightEstimate = (float)ctx->theme.fontSizeBody + 2.0f * (float)ctx->theme.spacing.sm;
    float maxDropdownHeight = fmaxf(ctx->layoutDimensions.height * 0.4f, itemHeightEstimate * 3.0f);
    bool mayScroll = itemHeightEstimate * (float)itemCount > maxDropdownHeight;
    float dropdownHeightEstimate = fminf(itemHeightEstimate * (float)itemCount + 2.0f, maxDropdownHeight);
    ClayWidgets__PopupPlacement placement = ClayWidgets__PlacePopup(ctx, triggerId, dropdownId, 0.0f, dropdownHeightEstimate, 0.0f);
    bool flipUp = isOpen && placement.up;

    // Scroll the keyboard-highlighted item into view (set on open and on the
    // navigation keys, not on hover - scrolling under the pointer would
    // re-highlight and fight the wheel). Uses last frame's boxes, so the first
    // open frame leaves the flag set and applies one frame later.
    if (isOpen && ctx->comboScrollToHighlight) {
        Clay_ElementId highlightId = ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsComboItem"), ctx->comboHighlightIndex);
        if (Clay_GetElementData(highlightId).found && Clay_GetElementData(dropdownId).found
            && Clay_GetScrollContainerData(dropdownId).found) {
            ClayWidgets__ScrollIntoView(highlightId, dropdownId);
            ctx->comboScrollToHighlight = false;
        }
    }

    Clay_String displayText = (*selectedIndex >= 0 && *selectedIndex < itemCount)
        ? items[*selectedIndex]
        : CLAY_STRING("Select...");

    // Classic combo: a sunken white field with a raised drop-down button pinned
    // to its right edge, and a shadowed list panel under it.
    bool beveled = ClayWidgets__IsBeveled(ctx);
    Clay_ElementId arrowId = ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsComboArrow"), 0);
    Clay_Color triggerBg = beveled ? ctx->theme.fieldColor : ctx->theme.surfaceAltColor;
    if ((triggerOver || isOpen) && !beveled) {
        triggerBg = ctx->theme.hoverColor;
    }
    ClayWidgets_SetEdge(ctx, triggerId, CLAY_WIDGETS_EDGE_SUNKEN);
    ClayWidgets_SetEdge(ctx, arrowId, isOpen ? CLAY_WIDGETS_EDGE_SUNKEN : CLAY_WIDGETS_EDGE_RAISED);
    if (focused) {
        ClayWidgets__FocusRect(ctx, triggerId);
    }

    // While open, the trigger and the list read as one shape: both square the
    // corners on the side where they join.
    Clay_CornerRadius triggerRadius = { r, r, r, r };
    Clay_CornerRadius dropdownRadius = { r, r, r, r };
    if (isOpen && flipUp) {
        triggerRadius.topLeft = triggerRadius.topRight = 0.0f;
        dropdownRadius.bottomLeft = dropdownRadius.bottomRight = 0.0f;
    } else if (isOpen) {
        triggerRadius.bottomLeft = triggerRadius.bottomRight = 0.0f;
        dropdownRadius.topLeft = dropdownRadius.topRight = 0.0f;
    }

    CLAY(id, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
            .childGap = ctx->theme.spacing.xs,
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
        },
    }) {
        if (label.length > 0 && label.chars) {
            Clay_TextElementConfig caption = ClayWidgets__BodyText(ctx, ctx->theme.textMutedColor);
            caption.fontSize = ctx->theme.fontSizeSmall;
            CLAY_TEXT(label, caption);
        }

        CLAY(triggerId, {
            .layout = {
                .sizing = {
                    .width = CLAY_SIZING_GROW(0),
                    .height = CLAY_SIZING_FIXED(fieldHeight),
                },
                // The drop-down button sits inside the field's sunken edge, so
                // on a beveled theme the field's own padding shrinks to it.
                .padding = CLAY__INIT(Clay_Padding) {
                    .left = ctx->theme.spacing.sm,
                    .right = (uint16_t)(beveled ? 2 : ctx->theme.spacing.sm),
                    .top = (uint16_t)(beveled ? 2 : 0),
                    .bottom = (uint16_t)(beveled ? 2 : 0),
                },
                .childGap = ctx->theme.spacing.sm,
                .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
                .layoutDirection = CLAY_LEFT_TO_RIGHT,
            },
            .backgroundColor = triggerBg,
            .cornerRadius = triggerRadius,
            .border = ClayWidgets__Border(ctx, (focused || isOpen) ? ctx->theme.focusRingColor : ctx->theme.borderColor),
            .transition = ClayWidgets__ColorTransition(ctx),
        }) {
            CLAY_AUTO_ID({
                .layout = {
                    .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
                },
            }) {
                ClayWidgets__TextLine(ctx, displayText, ctx->theme.textColor);
            }
            CLAY(arrowId, {
                .layout = {
                    .sizing = {
                        .width = beveled ? CLAY_SIZING_FIXED(fieldHeight - 6.0f) : CLAY_SIZING_FIT(0, 0),
                        .height = beveled ? CLAY_SIZING_GROW(0) : CLAY_SIZING_FIT(0, 0),
                    },
                    .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER },
                },
                .backgroundColor = beveled ? ctx->theme.surfaceAltColor : CLAY__INIT(Clay_Color) { 0, 0, 0, 0 },
            }) {
                if (beveled) ClayWidgets__Arrow(ctx->theme.textColor, true);
                else ClayWidgets__Text(ctx, CLAY_STRING("v"), ctx->theme.textMutedColor);
            }
        }

        // The list: a popup panel restyled to join the trigger - as wide as it
        // at least, no gap, and the focus ring carried around the three open
        // sides.
        Clay_ElementDeclaration panel = ClayWidgets__PopupPanelDeclaration(ctx);
        panel.layout.sizing.width = CLAY_SIZING_FIT(placement.anchorWidth, 0);
        panel.layout.sizing.height = CLAY_SIZING_FIT(0, maxDropdownHeight);
        // Reserve a gutter so items never sit under the floating scroll bar
        // when the list is long enough to scroll.
        panel.layout.padding.right = (uint16_t)(mayScroll ? ClayWidgets__ScrollBarWidth(ctx) + ctx->theme.spacing.xs : 0);
        panel.backgroundColor = beveled ? ctx->theme.fieldColor : ctx->theme.surfaceAltColor;
        panel.cornerRadius = dropdownRadius;
        panel.border = ClayWidgets__EdgeBorder(ctx, ctx->theme.focusRingColor, CLAY__INIT(Clay_BorderWidth) {
            1, 1, (uint16_t)(flipUp ? 1 : 0), (uint16_t)(flipUp ? 0 : 1), 0 });
        panel.floating.parentId = triggerId.id;
        panel.floating.attachPoints.element = flipUp ? CLAY_ATTACH_POINT_LEFT_BOTTOM : CLAY_ATTACH_POINT_LEFT_TOP;
        panel.floating.attachPoints.parent = flipUp ? CLAY_ATTACH_POINT_LEFT_TOP : CLAY_ATTACH_POINT_LEFT_BOTTOM;
        panel.floating.attachTo = CLAY_ATTACH_TO_ELEMENT_WITH_ID;
        if (isOpen && ClayWidgets__BeginPopupPanel(ctx, dropdownId, panel)) {
            for (int32_t i = 0; i < itemCount; i++) {
                Clay_ElementId itemId = ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsComboItem"), i);
                // The highlight has to stay visible on the selected item too.
                bool highlighted = ClayWidgets__Hovered(ctx, itemId) || i == ctx->comboHighlightIndex;
                ClayWidgets__RowColors colors = ClayWidgets__RowColorsFor(ctx, i == *selectedIndex && !highlighted, highlighted);
                // Resting items are opaque rather than clear, so the list reads
                // as one sheet edge to edge: on a beveled theme they cover the
                // panel's raised edge, which a classic drop-down list doesn't have.
                if (i != *selectedIndex && !highlighted) {
                    colors.background = panel.backgroundColor;
                }

                // The item on the panel's rounded end has to carry that
                // rounding itself, or its highlight paints past the arc.
                Clay_CornerRadius itemRadius = CLAY__INIT(Clay_CornerRadius) CLAY__DEFAULT_STRUCT;
                if (i == 0) {
                    itemRadius.topLeft = itemRadius.topRight = dropdownRadius.topLeft;
                }
                if (i == itemCount - 1) {
                    itemRadius.bottomLeft = itemRadius.bottomRight = dropdownRadius.bottomLeft;
                }

                CLAY(itemId, {
                    .layout = {
                        .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
                        .padding = CLAY_PADDING_ALL(ctx->theme.spacing.sm),
                        .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
                    },
                    .backgroundColor = colors.background,
                    .cornerRadius = itemRadius,
                    .transition = ClayWidgets__ColorTransition(ctx),
                }) {
                    ClayWidgets__TextLine(ctx, items[i], colors.text);
                }
            }

            ClayWidgets_ScrollBar(ctx, dropdownId);
            ClayWidgets__EndPopupPanel(ctx);
        }
    }

    return initial != *selectedIndex;
}

#endif

#endif
