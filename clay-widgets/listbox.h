#ifndef CLAY_WIDGETS_LISTBOX_H
#define CLAY_WIDGETS_LISTBOX_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before listbox.h"
#endif

// A single-select list box: a bordered surface listing `items`, one selectable
// row each. Clicking a row selects it; when the list is focused, Up/Down move
// the selection. `*selectedIndex` is the caller-owned selection (use -1 for
// "nothing selected"). Returns true on the frame the selection changes.
//
//   static const Clay_String fruits[] = { CLAY_STRING("Apple"), CLAY_STRING("Pear") };
//   ClayWidgets_ListBox(&ui, CLAY_ID("Fruit"), fruits, 2, &selectedFruit);
//
// All rows are rendered (the list grows to fit its content); wrap it in a
// scroll panel if you need a fixed height with many items.
bool ClayWidgets_ListBox(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    const Clay_String *items,
    int32_t itemCount,
    int32_t *selectedIndex
);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

bool ClayWidgets_ListBox(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    const Clay_String *items,
    int32_t itemCount,
    int32_t *selectedIndex
) {
    if (!ctx || !items || itemCount <= 0 || !selectedIndex) {
        return false;
    }

    bool focused = ClayWidgets__RegisterFocusable(ctx, id, ClayWidgets__Hovered(ctx, id));
    int32_t initial = *selectedIndex;
    *selectedIndex = ClayWidgets__MaxI32(-1, ClayWidgets__MinI32(*selectedIndex, itemCount - 1));

    if (focused) {
        ClayWidgets__NavigateIndex(ctx, id.id, itemCount, selectedIndex, 0, ClayWidgets__ArrayItemText, (void *)items);
    }
    if (initial != *selectedIndex) {
        ClayWidgets__Reveal(ctx, ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsListBoxItem"), *selectedIndex));
    }

    // Resolve row clicks before laying out so the new selection paints this frame.
    for (int32_t i = 0; i < itemCount; i++) {
        if (ClayWidgets__InteractRow(ctx, ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsListBoxItem"), i)).clicked) {
            *selectedIndex = i;
        }
    }
    bool changed = initial != *selectedIndex;

    // The list is a white well like an entry field; its rows are the highlight
    // bar, so they lose the gap and rounding that separate them on flat themes.
    bool beveled = ClayWidgets__IsBeveled(ctx);
    ClayWidgets_SetEdge(ctx, id, CLAY_WIDGETS_EDGE_SUNKEN);

    CLAY(id, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
            .padding = CLAY_PADDING_ALL((uint16_t)(beveled ? 2 : ctx->theme.spacing.xs)),
            .childGap = (uint16_t)(beveled ? 0 : 2),
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
        },
        .backgroundColor = ctx->theme.fieldColor,
        .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusMd),
        .border = ClayWidgets__Border(ctx, focused ? ctx->theme.focusRingColor : ctx->theme.borderColor),
    }) {
        for (int32_t i = 0; i < itemCount; i++) {
            Clay_ElementId rowId = ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsListBoxItem"), i);
            ClayWidgets__RowColors colors = ClayWidgets__RowColorsFor(ctx, i == *selectedIndex, ClayWidgets__Hovered(ctx, rowId));

            // The first and last rows sit on the box's rounded corners; inset by
            // the box's own padding, the arc they have to follow is that much
            // tighter than the box's.
            float outer = (float)ctx->theme.radiusMd - (float)(beveled ? 2 : ctx->theme.spacing.xs);
            if (outer < (float)ctx->theme.radiusSm) {
                outer = (float)ctx->theme.radiusSm;
            }
            Clay_CornerRadius rowRadius = CLAY__INIT(Clay_CornerRadius) {
                (float)ctx->theme.radiusSm, (float)ctx->theme.radiusSm,
                (float)ctx->theme.radiusSm, (float)ctx->theme.radiusSm };
            if (i == 0) {
                rowRadius.topLeft = rowRadius.topRight = outer;
            }
            if (i == itemCount - 1) {
                rowRadius.bottomLeft = rowRadius.bottomRight = outer;
            }

            CLAY(rowId, {
                .layout = {
                    .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
                    .padding = {
                        .left = ctx->theme.spacing.sm,
                        .right = ctx->theme.spacing.sm,
                        .top = ctx->theme.spacing.sm,
                        .bottom = ctx->theme.spacing.sm,
                    },
                    .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
                },
                .backgroundColor = colors.background,
                .cornerRadius = rowRadius,
                .transition = ClayWidgets__ColorTransition(ctx),
            }) {
                ClayWidgets__TextLine(ctx, items[i], colors.text);
            }
        }
    }

    return changed;
}

#endif

#endif
