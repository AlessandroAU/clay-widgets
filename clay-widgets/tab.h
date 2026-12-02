#ifndef CLAY_WIDGETS_TAB_H
#define CLAY_WIDGETS_TAB_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before tab.h"
#endif

typedef enum ClayWidgets_TabStyle {
    // Standalone segmented / navigation tab: a filled, fully-rounded pill.
    CLAY_WIDGETS_TAB_STYLE_PILL = 0,
    // Tab that lives inside a tab-plane header: no fill, top-rounded, with an
    // accent underline on the active tab so it reads as part of the framed
    // surface below rather than a free-floating button.
    CLAY_WIDGETS_TAB_STYLE_ATTACHED = 1,
    // Entry in a vertical navigation column: fills the column's width, label
    // left-aligned, with an accent bar marking the current page - the settings
    // sidebar pattern. Stack several in a fixed-width column beside the page.
    CLAY_WIDGETS_TAB_STYLE_SIDEBAR = 2,
} ClayWidgets_TabStyle;

// A single tab in a tab strip. Behaves like a radio: pass a distinct
// optionValue per tab and a shared selectedValue pointer. Returns true on the
// frame the tab becomes selected.
//
// Zero-initialized options draw a standalone pill (good for a top navigation
// bar). CLAY_WIDGETS_TAB_STYLE_ATTACHED is meant to sit in the header row of a
// framed "tab plane" (see the demo): lay several out in a horizontal strip
// directly above a bordered content body and switch the body on
// *selectedValue. CLAY_WIDGETS_TAB_STYLE_SIDEBAR stacks the same way
// vertically, as a page list beside the content.
typedef struct ClayWidgets_TabOptions {
    ClayWidgets_TabStyle style;
} ClayWidgets_TabOptions;

bool ClayWidgets_Tab(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    Clay_String text,
    int32_t optionValue,
    int32_t *selectedValue,
    ClayWidgets_TabOptions options
);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

bool ClayWidgets_Tab(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    Clay_String text,
    int32_t optionValue,
    int32_t *selectedValue,
    ClayWidgets_TabOptions options
) {
    if (!ctx || !selectedValue) {
        return false;
    }
    ClayWidgets_TabStyle style = options.style;

    bool selected = (*selectedValue == optionValue);
    ClayWidgets__Interaction interaction = ClayWidgets__InteractButton(ctx, id, id);
    bool over = interaction.over;
    bool focused = interaction.focused;
    bool clicked = interaction.clicked;

    bool changed = clicked && !selected;
    if (clicked) {
        *selectedValue = optionValue;
        selected = true;
    }

    Clay_Color transparent = { 0, 0, 0, 0 };

    // Classic tabs are raised plates whether or not they're the current one -
    // the selected tab reads as selected because it carries the page's own
    // surface color, not because of an underline.
    bool beveled = ClayWidgets__IsBeveled(ctx);
    ClayWidgets_SetEdge(ctx, id, CLAY_WIDGETS_EDGE_RAISED);
    if (focused) {
        ClayWidgets__FocusRect(ctx, id);
    }

    if (style == CLAY_WIDGETS_TAB_STYLE_SIDEBAR) {
        // Quiet until it matters: no fill at rest, the hover color under the
        // pointer and on the current page, and the accent reserved for the bar.
        // At rest the hover color is cleared rather than {0,0,0,0}, so the hover
        // fade eases alpha alone instead of flashing through black.
        Clay_Color background = ClayWidgets__FadeToClear(ctx->theme.hoverColor);
        if (selected || over) {
            background = ctx->theme.hoverColor;
        }
        if (beveled && selected) {
            ClayWidgets_SetEdge(ctx, id, CLAY_WIDGETS_EDGE_SUNKEN);
        }
        CLAY(id, {
            .layout = {
                .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
                .padding = { .left = ctx->theme.spacing.sm, .right = ctx->theme.spacing.lg, .top = (uint16_t)(ctx->theme.spacing.sm + (beveled && selected && style == CLAY_WIDGETS_TAB_STYLE_ATTACHED ? 2 : 0)), .bottom = ctx->theme.spacing.sm },
                .childGap = ctx->theme.spacing.sm,
                .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
                .layoutDirection = CLAY_LEFT_TO_RIGHT,
            },
            .backgroundColor = background,
            .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusSm),
            .border = ClayWidgets__Border(ctx, focused ? ctx->theme.focusRingColor : transparent),
            .transition = ClayWidgets__ColorTransition(ctx),
        }) {
            // The bar keeps its slot when hidden so labels never shift.
            CLAY_AUTO_ID({
                .layout = { .sizing = { .width = CLAY_SIZING_FIXED(3), .height = CLAY_SIZING_FIXED((float)ctx->theme.fontSizeBody) } },
                .backgroundColor = selected ? ctx->theme.accentColor : transparent,
                .cornerRadius = CLAY_CORNER_RADIUS(1.5f),
            }) {}
            ClayWidgets__TextLine(ctx, text, ctx->theme.textColor);
        }
        return changed;
    }

    if (style == CLAY_WIDGETS_TAB_STYLE_ATTACHED) {
        Clay_Color background = beveled ? ctx->theme.surfaceAltColor : ClayWidgets__FadeToClear(ctx->theme.hoverColor);
        if (selected) {
            background = ctx->theme.surfaceColor;
        } else if (over) {
            background = ctx->theme.hoverColor;
        }

        Clay_Color underlineColor = transparent;
        uint16_t underlineWidth = 0;
        if (selected) {
            underlineColor = ctx->theme.accentColor;
            underlineWidth = 2;
        } else if (focused) {
            underlineColor = ctx->theme.focusRingColor;
            underlineWidth = 2;
        }

        if (beveled && selected) ClayWidgets_SetEdge(ctx, id, CLAY_WIDGETS_EDGE_TAB);
        Clay_Color labelColor = beveled ? ctx->theme.textColor : ctx->theme.textMutedColor;
        if (selected) {
            labelColor = beveled ? ctx->theme.textColor : ctx->theme.accentColor;
        } else if (over) {
            labelColor = ctx->theme.textColor;
        }

        CLAY(id, {
            .layout = {
                .sizing = { .width = CLAY_SIZING_FIT(0, 0), .height = CLAY_SIZING_FIT(0, 0) },
                .padding = { .left = ctx->theme.spacing.lg, .right = ctx->theme.spacing.lg, .top = (uint16_t)(ctx->theme.spacing.sm + (beveled && selected && style == CLAY_WIDGETS_TAB_STYLE_ATTACHED ? 2 : 0)), .bottom = ctx->theme.spacing.sm },
                .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER },
            },
            .backgroundColor = background,
            .cornerRadius = { .topLeft = (float)ctx->theme.radiusSm, .topRight = (float)ctx->theme.radiusSm, .bottomLeft = 0, .bottomRight = 0 },
            .border = ClayWidgets__EdgeBorder(ctx, underlineColor, CLAY__INIT(Clay_BorderWidth) { 0, 0, 0, underlineWidth, 0 }),
            .transition = ClayWidgets__ColorTransition(ctx),
        }) {
            CLAY_TEXT(text, {
                .textColor = labelColor,
                .fontId = ctx->theme.fontBody,
                .fontSize = ctx->theme.fontSizeBody,
                .textAlignment = CLAY_TEXT_ALIGN_CENTER,
            });
        }

        return changed;
    }

    ClayWidgets__RowColors colors = { ctx->theme.surfaceAltColor, ctx->theme.textColor };
    if (selected) {
        colors = ClayWidgets__ToggledColors(ctx);
    } else if (over) {
        colors.background = ctx->theme.hoverColor;
    }
    if (beveled && selected) {
        ClayWidgets_SetEdge(ctx, id, CLAY_WIDGETS_EDGE_SUNKEN);
    }

    Clay_Color borderColor = ctx->theme.borderColor;
    if (selected) {
        borderColor = ctx->theme.accentColor;
    } else if (focused) {
        borderColor = ctx->theme.focusRingColor;
    }

    CLAY(id, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_FIT(0, 0), .height = CLAY_SIZING_FIT(0, 0) },
            .padding = { .left = ctx->theme.spacing.lg, .right = ctx->theme.spacing.lg, .top = (uint16_t)(ctx->theme.spacing.sm + (beveled && selected && style == CLAY_WIDGETS_TAB_STYLE_ATTACHED ? 2 : 0)), .bottom = ctx->theme.spacing.sm },
            .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER },
        },
        .backgroundColor = colors.background,
        .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusMd),
        .border = ClayWidgets__Border(ctx, borderColor),
        .transition = ClayWidgets__ColorTransition(ctx),
    }) {
        CLAY_TEXT(text, {
            .textColor = colors.text,
            .fontId = ctx->theme.fontBody,
            .fontSize = ctx->theme.fontSizeBody,
            .textAlignment = CLAY_TEXT_ALIGN_CENTER,
        });
    }

    return changed;
}

#endif

#endif
