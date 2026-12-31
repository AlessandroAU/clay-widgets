#ifndef CLAY_WIDGETS_VIRTUAL_ROWS_H
#define CLAY_WIDGETS_VIRTUAL_ROWS_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before virtual-rows.h"
#endif

// A scroll panel of arbitrary interactive rows. Supply count zeroed entries
// for measured rows, or NULL to use the exact fixed rowHeight. Cache storage
// belongs to this list and must persist across frames. Do not mutate the
// collection until the function returns.
typedef struct ClayWidgets_RowMeasure {
    float height, bottom;
} ClayWidgets_RowMeasure;
typedef void (*ClayWidgets_DrawRowFunction)(ClayWidgets_Context *ctx, int32_t index, void *data);
typedef struct ClayWidgets_VirtualRowsOptions {
    ClayWidgets_ScrollPanelOptions panel;
    float rowHeight;
    bool reveal;
    int32_t revealIndex;
    bool invalidate;
} ClayWidgets_VirtualRowsOptions;

void ClayWidgets_VirtualRows(ClayWidgets_Context *ctx, Clay_ElementId id, int32_t count,
    ClayWidgets_RowMeasure *cache, ClayWidgets_DrawRowFunction draw, void *data,
    ClayWidgets_VirtualRowsOptions options);

#ifdef CLAY_WIDGETS_IMPLEMENTATION
typedef struct ClayWidgets__RowsState {
    int32_t count, first, end, pendingReveal;
    float width, gap, estimate;
    uint32_t frame;
} ClayWidgets__RowsState;

static float ClayWidgets__RowsHeight(const ClayWidgets_RowMeasure *cache, int32_t count, float height, float gap) {
    if (count <= 0) return 0;
    return cache ? cache[count - 1].bottom : count * (height + gap) - gap;
}

void ClayWidgets_VirtualRows(ClayWidgets_Context *ctx, Clay_ElementId id, int32_t count,
    ClayWidgets_RowMeasure *cache, ClayWidgets_DrawRowFunction draw, void *data,
    ClayWidgets_VirtualRowsOptions options) {
    if (!ctx || !draw || count < 0) return;
    Clay_ElementId content = ClayWidgets__ScrollPanelContentId(id);
    Clay_ScrollContainerData scroll = Clay_GetScrollContainerData(content);
    float width = scroll.scrollContainerDimensions.width;
    float viewport = scroll.scrollContainerDimensions.height;
    float height = options.rowHeight > 0 ? options.rowHeight : ClayWidgets__FieldHeight(ctx);
    float gap = options.panel.childGap ? options.panel.childGap : ctx->theme.spacing.md;
    float offset = scroll.scrollPosition ? -scroll.scrollPosition->y : 0;
    ClayWidgets__RowsState *state = (ClayWidgets__RowsState *)ClayWidgets_GetState(ctx, id.id, sizeof(*state));
    bool atEnd = offset > 0 && fabsf(offset + viewport - scroll.contentDimensions.height) < 1;
    if (cache && count) {
        bool reset = !state || state->count != count || state->width != width || state->gap != gap
            || state->estimate != height || options.invalidate || cache[0].height <= 0;
        int32_t dirty = count;
        if (reset) {
            for (int32_t i = 0; i < count; ++i) cache[i].height = height;
            dirty = 0;
        } else if (ctx->animFrame - state->frame == 1) {
            // The content Clay just measured can be taller than the layout
            // we used when positioning the thumb at the end of the list.
            atEnd |= offset > 0 && fabsf(offset + viewport - cache[count - 1].bottom) < 1;
            // Only query boxes we actually emitted last frame. Updating the
            // cumulative offsets is needed only when a measurement changes.
            for (int32_t i = state->first; i < state->end; ++i) {
                Clay_ElementData row = Clay_GetElementData(ClayWidgets__ChildId(id, CLAY_STRING("RowBox"), i));
                if (row.found && row.boundingBox.height > 0 && row.boundingBox.height != cache[i].height) {
                    cache[i].height = row.boundingBox.height;
                    if (i < dirty) dirty = i;
                }
            }
        }
        for (int32_t i = dirty; i < count; ++i) {
            cache[i].bottom = (i ? cache[i-1].bottom + gap : 0) + cache[i].height;
        }
    }
    float total = ClayWidgets__RowsHeight(cache, count, height, gap);
    // A list first declared this frame has no scroll container yet. Retain
    // a one-shot reveal until its viewport is known.
    int32_t reveal = options.reveal ? options.revealIndex : -1;
    if (!options.reveal && state && ctx->animFrame - state->frame == 1)
        reveal = state->pendingReveal - 1;
    if (reveal < 0 || reveal >= count) reveal = -1;
    int32_t pending = (viewport <= 0 || !scroll.scrollPosition) ? reveal + 1 : 0;
    if (viewport <= 0) viewport = ctx->layoutDimensions.height;
    if (atEnd) offset = total - viewport;
    if (!pending && reveal >= 0) {
        int32_t i = reveal;
        float bottom = ClayWidgets__RowsHeight(cache, i + 1, height, gap);
        float top = bottom - (cache ? cache[i].height : height);
        if (top < offset) offset = top;
        else if (bottom > offset + viewport) offset = bottom - viewport;
    }
    offset = ClayWidgets__Clamp(offset, 0, fmaxf(0, total - viewport));
    if (scroll.scrollPosition) scroll.scrollPosition->y = -offset;

    // First row crossing the viewport, plus one extra row at each edge.
    int32_t lo = 0, hi = count;
    while (lo < hi) {
        int32_t mid = lo + (hi - lo) / 2;
        if (ClayWidgets__RowsHeight(cache, mid + 1, height, gap) <= offset) lo = mid + 1;
        else hi = mid;
    }
    int32_t first = lo > 0 ? lo - 1 : 0, end = lo;
    while (end < count && ClayWidgets__RowsHeight(cache, end, height, gap) < offset + viewport) ++end;
    if (end < count) ++end;
    if (state) *state = CLAY__INIT(ClayWidgets__RowsState){ count, first, end, pending, width, gap, height, ctx->animFrame };

    ClayWidgets_BeginScrollPanel(ctx, id, options.panel);
    // Spacers count as children. The scroll panel supplies the adjacent gaps.
    ClayWidgets__Spacer(ClayWidgets__RowsHeight(cache, first, height, gap));
    for (int32_t i = first; i < end; ++i) {
        CLAY(ClayWidgets__ChildId(id, CLAY_STRING("RowBox"), i), {
            .layout = {
                .sizing = { .width = CLAY_SIZING_GROW(0),
                            .height = cache ? CLAY_SIZING_FIT(0) : CLAY_SIZING_FIXED(height) },
                .layoutDirection = CLAY_TOP_TO_BOTTOM,
            }
        }) {
            draw(ctx, i, data);
        }
    }
    if (end < count) ClayWidgets__Spacer(total - ClayWidgets__RowsHeight(cache, end, height, gap) - gap);
    ClayWidgets_EndScrollPanel(ctx);
}
#endif

#endif
