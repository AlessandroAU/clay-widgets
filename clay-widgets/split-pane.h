#ifndef CLAY_WIDGETS_SPLIT_PANE_H
#define CLAY_WIDGETS_SPLIT_PANE_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before split-pane.h"
#endif

typedef struct ClayWidgets_SplitOptions { Clay_Sizing sizing; bool vertical; float minFirst, minSecond; } ClayWidgets_SplitOptions;
// Begin opens pane one; Next closes it and opens pane two; End closes the pair.
// ratio is the fraction of the container occupied by pane one. IDs must be stable.
// Call Next and End only when Begin returns true.
bool ClayWidgets_BeginSplit(ClayWidgets_Context *ctx, Clay_ElementId id, float *ratio, ClayWidgets_SplitOptions options);
void ClayWidgets_NextSplit(ClayWidgets_Context *ctx);
void ClayWidgets_EndSplit(ClayWidgets_Context *ctx);
typedef struct ClayWidgets_ResizableOptions { float minWidth, minHeight, maxWidth, maxHeight; } ClayWidgets_ResizableOptions;
bool ClayWidgets_BeginResizablePanel(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_Dimensions *size, ClayWidgets_ResizableOptions options);
void ClayWidgets_EndResizablePanel(ClayWidgets_Context *ctx);

// A standalone handle. The caller owns layout of both sides. Positive units
// grow toward the right/bottom, negative units resize the trailing pane.
typedef struct ClayWidgets_DividerOptions {
    float minValue, maxValue, unitsPerPixel, keyStep;
    float thickness, gripLength;
    bool horizontal, resetOnRightClick;
    float resetValue;
    Clay_FloatingElementConfig floating;
} ClayWidgets_DividerOptions;
bool ClayWidgets_Divider(ClayWidgets_Context *ctx, Clay_ElementId id, float *value, ClayWidgets_DividerOptions options);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

typedef struct ClayWidgets__DividerDrag { float start, value; } ClayWidgets__DividerDrag;

bool ClayWidgets_Divider(ClayWidgets_Context *ctx, Clay_ElementId id, float *value, ClayWidgets_DividerOptions options) {
    if (!ctx || !value) return false;
    bool over = ClayWidgets_Hovered(ctx, id);
    bool focused = ClayWidgets_RegisterNavigation(ctx, id, over);
    bool horizontal = options.horizontal;
    float pointer = horizontal ? ctx->input.mouseY : ctx->input.mouseX;
    float scale = options.unitsPerPixel ? options.unitsPerPixel : 1.0f;
    float step = (options.keyStep > 0 ? options.keyStep : fabsf(scale) * 10) * (scale < 0 ? -1 : 1);
    float lo = options.minValue, hi = fmaxf(lo, options.maxValue);
    float next = isfinite(*value) ? *value : lo;
    ClayWidgets__DividerDrag *drag = (ClayWidgets__DividerDrag *)ClayWidgets_GetState(ctx, id.id, sizeof(*drag));
    if (drag && over && ctx->input.pointerPressed) {
        ClayWidgets_CapturePointer(ctx, id);
        drag->start = pointer;
        drag->value = ClayWidgets__Clamp(next, lo, hi);
    }
    bool held = drag && ClayWidgets_IsDragging(ctx, id);
    if (held) next = drag->value + (pointer - drag->start) * scale;
    if (over || held) ClayWidgets_SetCursor(ctx, horizontal ? CLAY_WIDGETS_CURSOR_RESIZE_Y : CLAY_WIDGETS_CURSOR_RESIZE_X);
    if (focused) {
        if (horizontal ? ctx->input.keyUp : ctx->input.keyLeft) next -= step;
        if (horizontal ? ctx->input.keyDown : ctx->input.keyRight) next += step;
        if (ctx->input.keyHome) next = scale > 0 ? lo : hi;
        if (ctx->input.keyEnd) next = scale > 0 ? hi : lo;
    }
    if (over && options.resetOnRightClick && ctx->input.pointerRightPressed) next = options.resetValue;
    next = ClayWidgets__Clamp(next, lo, hi);
    float width = options.thickness > 0 ? options.thickness : 8;
    float length = options.gripLength > 0 ? options.gripLength : 36;
    CLAY(id, {
        .layout = {
            .sizing = { .width = horizontal ? CLAY_SIZING_GROW(0) : CLAY_SIZING_FIXED(width),
                        .height = horizontal ? CLAY_SIZING_FIXED(width) : CLAY_SIZING_GROW(0) },
            .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER },
        },
        .floating = options.floating,
    }) {
        CLAY_AUTO_ID({
            .layout = { .sizing = { .width = CLAY_SIZING_FIXED(horizontal ? length : 2),
                                    .height = CLAY_SIZING_FIXED(horizontal ? 2 : length) } },
            .backgroundColor = focused ? ctx->theme.focusRingColor
                : (over || held ? ctx->theme.accentColor : ctx->theme.borderColor),
        }) {}
    }
    if (ctx->disabledDepth || next == *value) return false;
    *value = next;
    return true;
}

bool ClayWidgets_BeginSplit(ClayWidgets_Context *ctx, Clay_ElementId id, float *ratio, ClayWidgets_SplitOptions options) {
    if (!ctx || !ratio || ctx->splitDepth >= CLAY_WIDGETS_MAX_SPLIT_NESTING) return false;
    // Remembered for NextSplit, which draws the divider between the panes.
    ctx->splits[ctx->splitDepth].id = id.id;
    ctx->splits[ctx->splitDepth].vertical = options.vertical;
    ctx->splitDepth++;
    Clay_ElementId divider = ClayWidgets__ChildId(id, CLAY_STRING("SplitDivider"),0);
    Clay_ElementData box = Clay_GetElementData(id);
    float extent = options.vertical ? box.boundingBox.height : box.boundingBox.width;
    float low = extent > 6 ? options.minFirst / extent : 0.05f;
    float high = extent > 6 ? 1 - (options.minSecond + 6) / extent : 0.95f;
    low = ClayWidgets__Clamp(low,0,1); high = ClayWidgets__Clamp(high,low,1);
    if (!isfinite(*ratio)) *ratio = 0.5f;
    bool over = ClayWidgets_Hovered(ctx, divider);
    bool focused = ClayWidgets_RegisterNavigation(ctx, divider, over);
    if (ctx->input.pointerPressed && over) ClayWidgets__CapturePointer(ctx, divider.id);
    if (!ctx->disabledDepth && ctx->activeId == divider.id && ctx->input.pointerDown && extent > 6) {
        *ratio = ((options.vertical ? ctx->input.mouseY - box.boundingBox.y : ctx->input.mouseX - box.boundingBox.x) - 3) / extent;
    }
    if (focused) {
        if (ctx->input.keyLeft || ctx->input.keyUp) *ratio -= 0.02f;
        if (ctx->input.keyRight || ctx->input.keyDown) *ratio += 0.02f;
        if (ctx->input.keyHome) *ratio = low;
        if (ctx->input.keyEnd) *ratio = high;
    }
    *ratio = ClayWidgets__Clamp(*ratio,low,high);
    if (over || ctx->activeId == divider.id) ClayWidgets_SetCursor(ctx, options.vertical ? CLAY_WIDGETS_CURSOR_RESIZE_Y : CLAY_WIDGETS_CURSOR_RESIZE_X);
    ClayWidgets__BeginElement(id, CLAY__INIT(Clay_ElementDeclaration) { .layout = { .sizing = options.sizing,
        .layoutDirection = options.vertical ? CLAY_TOP_TO_BOTTOM : CLAY_LEFT_TO_RIGHT } });
    ClayWidgets__BeginElement(ClayWidgets__ChildId(id,CLAY_STRING("FirstPane"),0), CLAY__INIT(Clay_ElementDeclaration) { .layout = {
        .sizing = { .width = options.vertical ? CLAY_SIZING_GROW(0) : CLAY_SIZING_PERCENT(*ratio),
            .height = options.vertical ? CLAY_SIZING_PERCENT(*ratio) : CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM },
        .clip = { .horizontal = true, .vertical = true } });
    return true;
}
void ClayWidgets_NextSplit(ClayWidgets_Context *ctx) {
    if (!ctx || ctx->splitDepth <= 0) return;
    Clay_ElementId id = CLAY__INIT(Clay_ElementId) CLAY__DEFAULT_STRUCT;
    id.id = ctx->splits[ctx->splitDepth - 1].id;
    bool vertical = ctx->splits[ctx->splitDepth - 1].vertical;
    ClayWidgets__EndElement();
    Clay_ElementId divider = ClayWidgets__ChildId(id,CLAY_STRING("SplitDivider"),0);
    // Classic split bars are raised control face, not a drawn line.
    bool beveled = ClayWidgets__IsBeveled(ctx);
    ClayWidgets_SetEdge(ctx, divider, CLAY_WIDGETS_EDGE_RAISED_THIN);
    CLAY(divider, { .layout = { .sizing = {
        .width = vertical ? CLAY_SIZING_GROW(0) : CLAY_SIZING_FIXED(6),
        .height = vertical ? CLAY_SIZING_FIXED(6) : CLAY_SIZING_GROW(0) } },
        .backgroundColor = ctx->focusedId == divider.id ? ctx->theme.focusRingColor
            : (beveled ? ctx->theme.surfaceAltColor : ctx->theme.borderColor) }) {}
    ClayWidgets__BeginElement(ClayWidgets__ChildId(id,CLAY_STRING("SecondPane"),0), CLAY__INIT(Clay_ElementDeclaration) { .layout = {
        .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_GROW(0) }, .layoutDirection = CLAY_TOP_TO_BOTTOM },
        .clip = { .horizontal = true, .vertical = true } });
}
void ClayWidgets_EndSplit(ClayWidgets_Context *ctx) {
    if (!ctx || ctx->splitDepth <= 0) return;
    ctx->splitDepth--;
    ClayWidgets__EndElement();
    ClayWidgets__EndElement();
}

typedef struct ClayWidgets__ResizeState { float x,y,w,h; } ClayWidgets__ResizeState;
bool ClayWidgets_BeginResizablePanel(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_Dimensions *size, ClayWidgets_ResizableOptions options) {
    if (!ctx || !size) return false;
    Clay_ElementId handle = ClayWidgets__ChildId(id,CLAY_STRING("PanelResize"),0);
    ClayWidgets__ResizeState *state = (ClayWidgets__ResizeState *)ClayWidgets_GetState(ctx,handle.id,sizeof(ClayWidgets__ResizeState));
    bool over = ClayWidgets_Hovered(ctx, handle);
    bool focused = ClayWidgets_RegisterNavigation(ctx,handle,over);
    if (over) ClayWidgets_SetCursor(ctx,CLAY_WIDGETS_CURSOR_RESIZE_XY);
    if (state && ctx->input.pointerPressed && over) {
        ClayWidgets__CapturePointer(ctx, handle.id); state->x=ctx->input.mouseX; state->y=ctx->input.mouseY; state->w=size->width; state->h=size->height;
    }
    if (state && !ctx->disabledDepth && ctx->activeId==handle.id && ctx->input.pointerDown) {
        size->width=state->w+ctx->input.mouseX-state->x; size->height=state->h+ctx->input.mouseY-state->y;
        ClayWidgets_SetCursor(ctx,CLAY_WIDGETS_CURSOR_RESIZE_XY);
    }
    if (focused) {
        if (ctx->input.keyLeft) size->width-=10;
        if (ctx->input.keyRight) size->width+=10;
        if (ctx->input.keyUp) size->height-=10;
        if (ctx->input.keyDown) size->height+=10;
    }
    float minW=fmaxf(24,options.minWidth), minH=fmaxf(24,options.minHeight);
    size->width=ClayWidgets__Clamp(isfinite(size->width)?size->width:minW,minW,fmaxf(minW,options.maxWidth>0?options.maxWidth:ctx->layoutDimensions.width));
    size->height=ClayWidgets__Clamp(isfinite(size->height)?size->height:minH,minH,fmaxf(minH,options.maxHeight>0?options.maxHeight:ctx->layoutDimensions.height));
    ClayWidgets__BeginElement(id,CLAY__INIT(Clay_ElementDeclaration) { .layout = {
        .sizing = { .width = CLAY_SIZING_FIXED(size->width), .height = CLAY_SIZING_FIXED(size->height) },
        .padding = { .right=14,.bottom=14 }, .layoutDirection=CLAY_TOP_TO_BOTTOM },
        .backgroundColor=ctx->theme.surfaceAltColor, .clip={.horizontal=true,.vertical=true} });
    ClayWidgets_SetEdge(ctx, handle, CLAY_WIDGETS_EDGE_RAISED);
    CLAY(handle,{ .layout={ .sizing={.width=CLAY_SIZING_FIXED(14),.height=CLAY_SIZING_FIXED(14)} },
        .backgroundColor=ClayWidgets__IsBeveled(ctx) ? ctx->theme.surfaceAltColor : ctx->theme.borderColor,
        .floating={ .parentId=id.id,.zIndex=ClayWidgets__OverlayZ(ctx,20),
            .attachPoints={.element=CLAY_ATTACH_POINT_RIGHT_BOTTOM,.parent=CLAY_ATTACH_POINT_RIGHT_BOTTOM},
            .attachTo=CLAY_ATTACH_TO_ELEMENT_WITH_ID,.clipTo=CLAY_CLIP_TO_ATTACHED_PARENT } }) {}
    return true;
}
void ClayWidgets_EndResizablePanel(ClayWidgets_Context *ctx) { if (ctx) ClayWidgets__EndElement(); }
#endif
#endif
