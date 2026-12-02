#ifndef CLAY_WIDGETS_TEXT_AREA_H
#define CLAY_WIDGETS_TEXT_AREA_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before text-area.h"
#endif

// Multi-line plain-text editor over a caller-owned NUL-terminated UTF-8
// buffer. Hard lines (split on '\n') soft-wrap at word boundaries to the
// field's width by default; set options.noWrap for code-editor behavior
// where long lines scroll horizontally instead. Enter inserts a newline,
// Up/Down move by visual row remembering the caret's preferred column,
// Home/End move within the hard line, and paste accepts multi-line clipboard
// text (normalizing CRLF and lone CR to LF). Scrolling is handled by an
// internal Clay scroll container that follows the caret; a scrollbar is
// emitted automatically when the content overflows.
//
// Shares the focused-editing state (caret, selection, blink) with
// ClayWidgets_TextInput - at most one text editor is focused at a time.
// Returns true when the buffer was modified this frame.
bool ClayWidgets_TextArea(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    Clay_String label,
    char *buffer,
    int32_t capacity,
    ClayWidgets_TextAreaOptions options
);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

// Defined in scroll-bar.h, which is included after this header.
void ClayWidgets_ScrollBar(ClayWidgets_Context *ctx, Clay_ElementId scrollContainerId);
static void ClayWidgets__ScrollBarAt(ClayWidgets_Context *ctx, Clay_ElementId scrollContainerId, float offsetX, bool tableColumn);

// Effectively-infinite wrap width: NextRowBreak short-circuits at or above
// this, making a hard line a single visual row (the noWrap mode, and the
// fallback before the field's geometry exists).
#define CLAY_WIDGETS__NO_WRAP_WIDTH 3.0e38f

// Hard-line boundaries. Offsets are byte offsets into the buffer; '\n' is a
// single byte and never part of a UTF-8 sequence, so plain byte scans are
// UTF-8 safe.
static int32_t ClayWidgets__LineStart(const char *text, int32_t offset) {
    while (offset > 0 && text[offset - 1] != '\n') {
        offset--;
    }
    return offset;
}

static int32_t ClayWidgets__LineEnd(const char *text, int32_t length, int32_t offset) {
    while (offset < length && text[offset] != '\n') {
        offset++;
    }
    return offset;
}

// Where the visual row starting at rowStart ends (exclusive; the next row
// starts there), greedily fitting whole words into availWidth. Spaces never
// force a wrap - they ride at the end of the row (and may hang past the
// right edge, as in mainstream editors); a single word wider than the row
// breaks at character granularity. Recomputed on the fly each frame - the
// measure cost is one call per word - a wrap cache is the known optimization
// if large documents ever need it.
static int32_t ClayWidgets__NextRowBreak(
    ClayWidgets_Context *ctx,
    const char *text,
    int32_t lineEnd,
    int32_t rowStart,
    float availWidth
) {
    if (rowStart >= lineEnd || availWidth >= CLAY_WIDGETS__NO_WRAP_WIDTH) {
        return lineEnd;
    }
    if (ClayWidgets__MeasureWidth(ctx, text + rowStart, lineEnd - rowStart) <= availWidth) {
        return lineEnd;
    }

    int32_t i = rowStart;
    for (;;) {
        while (i < lineEnd && text[i] == ' ') {
            i++;
        }
        if (i >= lineEnd) {
            return lineEnd; // only spaces left; they hang on this row
        }
        int32_t wordStart = i;
        while (i < lineEnd && text[i] != ' ') {
            i = ClayWidgets__Utf8NextBoundary(text, lineEnd, i);
        }
        if (ClayWidgets__MeasureWidth(ctx, text + rowStart, i - rowStart) > availWidth) {
            if (wordStart > rowStart) {
                return wordStart; // wrap before this word; its leading spaces stay behind
            }
            // The row's first word alone overflows: fit as many characters as
            // possible, always keeping at least one so rows make progress.
            int32_t fit = ClayWidgets__Utf8NextBoundary(text, lineEnd, rowStart);
            for (;;) {
                int32_t next = ClayWidgets__Utf8NextBoundary(text, lineEnd, fit);
                if (next <= fit || next > i) {
                    break;
                }
                if (ClayWidgets__MeasureWidth(ctx, text + rowStart, next - rowStart) > availWidth) {
                    break;
                }
                fit = next;
            }
            return fit;
        }
    }
}

// A caret offset exactly at a wrap break belongs to the FOLLOWING row (it
// renders at that row's start). A vertical move or click that would land
// there steps back one character so the caret stays on the row the user
// aimed at; proper caret affinity is the known follow-up.
static int32_t ClayWidgets__AvoidWrapBreak(
    const char *text,
    int32_t target,
    int32_t rowStart,
    int32_t rowEnd,
    int32_t hardLineEnd
) {
    if (target == rowEnd && rowEnd < hardLineEnd && target > rowStart) {
        return ClayWidgets__Utf8PrevBoundary(text, target);
    }
    return target;
}

// Global visual-row index containing `offset`, and that row's start offset -
// the caret's y and x for caret-follow scrolling.
static int32_t ClayWidgets__RowIndexForOffset(
    ClayWidgets_Context *ctx,
    const char *text,
    int32_t length,
    int32_t offset,
    float availWidth,
    int32_t *rowStartOut
) {
    int32_t lineStart = 0;
    int32_t row = 0;
    for (;;) {
        int32_t lineEnd = ClayWidgets__LineEnd(text, length, lineStart);
        int32_t rowStart = lineStart;
        for (;;) {
            int32_t rowEnd = ClayWidgets__NextRowBreak(ctx, text, lineEnd, rowStart, availWidth);
            bool lastRowOfLine = rowEnd >= lineEnd;
            if (offset <= lineEnd && (offset < rowEnd || lastRowOfLine)) {
                *rowStartOut = rowStart;
                return row;
            }
            row++;
            if (lastRowOfLine) {
                break;
            }
            rowStart = rowEnd;
        }
        if (lineEnd >= length) {
            *rowStartOut = lineStart;
            return row > 0 ? row - 1 : 0; // offset past the end: clamp to the last row
        }
        lineStart = lineEnd + 1;
    }
}

// Maps a pointer position to a byte offset: the vertical hit picks the
// visual row (clamped to the first/last row), the horizontal hit picks the
// column within it. Origin and scroll offsets are the content clip's.
static int32_t ClayWidgets__TextAreaHit(
    ClayWidgets_Context *ctx,
    const char *buffer,
    int32_t length,
    float mouseX,
    float mouseY,
    Clay_BoundingBox contentBox,
    float scrollOffsetX,
    float scrollOffsetY,
    float lineHeight,
    float availWidth
) {
    float localY = mouseY - contentBox.y - scrollOffsetY;
    int32_t targetRow = (localY >= 0.0f && lineHeight > 0.0f) ? (int32_t)(localY / lineHeight) : 0;
    if (targetRow < 0) {
        targetRow = 0;
    }
    float localX = mouseX - contentBox.x - scrollOffsetX;

    int32_t lineStart = 0;
    int32_t row = 0;
    for (;;) {
        int32_t lineEnd = ClayWidgets__LineEnd(buffer, length, lineStart);
        int32_t rowStart = lineStart;
        for (;;) {
            int32_t rowEnd = ClayWidgets__NextRowBreak(ctx, buffer, lineEnd, rowStart, availWidth);
            bool lastRowOfLine = rowEnd >= lineEnd;
            bool lastRowOfDoc = lastRowOfLine && lineEnd >= length;
            if (row == targetRow || lastRowOfDoc) {
                int32_t hit = rowStart + ClayWidgets__FindCursorFromLocalX(
                    ctx, buffer + rowStart, rowEnd - rowStart, localX);
                return ClayWidgets__AvoidWrapBreak(buffer, hit, rowStart, rowEnd, lineEnd);
            }
            row++;
            if (lastRowOfLine) {
                break;
            }
            rowStart = rowEnd;
        }
        lineStart = lineEnd + 1;
    }
}

bool ClayWidgets_TextArea(
    ClayWidgets_Context *ctx,
    Clay_ElementId id,
    Clay_String label,
    char *buffer,
    int32_t capacity,
    ClayWidgets_TextAreaOptions options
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
    const float caretPad = 2.0f;
    Clay_ElementId fieldId = ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsTextAreaField"), 0);
    Clay_ElementId contentId = ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsTextAreaContent"), 0);
    Clay_ElementId scrollTrackId = ClayWidgets__ChildId(contentId, CLAY_STRING("ClayWidgetsScrollBarTrack"), 0);

    Clay_Dimensions lineMetrics = ClayWidgets__MeasureSlice(ctx, "Ag", 2);
    float lineHeight = lineMetrics.height > 0.0f ? lineMetrics.height : (float)fontSize;

    // The scrollbar emitted below overwrites the I-beam with the pointer
    // cursor when its thumb is hovered.
    ClayWidgets__EditFocusState focus = ClayWidgets__EditFocus(ctx, id, buffer, length);
    bool over = focus.over;
    bool focused = focus.focused;
    bool justFocused = focus.justFocused;
    int32_t prevCursor = ctx->textCursor;
    int32_t prevAnchor = ctx->textSelectionAnchor;

    // Last frame's geometry and retained scroll offsets, for pointer hits and
    // caret-follow. One frame of lag, like all pointer queries in this
    // library - a resize re-wraps on the next frame.
    Clay_ElementData contentData = Clay_GetElementData(contentId);
    Clay_ScrollContainerData scrollData = Clay_GetScrollContainerData(contentId);
    float scrollOffsetX = (scrollData.found && scrollData.scrollPosition) ? scrollData.scrollPosition->x : 0.0f;
    float scrollOffsetY = (scrollData.found && scrollData.scrollPosition) ? scrollData.scrollPosition->y : 0.0f;

    // The soft-wrap width. noWrap - and the first frame, before geometry
    // exists - uses the effectively-infinite width, making every hard line a
    // single visual row.
    float wrapWidth = CLAY_WIDGETS__NO_WRAP_WIDTH;
    if (!options.noWrap && contentData.found && contentData.boundingBox.width > lineHeight) {
        wrapWidth = contentData.boundingBox.width - caretPad;
    }

    // Only the focused editor owns wheel scrolling. Inactive editors and
    // editors whose content fits pass the wheel to their enclosing panel.
    bool canScrollVertically = scrollData.found
        && scrollData.contentDimensions.height > scrollData.scrollContainerDimensions.height + 0.5f;
    ClayWidgets__RegisterWheelRoute(ctx, contentId,
        canScrollVertically && !options.disabled ? id.id : 0);

    // Clicks on the scrollbar drag the thumb (scroll-bar.h); they must not
    // also re-place the caret underneath it.
    bool pressedInside = focused && contentData.found && ctx->input.pointerPressed && over
        && !Clay_PointerOver(scrollTrackId);
    if (focused && contentData.found && ClayWidgets__EditPointerActive(ctx, pressedInside)) {
        int32_t hit = ClayWidgets__TextAreaHit(ctx, buffer, length,
            ctx->input.mouseX, ctx->input.mouseY, contentData.boundingBox,
            scrollOffsetX, scrollOffsetY, lineHeight, wrapWidth);
        ClayWidgets__EditPointer(ctx, id, buffer, length, pressedInside, hit);
    }
    if (ctx->input.pointerReleased) {
        ctx->textPointerSelecting = false;
    }

    ClayWidgets__EditTransaction transaction = {0};
    if (focused) {
        transaction = ClayWidgets__BeginEdit(ctx, id, buffer, &length, capacity, options.readOnly,
            options.history, options.validate, options.result);
        bool extend = ctx->input.shiftDown;
        ClayWidgets__EditMoveKeys(ctx, buffer, length);

        // Up/Down move by visual row (a wrapped hard line is several rows),
        // keeping the caret's preferred horizontal position: stepping through
        // a short row and back into a long one returns the caret to its
        // original column, like every editor. MoveCaret clears the preferred
        // X (any horizontal motion invalidates it), so it is re-stamped after
        // the move.
        if (ctx->input.keyUp || ctx->input.keyDown) {
            int32_t lineStart = ClayWidgets__LineStart(buffer, ctx->textCursor);
            int32_t lineEnd = ClayWidgets__LineEnd(buffer, length, ctx->textCursor);

            // The caret's row within its hard line, tracking the previous
            // row's start for Up.
            int32_t rowStart = lineStart;
            int32_t prevRowStart = -1;
            int32_t rowEnd;
            for (;;) {
                rowEnd = ClayWidgets__NextRowBreak(ctx, buffer, lineEnd, rowStart, wrapWidth);
                if (ctx->textCursor < rowEnd || rowEnd >= lineEnd) {
                    break;
                }
                prevRowStart = rowStart;
                rowStart = rowEnd;
            }

            float caretX = ctx->textPreferredX >= 0.0f
                ? ctx->textPreferredX
                : ClayWidgets__MeasureWidth(ctx, buffer + rowStart, ctx->textCursor - rowStart);
            int32_t target;
            bool jumpedToBoundary = false; // Up on the first row / Down on the last
            if (ctx->input.keyUp) {
                if (prevRowStart >= 0) {
                    // Previous row of the same hard line.
                    target = prevRowStart + ClayWidgets__FindCursorFromLocalX(
                        ctx, buffer + prevRowStart, rowStart - prevRowStart, caretX);
                    target = ClayWidgets__AvoidWrapBreak(buffer, target, prevRowStart, rowStart, lineEnd);
                } else if (lineStart == 0) {
                    target = 0; // no row above: go to the very start
                    jumpedToBoundary = true;
                } else {
                    // Last row of the previous hard line.
                    int32_t prevLineEnd = lineStart - 1;
                    int32_t prevRow = ClayWidgets__LineStart(buffer, prevLineEnd);
                    for (;;) {
                        int32_t prevRowEnd = ClayWidgets__NextRowBreak(ctx, buffer, prevLineEnd, prevRow, wrapWidth);
                        if (prevRowEnd >= prevLineEnd) {
                            break;
                        }
                        prevRow = prevRowEnd;
                    }
                    target = prevRow + ClayWidgets__FindCursorFromLocalX(
                        ctx, buffer + prevRow, prevLineEnd - prevRow, caretX);
                }
            } else {
                if (rowEnd < lineEnd) {
                    // Next row of the same hard line.
                    int32_t nextRowEnd = ClayWidgets__NextRowBreak(ctx, buffer, lineEnd, rowEnd, wrapWidth);
                    target = rowEnd + ClayWidgets__FindCursorFromLocalX(
                        ctx, buffer + rowEnd, nextRowEnd - rowEnd, caretX);
                    target = ClayWidgets__AvoidWrapBreak(buffer, target, rowEnd, nextRowEnd, lineEnd);
                } else if (lineEnd >= length) {
                    target = length; // no row below: go to the very end
                    jumpedToBoundary = true;
                } else {
                    // First row of the next hard line.
                    int32_t nextStart = lineEnd + 1;
                    int32_t nextLineEnd = ClayWidgets__LineEnd(buffer, length, nextStart);
                    int32_t nextRowEnd = ClayWidgets__NextRowBreak(ctx, buffer, nextLineEnd, nextStart, wrapWidth);
                    target = nextStart + ClayWidgets__FindCursorFromLocalX(
                        ctx, buffer + nextStart, nextRowEnd - nextStart, caretX);
                    target = ClayWidgets__AvoidWrapBreak(buffer, target, nextStart, nextRowEnd, nextLineEnd);
                }
            }
            ClayWidgets__MoveCaret(ctx, target, extend);
            // The boundary jump is a horizontal move (the caret lands at the
            // document start/end column), so it forfeits the remembered
            // column - matching mainstream editors.
            if (!jumpedToBoundary) {
                ctx->textPreferredX = caretX;
            }
        }

        if (ctx->input.keyHome) {
            ClayWidgets__MoveCaret(ctx, (ctx->input.controlDown ? 0 : ClayWidgets__LineStart(buffer, ctx->textCursor)), extend);
        }

        if (ctx->input.keyEnd) {
            ClayWidgets__MoveCaret(ctx, (ctx->input.controlDown ? length : ClayWidgets__LineEnd(buffer, length, ctx->textCursor)), extend);
        }

        if (ClayWidgets__EditChangeKeys(ctx, buffer, &length, capacity, true)) {
            changed = true;
        }

        if (ctx->input.keyEnter && !ctx->input.controlDown) {
            if (ClayWidgets__InsertTextAtCaret(ctx, buffer, &length, capacity, "\n", 1)) {
                changed = true;
            }
        }

        changed = ClayWidgets__EndEdit(ctx, buffer, &length, changed, options.history, options.validate,
            options.validationUserData, options.result, transaction, true, options.readOnly);

        if (ctx->input.keyEscape) {
            ctx->focusedId = 0;
            ctx->textPointerSelecting = false;
            focused = false;
        }
    }

    // Scroll the caret into view whenever it moved or the text changed - and
    // only then, so wheel-scrolling away from the caret isn't fought. Uses
    // last frame's container geometry; a large jump settles over two frames.
    bool caretMoved = focused
        && (justFocused || changed || ctx->textCursor != prevCursor || ctx->textSelectionAnchor != prevAnchor);
    if (caretMoved && scrollData.found && scrollData.scrollPosition) {
        float viewWidth = scrollData.scrollContainerDimensions.width;
        float viewHeight = scrollData.scrollContainerDimensions.height;
        int32_t caretRowStart = 0;
        int32_t caretRow = ClayWidgets__RowIndexForOffset(ctx, buffer, length, ctx->textCursor,
            wrapWidth, &caretRowStart);
        float caretX = ClayWidgets__MeasureWidth(ctx, buffer + caretRowStart, ctx->textCursor - caretRowStart);
        float caretTop = (float)caretRow * lineHeight;

        if (viewHeight > 0.0f) {
            float y = scrollData.scrollPosition->y;
            if (caretTop < -y) {
                y = -caretTop;
            } else if (caretTop + lineHeight > -y + viewHeight) {
                y = -(caretTop + lineHeight - viewHeight);
            }
            scrollData.scrollPosition->y = ClayWidgets__Clamp(y, -1.0e9f, 0.0f);
        }
        if (viewWidth > 0.0f) {
            float x = scrollData.scrollPosition->x;
            if (caretX < -x + caretPad) {
                x = -(caretX - caretPad);
            } else if (caretX > -x + viewWidth - caretPad) {
                x = -(caretX - viewWidth + caretPad);
            }
            scrollData.scrollPosition->x = ClayWidgets__Clamp(x, -1.0e9f, 0.0f);
        }
    }

    float fieldHeight = options.height > 0.0f
        ? options.height
        : lineHeight * 5.0f + (float)(ctx->theme.spacing.sm * 2);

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

        // Outer field owns the background, rounding and border; the clip lives
        // on the inner content element for the same border-shaving reason as
        // the single-line input.
        CLAY(fieldId, {
            .layout = {
                .sizing = {
                    .width = CLAY_SIZING_GROW(0),
                    .height = CLAY_SIZING_FIXED(fieldHeight),
                },
                .padding = {
                    .left = ctx->theme.spacing.md,
                    .right = (uint16_t)(ctx->theme.spacing.md + (ClayWidgets__IsBeveled(ctx) ? ClayWidgets__ScrollBarWidth(ctx) : 0)),
                    .top = ctx->theme.spacing.sm,
                    .bottom = ctx->theme.spacing.sm,
                },
            },
            .backgroundColor = ClayWidgets__FieldFill(ctx, focused),
            .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusMd),
            .border = ClayWidgets__Border(ctx, focused ? ctx->theme.focusRingColor : ctx->theme.borderColor),
        }) {
            // The content element is a genuine Clay scroll container on both
            // axes; the scroll-aware Begin stamps clip.childOffset from its
            // own retained offset after opening.
            ClayWidgets__BeginScrollElement(contentId, CLAY__INIT(Clay_ElementDeclaration) {
                .layout = {
                    .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_GROW(0) },
                    .layoutDirection = CLAY_TOP_TO_BOTTOM,
                },
                .clip = { .horizontal = true, .vertical = true },
            });

            int32_t selStart = 0;
            int32_t selEnd = 0;
            bool showSelection = focused && ClayWidgets__HasSelection(ctx) && length > 0;
            if (showSelection) {
                ClayWidgets__SelectionRange(ctx, &selStart, &selEnd);
            }
            bool showCaret = focused && ((int32_t)(ctx->caretBlinkTime * 2.0f) % 2 == 0);
            const int16_t overlayZ = ClayWidgets__OverlayZ(ctx, 1);

            // A floating overlay is scissored to a single clip rectangle in
            // Clay - the content clip's box - so an enclosing scroll panel's
            // clip does NOT apply to it. When the field straddles a panel
            // edge, clamp the selection and caret overlays vertically to the
            // panel's box by hand so they can't paint past an edge the field
            // itself is clipped to. (The scrollbar handles the same problem
            // with CLAY_CLIP_TO_ATTACHED_PARENT; see scroll-bar.h.)
            float overlayClampMinY = -3.4e38f;
            float overlayClampMaxY = 3.4e38f;
            {
                Clay_ElementData panelClipData = Clay_GetElementData(ClayWidgets__CurrentScrollPanel(ctx));
                if (panelClipData.found) {
                    overlayClampMinY = panelClipData.boundingBox.y;
                    overlayClampMaxY = panelClipData.boundingBox.y + panelClipData.boundingBox.height;
                }
            }

            int32_t lineStart = 0;
            int32_t globalRow = 0;
            for (;;) {
                int32_t lineEnd = ClayWidgets__LineEnd(buffer, length, lineStart);
                int32_t rowStart = lineStart;
                for (;;) {
                    int32_t rowEnd = ClayWidgets__NextRowBreak(ctx, buffer, lineEnd, rowStart, wrapWidth);
                    bool lastRowOfLine = rowEnd >= lineEnd;
                    // A caret at a wrap break belongs to the following row;
                    // one at the hard line end belongs to the line's last row.
                    bool caretOnRow = showCaret
                        && ctx->textCursor >= rowStart
                        && (ctx->textCursor < rowEnd || (lastRowOfLine && ctx->textCursor == rowEnd));

                    // This row's overlay slice after the panel clamp: the y
                    // offset within the row and the clamped height. Uses last
                    // frame's content origin, like all geometry queries here.
                    float overlayTop = 0.0f;
                    float overlayHeight = lineHeight;
                    if (contentData.found) {
                        float rowTop = contentData.boundingBox.y + scrollOffsetY + (float)globalRow * lineHeight;
                        float visibleTop = rowTop < overlayClampMinY ? overlayClampMinY : rowTop;
                        float visibleBottom = (rowTop + lineHeight) > overlayClampMaxY ? overlayClampMaxY : (rowTop + lineHeight);
                        overlayTop = visibleTop - rowTop;
                        overlayHeight = visibleBottom - visibleTop;
                    }
                    bool overlayVisible = overlayHeight > 0.0f;

                    CLAY_AUTO_ID({
                        .layout = {
                            .sizing = { .width = CLAY_SIZING_FIT(0, 0), .height = CLAY_SIZING_FIXED(lineHeight) },
                        },
                    }) {
                        // Selection first so the text paints over it. Rendered
                        // per row: partial on the boundary rows, full otherwise.
                        // A selected empty row has no visible rect (zero width).
                        if (overlayVisible && showSelection && selEnd > rowStart && selStart <= rowEnd) {
                            int32_t from = ClayWidgets__MaxI32(selStart, rowStart);
                            int32_t to = ClayWidgets__MinI32(selEnd, rowEnd);
                            float fromX = ClayWidgets__MeasureWidth(ctx, buffer + rowStart, from - rowStart);
                            float toX = ClayWidgets__MeasureWidth(ctx, buffer + rowStart, to - rowStart);
                            if (toX > fromX) {
                                CLAY_AUTO_ID({
                                    .layout = {
                                        .sizing = {
                                            .width = CLAY_SIZING_FIXED(toX - fromX),
                                            .height = CLAY_SIZING_FIXED(overlayHeight),
                                        },
                                    },
                                    .backgroundColor = ctx->theme.accentMutedColor,
                                    .cornerRadius = CLAY_CORNER_RADIUS(3),
                                    .floating = {
                                        .offset = { fromX, overlayTop },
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

                        if (rowEnd > rowStart) {
                            Clay_String rowText = {0};
                            rowText.chars = buffer + rowStart;
                            rowText.length = rowEnd - rowStart;
                            rowText.isStaticallyAllocated = false;
                            CLAY_TEXT(rowText, {
                                .textColor = options.disabled ? ctx->theme.textMutedColor : ctx->theme.textColor,
                                .fontId = fontId,
                                .fontSize = fontSize,
                                .wrapMode = CLAY_TEXT_WRAP_NONE,
                            });
                        } else if (length == 0 && options.placeholder) {
                            CLAY_TEXT(ClayWidgets__StringFromCString(options.placeholder), {
                                .textColor = ctx->theme.textMutedColor,
                                .fontId = fontId,
                                .fontSize = fontSize,
                                .wrapMode = CLAY_TEXT_WRAP_NONE,
                            });
                        }

                        if (caretOnRow && overlayVisible) {
                            float caretX = ClayWidgets__MeasureWidth(ctx, buffer + rowStart, ctx->textCursor - rowStart);
                            CLAY_AUTO_ID({
                                .layout = {
                                    .sizing = {
                                        .width = CLAY_SIZING_FIXED(1),
                                        .height = CLAY_SIZING_FIXED(overlayHeight),
                                    },
                                },
                                .backgroundColor = ctx->theme.textColor,
                                .floating = {
                                    .offset = { caretX, overlayTop },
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

                    globalRow++;
                    if (lastRowOfLine) {
                        break;
                    }
                    rowStart = rowEnd;
                }

                if (lineEnd >= length) {
                    break;
                }
                lineStart = lineEnd + 1;
            }

            ClayWidgets__EndElement(); // content clip

            if (ClayWidgets__IsBeveled(ctx)) ClayWidgets__ScrollBarAt(ctx, contentId, ClayWidgets__ScrollBarWidth(ctx), false);
            else ClayWidgets_ScrollBar(ctx, contentId);
        }
    }

    ClayWidgets_SemanticNode semantic = {0};
    semantic.id = id; semantic.role = CLAY_WIDGETS_ROLE_TEXT_FIELD; semantic.label = label;
    semantic.value = CLAY__INIT(Clay_String) { .length = length, .chars = buffer };
    semantic.readOnly = options.readOnly;
    ClayWidgets_Semantic(ctx, semantic);
    if (focused && !options.readOnly) {
        int32_t rowStart = 0;
        int32_t row = ClayWidgets__RowIndexForOffset(ctx,buffer,length,ctx->textCursor,wrapWidth,&rowStart);
        float x = ClayWidgets__MeasureWidth(ctx,buffer+rowStart,ctx->textCursor-rowStart);
        float y = row * lineHeight;
        if (scrollData.found && scrollData.scrollPosition) { x += scrollData.scrollPosition->x; y += scrollData.scrollPosition->y; }
        ClayWidgets__Composition(ctx,contentId,x,y,lineHeight);
    }
    ClayWidgets_EndDisabled(ctx);
    return changed;
}

#endif

#endif
