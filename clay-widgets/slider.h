#ifndef CLAY_WIDGETS_SLIDER_H
#define CLAY_WIDGETS_SLIDER_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before slider.h"
#endif

// Edits *value in place; returns true when it changed this frame (drag,
// keyboard, or clamping into [minValue, maxValue]).
bool ClayWidgets_Slider(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    float *value,
    ClayWidgets_SliderOptions options
);

#ifdef CLAY_WIDGETS_IMPLEMENTATION
#include <float.h>

// Snap half steps toward the higher tick. A few ulps account for converting
// pixels or a decimal draft into steps, bounded well below one step.
static double ClayWidgets__NearestTick(double ticks, double epsilon) {
    double tolerance = fmin(0.0001, 4 * epsilon * fmax(1, fabs(ticks)));
    return floor(ticks + 0.5 + tolerance);
}

bool ClayWidgets_Slider(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    float *value,
    ClayWidgets_SliderOptions options
) {
    if (!ctx || !value) {
        return false;
    }
    ClayWidgets_BeginDisabled(ctx, options.disabled);
    bool disabled = ctx->disabledDepth > 0;
    if (disabled && ctx->activeId == id.id) ctx->activeId = 0;

    float minValue = options.minValue;
    float maxValue = options.maxValue;
    float step = options.step;

    if (maxValue < minValue) {
        float temp = minValue;
        minValue = maxValue;
        maxValue = temp;
    }

    float clamped = ClayWidgets__Clamp(*value, minValue, maxValue);
    bool over = ClayWidgets_Hovered(ctx, id);
    // Keep the pointer cursor for the whole drag, even when the pointer
    // wanders off the track mid-drag.
    if (over || ctx->activeId == id.id) {
        ClayWidgets_SetCursor(ctx, CLAY_WIDGETS_CURSOR_POINTER);
    }
    bool focused = ClayWidgets_RegisterNavigation(ctx, id, over);

    if (!disabled) {
        if (ctx->input.pointerPressed && over) {
            if (options.resetOnDoubleClick && ClayWidgets__WasDoubleClick(ctx, id.id)) {
                ctx->lastClickId = ctx->activeId = 0;
                clamped = ClayWidgets__Clamp(options.resetValue, minValue, maxValue);
            } else {
                if (options.resetOnDoubleClick) ClayWidgets__RecordClick(ctx, id.id);
                ClayWidgets__CapturePointer(ctx, id.id);
            }
        }
        if (!ctx->input.pointerDown && ctx->activeId == id.id) {
            ctx->activeId = 0;
        }

        if (ctx->activeId == id.id && ctx->input.pointerDown) {
            Clay_ElementData data = Clay_GetElementData(id);
            if (data.found && data.boundingBox.width > 0.0f) {
                float localX = ctx->input.mouseX - data.boundingBox.x;
                float ratio = ClayWidgets__Clamp(localX / data.boundingBox.width, 0.0f, 1.0f);
                clamped = minValue + (maxValue - minValue) * ratio;

                if (step > 0.0f) {
                    float steps = (clamped - minValue) / step;
                    clamped = minValue + ((float)ClayWidgets__NearestTick(steps, FLT_EPSILON) * step);
                }
                clamped = ClayWidgets__Clamp(clamped, minValue, maxValue);
            }
        }

        // Keyboard adjustment while focused: arrows step the value (a
        // hundredth of the range when no step is set), Home/End jump to the
        // ends. Keeps a Tab-focusable slider actually operable by keyboard.
        if (focused) {
            float keyStep = step > 0.0f ? step : (maxValue - minValue) / 100.0f;
            if (ctx->input.keyLeft) {
                clamped = ClayWidgets__Clamp(clamped - keyStep, minValue, maxValue);
            }
            if (ctx->input.keyRight) {
                clamped = ClayWidgets__Clamp(clamped + keyStep, minValue, maxValue);
            }
            if (ctx->input.keyHome) {
                clamped = minValue;
            }
            if (ctx->input.keyEnd) {
                clamped = maxValue;
            }
        }
    }

    float denominator = (maxValue - minValue);
    float t = denominator > 0.0f ? (clamped - minValue) / denominator : 0.0f;
    t = ClayWidgets__Clamp(t, 0.0f, 1.0f);

    // Disabled, both ends of the ramp flatten toward the surface: the scope has
    // already muted the accent, so only the low end is mixed here.
    Clay_Color lowColor = ctx->theme.accentMutedColor;
    if (disabled) {
        lowColor = ClayWidgets__MixColor(lowColor, ctx->theme.surfaceColor, ctx->theme.disabledMix);
    }
    Clay_Color fillColor = ClayWidgets__MixColor(lowColor, ctx->theme.accentColor, t);

    bool classic = ClayWidgets__IsBeveled(ctx);
    bool thumb = classic || options.showThumb;
    uint16_t readout = classic && options.showValue ? ctx->theme.fontSizeSmall : 0;
    Clay_Padding trackPadding = CLAY_PADDING_ALL(ClayWidgets__EdgeInset(ctx));
    trackPadding.top += readout;
    if (focused) {
        ClayWidgets__FocusRect(ctx, id);
    }

    // With showThumb the box itself turns invisible - it stays only as the
    // pointer target and focus outline - and a thin track plus a round handle
    // are drawn inside it.
    const Clay_Color clear = CLAY__INIT(Clay_Color){0, 0, 0, 0};
    CLAY(id, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(thumb ? 24.f + readout : 18.f) },
            .padding = trackPadding,
            .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
        },
        .backgroundColor = !classic && options.showThumb ? clear : ctx->theme.surfaceAltColor,
        .cornerRadius = CLAY_CORNER_RADIUS(ctx->theme.radiusSm > 0 ? 9.0f : 0.0f),
        .border = ClayWidgets__Border(ctx, (focused || over) ? ctx->theme.focusRingColor
            : options.showThumb ? clear : ctx->theme.borderColor),
    }) {
        if (thumb) {
            Clay_ElementId channel = ClayWidgets__ChildId(id, CLAY_STRING("Channel"), 0);
            ClayWidgets_SetEdge(ctx, channel, CLAY_WIDGETS_EDGE_SUNKEN_THIN);
            CLAY(channel, {
                .layout = { .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(4) } },
                .backgroundColor = ctx->theme.borderColor,
                .cornerRadius = CLAY_CORNER_RADIUS(classic ? 0.0f : 2.0f),
            }) {
                if (!classic) CLAY_AUTO_ID({
                    .layout = { .sizing = { .width = CLAY_SIZING_PERCENT(t), .height = CLAY_SIZING_FIXED(4) } },
                    .backgroundColor = ctx->theme.accentColor,
                    .cornerRadius = CLAY_CORNER_RADIUS(classic ? 0.0f : 2.0f),
                }) {}
            }
            // The handle rides a floating row: a spacer as wide as the fill, then
            // the handle. The right padding keeps it inside the track at t = 1,
            // and passthrough leaves drags to the slider underneath.
            CLAY_AUTO_ID({
                .layout = {
                    .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(16) },
                    .padding = { .right = 16 },
                    .layoutDirection = CLAY_LEFT_TO_RIGHT,
                },
                .floating = {
                    .offset = { .y = readout * 0.5f },
                    .attachPoints = { .element = CLAY_ATTACH_POINT_LEFT_CENTER, .parent = CLAY_ATTACH_POINT_LEFT_CENTER },
                    .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH,
                    .attachTo = CLAY_ATTACH_TO_PARENT,
                    .clipTo = CLAY_CLIP_TO_ATTACHED_PARENT,
                },
            }) {
                CLAY_AUTO_ID({ .layout = { .sizing = { .width = CLAY_SIZING_PERCENT(t), .height = CLAY_SIZING_FIXED(16) } } }) {}
                Clay_ElementId handle = ClayWidgets__ChildId(id, CLAY_STRING("Handle"), 0);
                ClayWidgets_SetEdge(ctx, handle, CLAY_WIDGETS_EDGE_RAISED);
                CLAY(handle, {
                    .layout = { .sizing = { .width = CLAY_SIZING_FIXED(16), .height = CLAY_SIZING_FIXED(16) } },
                    .backgroundColor = classic ? ctx->theme.surfaceAltColor : disabled ? fillColor : ctx->theme.accentColor,
                    .cornerRadius = CLAY_CORNER_RADIUS(classic ? 0.0f : 8.0f),
                }) {}
            }
        } else {
            CLAY_AUTO_ID({
                .layout = {
                    .sizing = {
                        .width = CLAY_SIZING_PERCENT(t),
                        .height = CLAY_SIZING_GROW(0),
                    },
                },
                .backgroundColor = fillColor,
                .cornerRadius = CLAY_CORNER_RADIUS(ctx->theme.radiusSm > 0 ? 8.0f : 0.0f),
            }) {}
        }

        // Live value, centered over the whole track. Floating so it overlays the
        // fill without affecting layout, and pointer-passthrough so it never
        // steals a drag from the slider underneath it.
        if (options.showValue) {
            int32_t decimals = options.valueDecimals;
            if (decimals <= 0) {
                if (step > 0.0f) {
                    if (step >= 1.0f) decimals = 0;
                    else if (step >= 0.1f) decimals = 1;
                    else if (step >= 0.01f) decimals = 2;
                    else decimals = 3;
                } else {
                    float range = maxValue - minValue;
                    if (range <= 1.0f) decimals = 2;
                    else if (range <= 10.0f) decimals = 1;
                    else decimals = 0;
                }
            }
            Clay_String valueText = ClayWidgets__ScratchFloat(ctx, clamped, decimals);
            CLAY_AUTO_ID({
                .layout = {
                    .sizing = { .width = CLAY_SIZING_FIT(0), .height = CLAY_SIZING_FIT(0) },
                },
                .floating = {
                    .parentId = id.id,
                    .zIndex = ClayWidgets__OverlayZ(ctx, 1),
                    .attachPoints = {
                        .element = classic ? CLAY_ATTACH_POINT_CENTER_TOP : CLAY_ATTACH_POINT_CENTER_CENTER,
                        .parent = classic ? CLAY_ATTACH_POINT_CENTER_TOP : CLAY_ATTACH_POINT_CENTER_CENTER,
                    },
                    .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH,
                    .attachTo = CLAY_ATTACH_TO_ELEMENT_WITH_ID,
                    .clipTo = CLAY_CLIP_TO_ATTACHED_PARENT,
                },
            }) {
                CLAY_TEXT(valueText, {
                    .textColor = ctx->theme.textColor,
                    .fontId = ctx->theme.fontBody,
                    .fontSize = ctx->theme.fontSizeSmall,
                    .wrapMode = CLAY_TEXT_WRAP_NONE,
                });
            }
        }
    }

    bool changed = clamped != *value;
    *value = clamped;
    ClayWidgets__Describe(ctx, id, CLAY_WIDGETS_ROLE_SLIDER, CLAY_STRING(""), false, false);
    ClayWidgets_EndDisabled(ctx);
    return changed;
}

#endif

#endif
