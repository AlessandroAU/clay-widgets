#ifndef CLAY_WIDGETS_TEXT_INPUT_H
#define CLAY_WIDGETS_TEXT_INPUT_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before text-input.h"
#endif

bool ClayWidgets_TextInput(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    Clay_String label,
    char *buffer,
    int32_t capacity,
    ClayWidgets_TextInputOptions options
);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

bool ClayWidgets_TextInput(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    Clay_String label,
    char *buffer,
    int32_t capacity,
    ClayWidgets_TextInputOptions options
) {
    if (!ctx || !buffer || capacity <= 0) {
        return false;
    }
    ClayWidgets_BeginDisabled(ctx, options.disabled);
    options.disabled = ctx->disabledDepth > 0;
    if (options.disabled && ctx->activeId == id.id) ctx->activeId = 0;

    int32_t length = ClayWidgets__StrLenBounded(buffer, capacity - 1);
    bool changed = false;
    if (options.result) memset(options.result, 0, sizeof(*options.result));

    const uint16_t fontId = ctx->theme.fontBody;
    const uint16_t fontSize = ctx->theme.fontSizeBody;
    const float horizontalInset = (float)ctx->theme.spacing.md;
    const float fieldHeight = ClayWidgets__FieldHeight(ctx);
    Clay_ElementId fieldId = ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsTextInputField"), 0);
    // The text/caret/selection live in an inner element that owns the horizontal
    // clip+scroll; the bordered field wraps it. Keeping the clip off the bordered
    // element is deliberate — Clay scissors a clip element's OWN background and
    // border, which would shave the right/bottom border edges.
    Clay_ElementId innerId = ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsTextInputInner"), 0);

    // The inner element clips both axes but scrolls neither via Clay (its horizontal
    // text scroll is manual), so let a vertical wheel over the field fall through to
    // an enclosing scroll panel instead of being swallowed. Applies even when
    // disabled - an inert field shouldn't eat the panel's scroll.
    ClayWidgets__RegisterWheelFallthrough(ctx, fieldId);
    ClayWidgets__EditFocusState focus = ClayWidgets__EditFocus(ctx, id, buffer, length);
    bool over = focus.over;
    bool focused = focus.focused;

    // innerData is the padded content area (the clip element sits inside the
    // field's horizontal padding), so it maps 1:1 to the visible text region.
    Clay_ElementData innerData = Clay_GetElementData(innerId);
    float availableWidth = innerData.found ? innerData.boundingBox.width : 0.0f;
    if (availableWidth <= 0.0f) {
        availableWidth = 1.0f;
    }
    float contentOriginX = innerData.found ? innerData.boundingBox.x : 0.0f;

    bool pressedInside = focused && innerData.found && ctx->input.pointerPressed && over;
    if (focused && innerData.found && ClayWidgets__EditPointerActive(ctx, pressedInside)) {
        int32_t hit = ClayWidgets__CursorFromMouse(ctx, buffer, length, ctx->input.mouseX, contentOriginX, ctx->textScrollX);
        ClayWidgets__EditPointer(ctx, id, buffer, length, pressedInside, hit);
    }
    if (ctx->input.pointerReleased) {
        ctx->textPointerSelecting = false;
    }

    ClayWidgets__EditTransaction transaction = {0};
    if (focused) {
        transaction = ClayWidgets__BeginEdit(ctx, id, buffer, &length, capacity, options.readOnly,
            options.history, options.validate, options.result);
        ClayWidgets__EditMoveKeys(ctx, buffer, length);
        if (ctx->input.keyHome) {
            ClayWidgets__MoveCaret(ctx, 0, ctx->input.shiftDown);
        }
        if (ctx->input.keyEnd) {
            ClayWidgets__MoveCaret(ctx, length, ctx->input.shiftDown);
        }

        // Paste stops at the first line break - this is a single-line field.
        changed = ClayWidgets__EditChangeKeys(ctx, buffer, &length, capacity, false);

        if (ctx->input.keyEnter && options.clearOnEnter && length > 0) {
            buffer[0] = '\0';
            length = 0;
            ClayWidgets__MoveCaret(ctx, 0, false);
            changed = true;
        }

        changed = ClayWidgets__EndEdit(ctx, buffer, &length, changed, options.history, options.validate,
            options.validationUserData, options.result, transaction, false, options.readOnly);

        if (ctx->input.keyEscape) {
            ctx->focusedId = 0;
            ctx->textPointerSelecting = false;
            focused = false;
        }
    }

    if (focused) {
        ClayWidgets__UpdateTextScroll(ctx, id.id, buffer, length, availableWidth);
    }

    float textScrollX = focused ? ctx->textScrollX : 0.0f;

    Clay_Dimensions lineMetrics = ClayWidgets__MeasureSlice(ctx, "Ag", 2);
    float textHeight = lineMetrics.height > 0.0f ? lineMetrics.height : (float)fontSize;
    float textOffsetY = (fieldHeight - textHeight) * 0.5f;
    if (textOffsetY < 0.0f) {
        textOffsetY = 0.0f;
    }

    Clay_String displayText;
    if (length > 0) {
        displayText = CLAY__INIT(Clay_String) { .length = length, .chars = buffer };
    } else if (options.placeholder) {
        displayText = ClayWidgets__StringFromCString(options.placeholder);
    } else {
        displayText = ClayWidgets__StringFromCString("");
    }

    // A classic entry field is a white well sunk into the dialog surface; it
    // stays white when focused, where a flat theme tints its background.
    ClayWidgets_SetEdge(ctx, fieldId, CLAY_WIDGETS_EDGE_SUNKEN);

    CLAY(id, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
            .childGap = ctx->theme.spacing.xs,
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
        },
    }) {
        if (label.length > 0 && label.chars) {
            CLAY_TEXT(label, {
                .textColor = ctx->theme.textMutedColor,
                .fontId = ctx->theme.fontBody,
                .fontSize = ctx->theme.fontSizeSmall,
            });
        }

        // Outer field owns the background, rounding and border. It intentionally
        // does NOT clip: Clay scissors a clip element's own background+border, which
        // would shave the right/bottom border edges. Its horizontal padding is the
        // text inset (matches the buttons' padding).
        CLAY(fieldId, {
            .layout = {
                .sizing = {
                    .width = CLAY_SIZING_GROW(0),
                    .height = CLAY_SIZING_FIXED(fieldHeight),
                },
                .padding = { .left = (uint16_t)horizontalInset, .right = (uint16_t)horizontalInset },
                .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
            },
            .backgroundColor = ClayWidgets__FieldFill(ctx, focused),
            .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusMd),
            .border = ClayWidgets__Border(ctx, focused ? ctx->theme.focusRingColor : ctx->theme.borderColor),
        }) {
            // Inner element sits inside the padding and owns the horizontal
            // clip+scroll, so the text is clipped at the padding boundary (never
            // under the border).
            CLAY(innerId, {
                .layout = {
                    .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_GROW(0) },
                    .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
                },
                .clip = { .horizontal = true, .vertical = true, .childOffset = { -textScrollX, 0.0f } },
            }) {
                // Selection + caret are floating overlays attached to the inner
                // content element. Their zIndex must sit ABOVE any floating panel
                // this field lives in: a plain (zIndex 0) floating root is painted
                // before, and thus hidden behind, an enclosing panel's opaque
                // background. Their x offset subtracts textScrollX by hand because
                // floating children don't inherit the clip's childOffset.
                const int16_t overlayZ = ClayWidgets__OverlayZ(ctx, 1);
                if (focused && ClayWidgets__HasSelection(ctx) && length > 0) {
                    int32_t selStart = 0;
                    int32_t selEnd = 0;
                    ClayWidgets__SelectionRange(ctx, &selStart, &selEnd);
                    float startX = ClayWidgets__MeasureWidth(ctx, buffer, selStart);
                    float endX = ClayWidgets__MeasureWidth(ctx, buffer, selEnd);
                    float selWidth = endX - startX;
                    if (selWidth > 0.0f) {
                        CLAY_AUTO_ID({
                            .layout = {
                                .sizing = {
                                    .width = CLAY_SIZING_FIXED(selWidth),
                                    .height = CLAY_SIZING_FIXED(textHeight),
                                },
                            },
                            .backgroundColor = ctx->theme.accentMutedColor,
                            .cornerRadius = CLAY_CORNER_RADIUS(3),
                            .floating = {
                                .offset = { startX - textScrollX, textOffsetY },
                                .zIndex = overlayZ,
                                .attachPoints = {
                                    .element = CLAY_ATTACH_POINT_LEFT_TOP,
                                    .parent = CLAY_ATTACH_POINT_LEFT_TOP,
                                },
                                .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH,
                                .attachTo = CLAY_ATTACH_TO_PARENT,
                                .clipTo = CLAY_CLIP_TO_ATTACHED_PARENT,
                            },
                        }) {}
                    }
                }

                CLAY_TEXT(displayText, {
                    .textColor = (length > 0 && !options.disabled) ? ctx->theme.textColor : ctx->theme.textMutedColor,
                    .fontId = fontId,
                    .fontSize = fontSize,
                    .wrapMode = CLAY_TEXT_WRAP_NONE,
                });

                if (focused && ((int32_t)(ctx->caretBlinkTime * 2.0f) % 2 == 0)) {
                    float caretX = ClayWidgets__MeasureWidth(ctx, buffer, ctx->textCursor);
                    CLAY_AUTO_ID({
                        .layout = {
                            .sizing = {
                                .width = CLAY_SIZING_FIXED(1),
                                .height = CLAY_SIZING_FIXED(textHeight),
                            },
                        },
                        .backgroundColor = ctx->theme.textColor,
                        .floating = {
                            .offset = { caretX - textScrollX, textOffsetY },
                            .zIndex = overlayZ,
                            .attachPoints = {
                                .element = CLAY_ATTACH_POINT_LEFT_TOP,
                                .parent = CLAY_ATTACH_POINT_LEFT_TOP,
                            },
                            .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH,
                            .attachTo = CLAY_ATTACH_TO_PARENT,
                            .clipTo = CLAY_CLIP_TO_ATTACHED_PARENT,
                        },
                    }) {}
                }
            }
        }
    }

    (void)textOffsetY;

    ClayWidgets_SemanticNode semantic = {0};
    semantic.id = id; semantic.role = CLAY_WIDGETS_ROLE_TEXT_FIELD; semantic.label = label;
    semantic.value = CLAY__INIT(Clay_String) { .length = length, .chars = buffer };
    semantic.readOnly = options.readOnly;
    ClayWidgets_Semantic(ctx, semantic);
    if (focused && !options.readOnly) {
        float caretX = ClayWidgets__MeasureWidth(ctx,buffer,ctx->textCursor) - textScrollX;
        ClayWidgets__Composition(ctx,innerId,caretX,textOffsetY,textHeight);
    }
    ClayWidgets_EndDisabled(ctx);
    return changed;
}

#endif

#endif
