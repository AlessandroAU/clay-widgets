#ifndef CLAY_WIDGETS_LIST_ROW_H
#define CLAY_WIDGETS_LIST_ROW_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before list-row.h"
#endif

// A standalone selectable list row: a full-width clickable row with an optional
// leading color swatch, a primary label, and an optional dim right-aligned
// trailing string. Unlike ListBox, you own the loop, the per-row id, and the
// selection state, so rows can carry a swatch and arbitrary ids. Selected rows
// use the accent-muted fill; hover uses the selection bar (both eased).
// Returns true the frame the row is clicked.
typedef struct ClayWidgets_SelectRowOptions {
    Clay_Color swatch;    // leading color chip; zero alpha omits it
    Clay_String trailing; // dim right-aligned text; zero length omits it
} ClayWidgets_SelectRowOptions;
bool ClayWidgets_SelectRow(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String text, bool selected, ClayWidgets_SelectRowOptions options);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

bool ClayWidgets_SelectRow(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String text, bool selected, ClayWidgets_SelectRowOptions options) {
    if (!ctx) {
        return false;
    }
    Clay_Color swatch = options.swatch;
    Clay_String trailing = options.trailing;

    // List rows are not tab-focusable (matching the ListBox row convention), so
    // no focus is registered here - only a pointer click selects them.
    ClayWidgets__Interaction interaction = ClayWidgets__InteractRow(ctx, id);
    bool over = interaction.over;
    bool clicked = interaction.clicked;

    ClayWidgets__RowColors colors = ClayWidgets__RowColorsFor(ctx, selected, over);
    bool highlighted = ClayWidgets__IsBeveled(ctx) && (selected || over);

    CLAY(id, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
            .padding = {
                .left = ctx->theme.spacing.sm,
                .right = ctx->theme.spacing.sm,
                .top = ctx->theme.spacing.xs,
                .bottom = ctx->theme.spacing.xs,
            },
            .childGap = ctx->theme.spacing.sm,
            .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
            .layoutDirection = CLAY_LEFT_TO_RIGHT,
        },
        .backgroundColor = colors.background,
        .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusSm),
        .transition = ClayWidgets__ColorTransition(ctx),
    }) {
        if (swatch.a > 0) {
            CLAY_AUTO_ID({
                .layout = {
                    .sizing = {
                        .width = CLAY_SIZING_FIXED(14),
                        .height = CLAY_SIZING_FIXED(14),
                    },
                },
                .backgroundColor = swatch,
                .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusSm),
            }) {}
        }

        ClayWidgets__TextLine(ctx, text, highlighted ? colors.text : ctx->theme.textColor);

        if (trailing.length > 0) {
            // A grow spacer pushes the trailing string to the right edge.
            CLAY_AUTO_ID({
                .layout = {
                    .sizing = {
                        .width = CLAY_SIZING_GROW(0),
                        .height = CLAY_SIZING_FIXED(1),
                    },
                },
            }) {}

            CLAY_TEXT(trailing, {
                .textColor = highlighted ? colors.text : ctx->theme.textMutedColor,
                .fontId = ctx->theme.fontBody,
                .fontSize = ctx->theme.fontSizeSmall,
                .wrapMode = CLAY_TEXT_WRAP_NONE,
            });
        }
    }

    ClayWidgets__Describe(ctx,id,CLAY_WIDGETS_ROLE_ROW,text,selected,false);
    return clicked;
}

#endif

#endif
