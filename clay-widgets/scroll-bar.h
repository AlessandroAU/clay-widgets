#ifndef CLAY_WIDGETS_SCROLL_BAR_H
#define CLAY_WIDGETS_SCROLL_BAR_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before scroll-bar.h"
#endif

void ClayWidgets_ScrollBar(
    ClayWidgets_Context *ctx,
    Clay_ElementId scrollContainerId
);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

static void ClayWidgets__ScrollBarAt(
    ClayWidgets_Context *ctx,
    Clay_ElementId scrollContainerId,
    float offsetX,
    bool tableColumn
);

// Where the pointer and the scroll position were when a thumb drag started,
// kept per thumb in the state pool for the duration of the drag.
typedef struct ClayWidgets__ScrollBarDragState {
    float startMouseY;
    float startScrollY;
} ClayWidgets__ScrollBarDragState;

void ClayWidgets_ScrollBar(
    ClayWidgets_Context *ctx,
    Clay_ElementId scrollContainerId
) {
    ClayWidgets__ScrollBarAt(ctx, scrollContainerId, 3.0f, false);
}

static void ClayWidgets__ScrollArrow(ClayWidgets_Context *ctx, Clay_ElementId id, bool down, float height,
    Clay_ScrollContainerData scrollData, float scrollableHeight) {
    bool over = ClayWidgets__Hovered(ctx, id);
    ClayWidgets__KeepPointerCapture(ctx, id);
    if (over && ctx->input.pointerPressed) ClayWidgets__CapturePointer(ctx, id.id);
    bool held = over && ctx->activeId == id.id && ctx->input.pointerDown;
    if (held) {
        // Move on press, then repeat after the initial hold delay.
        float *delay = (float *)ClayWidgets_GetState(ctx, id.id, sizeof(float));
        bool step = ctx->input.pointerPressed;
        if (delay) {
            if (step) *delay = 0.4f;
            else if ((*delay -= ctx->input.deltaTime) <= 0) { step = true; *delay = 0.06f; }
        }
        if (step) {
            float delta = (down ? -1.0f : 1.0f) * ctx->theme.fontSizeBody;
            scrollData.scrollPosition->y = ClayWidgets__Clamp(scrollData.scrollPosition->y + delta, -scrollableHeight, 0);
        }
    }
    ClayWidgets__ConsumeClick(ctx, over && ctx->releasedActiveId == id.id);
    ClayWidgets_SetEdge(ctx, id, held ? CLAY_WIDGETS_EDGE_SUNKEN : CLAY_WIDGETS_EDGE_RAISED);
    CLAY(id, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(height) },
            .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER },
        },
        .backgroundColor = ctx->theme.surfaceAltColor,
    }) {
        ClayWidgets__Arrow(ctx->theme.textColor, down);
    }
}

static void ClayWidgets__ScrollBarAt(
    ClayWidgets_Context *ctx,
    Clay_ElementId scrollContainerId,
    float offsetX,
    bool tableColumn
) {
    if (!ctx) {
        return;
    }

    Clay_ScrollContainerData scrollData = Clay_GetScrollContainerData(scrollContainerId);
    if (!scrollData.found || !scrollData.scrollPosition) {
        return;
    }

    float containerHeight = scrollData.scrollContainerDimensions.height;
    float contentHeight = scrollData.contentDimensions.height;

    if (containerHeight <= 0.0f || contentHeight <= 0.0f) {
        return;
    }

    float scrollableHeight = contentHeight - containerHeight;
    if (scrollableHeight <= 0.0f) {
        return;
    }

    bool classic = ClayWidgets__IsBeveled(ctx);
    const float trackWidth = (float)ClayWidgets__ScrollBarWidth(ctx) + (tableColumn && !classic ? 4 : 0);
    const float trackPadding = classic ? 0.0f : 1.0f;
    float arrowHeight = classic && containerHeight >= 2 * trackWidth + 10 ? trackWidth : 0;
    float trackInnerHeight = containerHeight - (trackPadding + arrowHeight) * 2.0f;
    if (trackInnerHeight <= 1.0f) {
        return;
    }

    float scrollProgress = ClayWidgets__Clamp((-scrollData.scrollPosition->y) / scrollableHeight, 0.0f, 1.0f);
    float scrollBarHeight = (containerHeight / contentHeight) * trackInnerHeight;
    scrollBarHeight = ClayWidgets__Clamp(scrollBarHeight, 10.0f, trackInnerHeight);
    float thumbTravel = trackInnerHeight - scrollBarHeight;
    float scrollBarY = scrollProgress * thumbTravel;

    Clay_ElementId scrollBarTrackId = ClayWidgets__ChildId(scrollContainerId, CLAY_STRING("ClayWidgetsScrollBarTrack"), 0);
    Clay_ElementId scrollBarId = ClayWidgets__ChildId(scrollContainerId, CLAY_STRING("ClayWidgetsScrollBarThumb"), 0);
    ClayWidgets__RegisterScrollbarWheel(ctx, scrollBarTrackId, scrollContainerId);
    ClayWidgets__KeepPointerCapture(ctx, scrollBarId);
    bool overThumb = Clay_PointerOver(scrollBarId);
    // Keep the pointer cursor for the whole drag, even when the pointer
    // wanders off the thumb mid-drag.
    if (overThumb || ctx->activeId == scrollBarId.id) {
        ClayWidgets__SetCursor(ctx, CLAY_WIDGETS_CURSOR_POINTER);
    }

    // Drag state lives in the per-widget pool, claimed only while this thumb
    // is pressed or being dragged so idle scrollbars don't occupy slots. A
    // NULL from an exhausted pool just means the thumb can't drag this frame.
    ClayWidgets__ScrollBarDragState *drag = NULL;
    if ((ctx->input.pointerPressed && overThumb) || ctx->activeId == scrollBarId.id) {
        drag = (ClayWidgets__ScrollBarDragState *)ClayWidgets_GetState(ctx, scrollBarId.id, (int32_t)sizeof(*drag));
    }

    if (ctx->input.pointerPressed && overThumb && drag) {
        ClayWidgets__CapturePointer(ctx, scrollBarId.id);
        drag->startMouseY = ctx->input.mouseY;
        drag->startScrollY = scrollData.scrollPosition->y;
    }

    bool draggingThumb = drag
        && ctx->input.pointerDown
        && ctx->activeId == scrollBarId.id;

    if (draggingThumb) {
        if (thumbTravel > 0.0f) {
            float mouseDeltaY = ctx->input.mouseY - drag->startMouseY;
            float newScrollY = drag->startScrollY - (mouseDeltaY / thumbTravel) * scrollableHeight;
            scrollData.scrollPosition->y = ClayWidgets__Clamp(newScrollY, -scrollableHeight, 0.0f);

            scrollProgress = ClayWidgets__Clamp((-scrollData.scrollPosition->y) / scrollableHeight, 0.0f, 1.0f);
            scrollBarY = scrollProgress * thumbTravel;
        }
    }

    if (ctx->input.pointerReleased && ctx->activeId == scrollBarId.id) {
        ctx->activeId = 0;
    }

    CLAY(scrollBarTrackId, {
        .layout = {
            .sizing = {
                .width = CLAY_SIZING_FIXED(trackWidth),
                .height = CLAY_SIZING_FIXED(containerHeight),
            },
            .padding = { .left = (uint16_t)(classic ? 0 : tableColumn ? 3 : 1), .right = (uint16_t)(classic ? 0 : tableColumn ? 3 : 1),
                .top = (uint16_t)trackPadding, .bottom = (uint16_t)trackPadding },
            .childGap = 0,
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
        },
        // Halfway between the control face and the field white: on a flat theme
        // the two are the same color and this is a no-op, on the classic theme
        // it lands on the pale trough a Windows scroll bar runs in.
        .backgroundColor = ClayWidgets__MixColor(ctx->theme.surfaceAltColor, ctx->theme.fieldColor, 0.5f),
        .cornerRadius = CLAY_CORNER_RADIUS(tableColumn || ctx->theme.radiusSm == 0 ? 0.0f : 4.0f),
        .floating = {
            .offset = { .x = offsetX, .y = 0.0f },
            .parentId = scrollContainerId.id,
            .zIndex = ClayWidgets__OverlayZ(ctx, 20),
            .attachPoints = {
                .element = CLAY_ATTACH_POINT_RIGHT_TOP,
                .parent = CLAY_ATTACH_POINT_RIGHT_TOP,
            },
            .attachTo = CLAY_ATTACH_TO_ELEMENT_WITH_ID,
            // Clip to whatever clips the scroll container itself, so a
            // scrollbar on a widget nested inside a scroll panel (e.g. a text
            // area) is cut at the panel edge along with its widget instead of
            // floating over the elements outside. For a top-level panel the
            // container has no enclosing clip and this is a no-op.
            .clipTo = CLAY_CLIP_TO_ATTACHED_PARENT,
        },
        .border = ClayWidgets__EdgeBorder(ctx, ctx->theme.borderColor, CLAY__INIT(Clay_BorderWidth) {
            // The table gutter owns the shared left edge.
            (uint16_t)(tableColumn ? 0 : 1), (uint16_t)(tableColumn ? 0 : 1),
            1, (uint16_t)(tableColumn ? 0 : 1), 0 }),
    }) {
        if (arrowHeight > 0) {
            ClayWidgets__ScrollArrow(ctx, ClayWidgets__ChildId(scrollBarTrackId, CLAY_STRING("Arrow"), 0),
                false, arrowHeight, scrollData, scrollableHeight);
        }
        if (scrollBarY > 0.0f) {
            CLAY_AUTO_ID({
                .layout = {
                    .sizing = {
                        .width = CLAY_SIZING_GROW(0),
                        .height = CLAY_SIZING_FIXED(scrollBarY),
                    },
                },
            }) {}
        }

        ClayWidgets_SetEdge(ctx, scrollBarId, CLAY_WIDGETS_EDGE_RAISED);
        CLAY(scrollBarId, {
            .layout = {
                .sizing = {
                    .width = CLAY_SIZING_GROW(0),
                    .height = CLAY_SIZING_FIXED(scrollBarHeight),
                },
            },
            // A classic thumb is a raised control-face block that doesn't change
            // color; a flat theme tints it instead, since it has no edge to show.
            .backgroundColor = ClayWidgets__IsBeveled(ctx)
                ? ctx->theme.surfaceAltColor
                : (draggingThumb ? ctx->theme.accentColor : (overThumb ? ctx->theme.accentMutedColor : ctx->theme.borderColor)),
            .cornerRadius = CLAY_CORNER_RADIUS(ctx->theme.radiusSm > 0 ? 3.0f : 0.0f),
        }) {}
        if (arrowHeight > 0) {
            CLAY_AUTO_ID({ .layout = { .sizing = { .height = CLAY_SIZING_GROW(0) } } }) {}
            ClayWidgets__ScrollArrow(ctx, ClayWidgets__ChildId(scrollBarTrackId, CLAY_STRING("Arrow"), 1),
                true, arrowHeight, scrollData, scrollableHeight);
        }
    }
}

#endif

#endif
