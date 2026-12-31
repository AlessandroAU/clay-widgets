#ifndef CLAY_WIDGETS_CHECKBOX_H
#define CLAY_WIDGETS_CHECKBOX_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before checkbox.h"
#endif

// A labelled check box bound to a caller-owned bool. Returns true on the frame
// the value changes. Wrap it in ClayWidgets_BeginDisabled to grey it out.
bool ClayWidgets_Checkbox(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String text, bool *value);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

// The mark box of a check box or a checkable menu item: a square of side `size`
// holding a tick when `on`. Flat themes fill the whole box with the accent - a
// single rounded rect, because a smaller fill nested inside the box can't share
// its rounded corners exactly and bleeds past them. A beveled theme draws the
// classic sunken white well with the tick in the text color instead: there the
// 3D edge is what says "checkable". `highlighted` (hover or focus) recolors the
// flat border; the caller draws the beveled focus rectangle.
static void ClayWidgets__CheckMark(ClayWidgets_Context *ctx, Clay_ElementId id, float size, bool on, bool highlighted) {
    bool disabled = ctx->disabledDepth > 0;
    Clay_Color fill = on ? ctx->theme.accentColor : ctx->theme.surfaceAltColor;
    Clay_Color border = on ? ctx->theme.accentColor : ctx->theme.borderColor;
    Clay_Color mark = ctx->theme.onAccentColor;
    if (highlighted) {
        border = ctx->theme.focusRingColor;
    }
    if (ClayWidgets__IsBeveled(ctx)) {
        fill = disabled
            ? ClayWidgets__MixColor(ctx->theme.fieldColor, ctx->theme.surfaceColor, ctx->theme.disabledMix)
            : ctx->theme.fieldColor;
        mark = ctx->theme.textColor;
        ClayWidgets_SetEdge(ctx, id, CLAY_WIDGETS_EDGE_SUNKEN);
    }

    CLAY(id, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_FIXED(size), .height = CLAY_SIZING_FIXED(size) },
            .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER },
        },
        .backgroundColor = fill,
        .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusSm),
        .border = ClayWidgets__Border(ctx, border),
    }) {
        if (on && ClayWidgets__IsBeveled(ctx)) {
            // Seven one-pixel columns form the tick at the native 13px size.
            float pixel = fmaxf(1.0f, floorf(size / 10.0f));
            static const uint8_t top[] = {2, 3, 4, 3, 2, 1, 0};
            for (int i = 0; i < 7; ++i) {
                CLAY_AUTO_ID({
                    .layout = {
                        .sizing = { .width = CLAY_SIZING_FIXED(pixel), .height = CLAY_SIZING_FIXED(7 * pixel) },
                        .padding = { .top = (uint16_t)(top[i] * pixel) },
                    },
                }) {
                    CLAY_AUTO_ID({
                        .layout = { .sizing = { .width = CLAY_SIZING_FIXED(pixel), .height = CLAY_SIZING_FIXED(3 * pixel) } },
                        .backgroundColor = mark,
                    }) {}
                }
            }
        } else if (on) {
            Clay_TextElementConfig tick = ClayWidgets__BodyText(ctx, mark);
            // Fills the box the way a tick does, at any box size.
            tick.fontSize = (uint16_t)(size * 0.7f);
            Clay_String glyph = CLAY_STRING("X");
            if (ctx->theme.checkGlyph.chars && ctx->theme.checkGlyph.length > 0) {
                glyph = ctx->theme.checkGlyph;
                tick.fontId = ctx->theme.checkFont;
                if (ctx->theme.checkFontSize) tick.fontSize = ctx->theme.checkFontSize;
            }
            CLAY_TEXT(glyph, tick);
        }
    }
}

bool ClayWidgets_Checkbox(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String text, bool *value) {
    if (!ctx || !value) {
        return false;
    }

    ClayWidgets__Interaction interaction = ClayWidgets__InteractButton(ctx, id, id);
    if (interaction.clicked) *value = !*value;

    Clay_ElementId boxId = ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsCheckboxBox"), 0);
    if (interaction.focused) {
        ClayWidgets__FocusRect(ctx, boxId);
    }

    CLAY(id, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_FIT(0, 0), .height = CLAY_SIZING_FIT(0, 0) },
            .childGap = ctx->theme.spacing.sm,
            .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
            .layoutDirection = CLAY_LEFT_TO_RIGHT,
        },
    }) {
        float size = ctx->theme.checkboxSize ? ctx->theme.checkboxSize : ClayWidgets__ControlSize(ctx);
        ClayWidgets__CheckMark(ctx, boxId, size, *value, interaction.focused || interaction.over);
        ClayWidgets__Text(ctx, text, ctx->theme.textColor);
    }

    ClayWidgets__Describe(ctx, id, CLAY_WIDGETS_ROLE_CHECKBOX, text, *value, false);
    return interaction.clicked;
}

#endif

#endif
