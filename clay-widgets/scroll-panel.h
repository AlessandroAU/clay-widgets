#ifndef CLAY_WIDGETS_SCROLL_PANEL_H
#define CLAY_WIDGETS_SCROLL_PANEL_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before scroll-panel.h"
#endif

// A scroll panel is a themed surface whose scrollable content is inset by a
// vertical fade margin (content clips before the panel's outer edge) and by a
// right-hand gutter (content never renders underneath the scrollbar). The
// scrollbar is emitted automatically. Usage:
//
//   ClayWidgets_BeginScrollPanel(ctx, id, options);
//   ... child widgets ...
//   ClayWidgets_EndScrollPanel(ctx);
//
// Note: scroll panels are not designed to be nested inside one another.
Clay_ElementId ClayWidgets_BeginScrollPanel(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    ClayWidgets_ScrollPanelOptions options
);
void ClayWidgets_EndScrollPanel(ClayWidgets_Context *ctx);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

static Clay_ElementId ClayWidgets__ScrollPanelContentId(Clay_ElementId id) {
    return ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsScrollPanelContent"), 0);
}

Clay_ElementId ClayWidgets_BeginScrollPanel(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    ClayWidgets_ScrollPanelOptions options
) {
    Clay_ElementId contentId = ClayWidgets__ScrollPanelContentId(id);
    if (!ctx) {
        return contentId;
    }

    // Record this panel's scroll container so clip widgets nested inside it (a
    // table, a text field) can forward a swallowed wheel back to it.
    ClayWidgets__PushScrollPanel(ctx, contentId);

    uint16_t fadeMargin = options.fadeMargin > 0 ? options.fadeMargin : ctx->theme.spacing.lg;
    uint16_t padding = options.padding > 0 ? options.padding : ctx->theme.spacing.md;
    uint16_t childGap = options.childGap > 0 ? options.childGap : ctx->theme.spacing.md;
    // Reserve room for the floating scrollbar (its width plus a small gap) so
    // scrollable content never sits underneath it.
    uint16_t scrollbarGutter = (uint16_t)(ClayWidgets__ScrollBarWidth(ctx) + ctx->theme.spacing.sm);

    // Outer surface: draws the background and provides the fade margin via padding.
    ClayWidgets__BeginElement(id, CLAY__INIT(Clay_ElementDeclaration) {
        .layout = {
            .sizing = { .width = options.width, .height = options.height },
            .padding = { .left = padding, .right = padding, .top = fadeMargin, .bottom = fadeMargin },
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
        },
        .backgroundColor = ctx->theme.surfaceAltColor,
        .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusMd),
    });

    // Inner clip element: this is the actual scroll container. Clay scissors to
    // this element's box, which is inset from the surface by the fade margin, so
    // content disappears before the panel edge. The scroll-aware Begin stamps
    // clip.childOffset from this element's own scroll offset after opening it.
    ClayWidgets__BeginScrollElement(contentId, CLAY__INIT(Clay_ElementDeclaration) {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_GROW(0) },
            .padding = { .right = scrollbarGutter },
            .childGap = childGap,
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
        },
        .clip = { .vertical = true },
    });

    return contentId;
}

void ClayWidgets_EndScrollPanel(ClayWidgets_Context *ctx) {
    if (!ctx) {
        return;
    }
    // The panel being closed is the innermost open scroll container.
    Clay_ElementId contentId = ClayWidgets__CurrentScrollPanel(ctx);
    ClayWidgets__PopScrollPanel(ctx);
    ClayWidgets_ScrollBar(ctx, contentId);
    ClayWidgets__EndElement(); // inner clip content
    ClayWidgets__EndElement(); // outer surface
}

#endif

#endif
