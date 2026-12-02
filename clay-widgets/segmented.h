#ifndef CLAY_WIDGETS_SEGMENTED_H
#define CLAY_WIDGETS_SEGMENTED_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before segmented.h"
#endif

// A segmented control: a row of joined cells sharing one border, of which
// exactly one is selected - a radio group that reads as a single toolbar
// control. Click a cell to select it; when focused, Left/Right step the
// selection and Home/End jump to the ends. `*selectedIndex` is the
// caller-owned selection (0..count-1).
// Returns true on the frame the selection changes.
//
//   static const Clay_String views[] = { CLAY_STRING("List"), CLAY_STRING("Grid") };
//   ClayWidgets_Segmented(&ui, CLAY_ID("ViewMode"), views, 2, &viewMode);
bool ClayWidgets_Segmented(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    const Clay_String *segments,
    int32_t segmentCount,
    int32_t *selectedIndex
);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

bool ClayWidgets_Segmented(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    const Clay_String *segments,
    int32_t segmentCount,
    int32_t *selectedIndex
) {
    if (!ctx || !segments || segmentCount <= 0 || !selectedIndex) {
        return false;
    }

    bool focused = ClayWidgets__RegisterFocusable(ctx, id, ClayWidgets__Hovered(ctx, id));
    int32_t initial = *selectedIndex;
    if (focused) {
        ClayWidgets__NavigateIndex(ctx, id.id, segmentCount, selectedIndex, CLAY_WIDGETS__NAV_HORIZONTAL, NULL, NULL);
    }

    // Resolve clicks before layout so the new selection paints this frame.
    for (int32_t i = 0; i < segmentCount; i++) {
        if (ClayWidgets__InteractRow(ctx, ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsSegment"), i)).clicked) {
            *selectedIndex = i;
        }
    }
    bool changed = initial != *selectedIndex;

    float r = (float)ctx->theme.radiusMd;

    CLAY(id, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
            .childGap = 0,
            .layoutDirection = CLAY_LEFT_TO_RIGHT,
        },
        .cornerRadius = CLAY_CORNER_RADIUS(r),
        .border = ClayWidgets__Border(ctx, focused ? ctx->theme.focusRingColor : ctx->theme.borderColor),
    }) {
        for (int32_t i = 0; i < segmentCount; i++) {
            Clay_ElementId cellId = ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsSegment"), i);
            bool cellOver = ClayWidgets__Hovered(ctx, cellId);
            bool selected = (i == *selectedIndex);

            // Classic segments are a row of toolbar buttons: the chosen one is
            // pushed in and keeps the control face, rather than filling with the
            // accent color the way the flat themes mark it.
            ClayWidgets__RowColors colors = { ctx->theme.surfaceAltColor, ctx->theme.textColor };
            if (selected) {
                colors = ClayWidgets__ToggledColors(ctx);
            } else if (cellOver) {
                colors.background = ctx->theme.hoverColor;
            }
            ClayWidgets_SetEdge(ctx, cellId, selected ? CLAY_WIDGETS_EDGE_SUNKEN : CLAY_WIDGETS_EDGE_RAISED);
            if (focused && selected) {
                ClayWidgets__FocusRect(ctx, cellId);
            }

            // Round only the outer corners of the two end cells so the group's
            // fill matches the rounded outer border; dividers sit between cells.
            Clay_CornerRadius cr = { 0.0f, 0.0f, 0.0f, 0.0f };
            if (i == 0) { cr.topLeft = r; cr.bottomLeft = r; }
            if (i == segmentCount - 1) { cr.topRight = r; cr.bottomRight = r; }

            CLAY(cellId, {
                .layout = {
                    .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
                    .padding = {
                        .left = ctx->theme.spacing.md,
                        .right = ctx->theme.spacing.md,
                        .top = ctx->theme.spacing.sm,
                        .bottom = ctx->theme.spacing.sm,
                    },
                    .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER },
                },
                .backgroundColor = colors.background,
                .cornerRadius = cr,
                .border = ClayWidgets__EdgeBorder(ctx, ctx->theme.borderColor,
                    CLAY__INIT(Clay_BorderWidth) { (uint16_t)(i > 0 ? 1 : 0), 0, 0, 0, 0 }),
                .transition = ClayWidgets__ColorTransition(ctx),
            }) {
                CLAY_TEXT(segments[i], {
                    .textColor = colors.text,
                    .fontId = ctx->theme.fontBody,
                    .fontSize = ctx->theme.fontSizeBody,
                    .wrapMode = CLAY_TEXT_WRAP_NONE,
                    .textAlignment = CLAY_TEXT_ALIGN_CENTER,
                });
            }
        }
    }

    return changed;
}

#endif

#endif
