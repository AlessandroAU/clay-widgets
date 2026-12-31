#ifndef CLAY_WIDGETS_DECIMAL_INPUT_H
#define CLAY_WIDGETS_DECIMAL_INPUT_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before decimal-input.h"
#endif

// A decimal field owns a draft, committing on Enter (and optionally blur).
// The step grid starts at minValue. Use step = 0 for free entry.
typedef struct ClayWidgets_DecimalOptions {
    double minValue, maxValue, step;
    int32_t decimals;
    bool disabled, commitOnBlur, blurOnSubmit;
} ClayWidgets_DecimalOptions;
bool ClayWidgets_DecimalInput(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String label,
    double *value, ClayWidgets_DecimalOptions options);

typedef struct ClayWidgets_SliderInputOptions {
    ClayWidgets_DecimalOptions number;
    float fieldWidth;
    // Nonempty resetText enables the button and double-click reset.
    Clay_String resetText;
    double resetValue;
    uint16_t resetFont, fieldFont, fieldFontSize;
    Clay_ElementId fieldId, resetId; // optional overrides for tooltips and focus requests
} ClayWidgets_SliderInputOptions;
bool ClayWidgets_SliderInput(ClayWidgets_Context *ctx, Clay_ElementId id, double *value,
    ClayWidgets_SliderInputOptions options);

#ifdef CLAY_WIDGETS_IMPLEMENTATION
#include <float.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct ClayWidgets__DecimalState {
    char text[40];
    double last;
    uint32_t frame;
    bool focused, refresh;
} ClayWidgets__DecimalState;

static double ClayWidgets__DecimalValue(double v, ClayWidgets_DecimalOptions o) {
    if (v <= o.minValue) return o.minValue;
    if (v >= o.maxValue) return o.maxValue;
    if (o.step > 0) {
        double ticks = (v - o.minValue) / o.step;
        double n = ClayWidgets__NearestTick(ticks, DBL_EPSILON);
        v = o.minValue + n * o.step;
    }
    double scale = pow(10.0, o.decimals);
    if (fabs(v) <= DBL_MAX / scale) v = round(v * scale) / scale;
    return fmin(o.maxValue, fmax(o.minValue, v)) + 0.0;
}

static bool ClayWidgets__ValidDecimalOptions(ClayWidgets_DecimalOptions o) {
    return isfinite(o.minValue) && isfinite(o.maxValue) && o.maxValue >= o.minValue
        && isfinite(o.step) && o.step >= 0 && o.decimals >= 0 && o.decimals <= 15;
}

bool ClayWidgets_DecimalInput(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String label,
    double *value, ClayWidgets_DecimalOptions o) {
    if (!ctx || !value || !ClayWidgets__ValidDecimalOptions(o)) return false;
    ClayWidgets__DecimalState *state = (ClayWidgets__DecimalState *)ClayWidgets_GetState(ctx, id.id, sizeof(*state));
    if (!state) return false;
    bool disabled = o.disabled || ctx->disabledDepth;
    if (ctx->animFrame - state->frame != 1) state->focused = false;
    state->frame = ctx->animFrame;
    if (!state->focused || disabled || state->refresh || state->last != *value) {
        int written = snprintf(state->text, sizeof(state->text), "%.*f", o.decimals, *value);
        if (written >= (int)sizeof(state->text)) snprintf(state->text, sizeof(state->text), "%.15g", *value);
        state->refresh = false;
    }
    ClayWidgets_EditResult edit = {0};
    ClayWidgets_TextInputOptions input = {0};
    input.disabled = disabled;
    input.result = &edit;
    ClayWidgets_TextInput(ctx, id, label, state->text, sizeof(state->text), input);
    bool focused = !disabled && ctx->focusedId == id.id;
    bool commit = edit.submitted || (o.commitOnBlur && state->focused && !focused);
    double before = *value;
    if (!disabled && !edit.cancelled && commit) {
        char *end = NULL;
        double entered = strtod(state->text, &end);
        if (end != state->text && !*end && isfinite(entered) && !strpbrk(state->text, "xX"))
            *value = ClayWidgets__DecimalValue(entered, o);
        if (edit.submitted && o.blurOnSubmit) {
            ClayWidgets_ClearFocus(ctx);
            focused = false;
        }
    }
    if (focused && o.step > 0 && (ctx->input.keyUp || ctx->input.keyDown)) {
        *value = ClayWidgets__DecimalValue(before + (ctx->input.keyUp ? o.step : -o.step), o);
        state->refresh = true;
    }
    // The draft is borrowed by this frame's render commands. Refresh it next frame.
    state->refresh |= commit || edit.cancelled;
    state->focused = focused;
    state->last = *value;
    return !disabled && before != *value;
}

bool ClayWidgets_SliderInput(ClayWidgets_Context *ctx, Clay_ElementId id, double *value,
    ClayWidgets_SliderInputOptions o) {
    if (!ctx || !value || !ClayWidgets__ValidDecimalOptions(o.number)
        || o.number.maxValue - o.number.minValue > FLT_MAX || fabs(o.number.minValue) > FLT_MAX
        || fabs(o.number.maxValue) > FLT_MAX || o.number.step > FLT_MAX) return false;
    double before = *value;
    bool reset = o.resetText.chars && o.resetText.length > 0;
    ClayWidgets_BeginDisabled(ctx, o.number.disabled);
    if (!o.fieldId.id) o.fieldId = ClayWidgets__ChildId(id, CLAY_STRING("DecimalField"), 0);
    if (!o.resetId.id) o.resetId = ClayWidgets__ChildId(id, CLAY_STRING("Reset"), 0);
    CLAY_AUTO_ID({
        .layout = { .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0) },
            .childGap = ctx->theme.spacing.sm, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } },
    }) {
        ClayWidgets_SliderOptions track = {0};
        track.minValue = (float)o.number.minValue;
        track.maxValue = (float)o.number.maxValue;
        track.step = (float)o.number.step;
        track.showThumb = true;
        track.resetOnDoubleClick = reset;
        track.resetValue = (float)o.resetValue;
        float pos = (float)*value;
        if (ClayWidgets_Slider(ctx, id, &pos, track) && !ctx->disabledDepth) {
            *value = ClayWidgets__DecimalValue(pos, o.number);
        }
        if (reset) {
            // Reserve the same space during a drag even when the value crosses the default.
            if (fabs(*value - o.resetValue) > 1e-9) {
                uint16_t font = ctx->theme.fontBody;
                if (o.resetFont) ctx->theme.fontBody = o.resetFont;
                ClayWidgets_ButtonOptions button = {CLAY_WIDGETS_BUTTON_DEFAULT};
                button.sizing.width = button.sizing.height = CLAY_SIZING_FIXED(24);
                if (ClayWidgets_Button(ctx, o.resetId, o.resetText, button)) *value = o.resetValue;
                ctx->theme.fontBody = font;
            } else {
                CLAY_AUTO_ID({ .layout = { .sizing = { .width = CLAY_SIZING_FIXED(24), .height = CLAY_SIZING_FIXED(1) } } }) {}
            }
        }
        CLAY_AUTO_ID({ .layout = { .sizing = { .width = CLAY_SIZING_FIXED(o.fieldWidth > 0 ? o.fieldWidth : 72),
                                               .height = CLAY_SIZING_FIT(0) } } }) {
            ClayWidgets_Theme saved = ctx->theme;
            if (o.fieldFont) ctx->theme.fontBody = o.fieldFont;
            if (o.fieldFontSize) ctx->theme.fontSizeBody = o.fieldFontSize;
            ctx->theme.spacing.md = ctx->theme.spacing.xs;
            ClayWidgets_DecimalInput(ctx, o.fieldId, CLAY_STRING(""), value, o.number);
            ctx->theme = saved;
        }
    }
    ClayWidgets_EndDisabled(ctx);
    return before != *value;
}
#endif

#endif
