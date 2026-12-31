#ifndef CLAY_WIDGETS_TEXT_EDIT_H
#define CLAY_WIDGETS_TEXT_EDIT_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before text-edit.h"
#endif

// Shared editing machinery for the text input and the text area.

#ifdef CLAY_WIDGETS_IMPLEMENTATION
#include <stdlib.h>

static int32_t ClayWidgets__WordLeft(const char *text, int32_t cursor) {
    while (cursor > 0 && !ClayWidgets__IsWordByte((unsigned char)text[ClayWidgets__Utf8PrevBoundary(text, cursor)])) cursor = ClayWidgets__Utf8PrevBoundary(text, cursor);
    while (cursor > 0 && ClayWidgets__IsWordByte((unsigned char)text[ClayWidgets__Utf8PrevBoundary(text, cursor)])) cursor = ClayWidgets__Utf8PrevBoundary(text, cursor);
    return cursor;
}
static int32_t ClayWidgets__WordRight(const char *text, int32_t length, int32_t cursor) {
    while (cursor < length && ClayWidgets__IsWordByte((unsigned char)text[cursor])) cursor = ClayWidgets__Utf8NextBoundary(text, length, cursor);
    while (cursor < length && !ClayWidgets__IsWordByte((unsigned char)text[cursor])) cursor = ClayWidgets__Utf8NextBoundary(text, length, cursor);
    return cursor;
}

typedef struct ClayWidgets__EditTransaction {
    ClayWidgets_Input input;
    char *before;
    int32_t cursor, anchor;
    bool historyMoved;
    int32_t historyPosition;
} ClayWidgets__EditTransaction;

static void ClayWidgets__StoreSnapshot(ClayWidgets_TextSnapshot *snapshot, ClayWidgets_Context *ctx, const char *text) {
    strcpy(snapshot->text, text);
    snapshot->cursor = ctx->textCursor;
    snapshot->anchor = ctx->textSelectionAnchor;
}

static ClayWidgets__EditTransaction ClayWidgets__BeginEdit(ClayWidgets_Context *ctx, Clay_ElementId id,
    char *buffer, int32_t *length, int32_t capacity, bool readOnly, ClayWidgets_TextHistory *history,
    ClayWidgets_ValidateTextFunction validate, ClayWidgets_EditResult *result) {
    ClayWidgets__EditTransaction tx = {0};
    ctx->shortcutsBlocked = true; // The focused editor owns this frame's keystrokes.
    tx.input = ctx->input; tx.cursor = ctx->textCursor; tx.anchor = ctx->textSelectionAnchor;
    ctx->clipboardFailed = false;
    if (validate && !readOnly) {
        tx.before = (char *)malloc((size_t)*length + 1);
        if (tx.before) memcpy(tx.before, buffer, (size_t)*length + 1);
        else { readOnly = true; if (result) result->rejected = true; }
    }
    if (history && *length < CLAY_WIDGETS_HISTORY_BYTES) {
        if (history->id != id.id || history->count <= 0 || history->count > CLAY_WIDGETS_HISTORY_DEPTH
            || history->position < 0 || history->position >= history->count
            || strcmp(history->entries[history->position].text, buffer)) {
            history->id = id.id; history->count = 1; history->position = 0;
            ClayWidgets__StoreSnapshot(&history->entries[0], ctx, buffer);
        } else {
            ClayWidgets_TextSnapshot *current = &history->entries[history->position];
            current->cursor = ctx->textCursor;
            current->anchor = ctx->textSelectionAnchor;
        }
        tx.historyPosition = history->position;
        if (!readOnly && ctx->input.compositionLength <= 0 && (ctx->input.keyUndo || ctx->input.keyRedo)) {
            int32_t pos = history->position + (ctx->input.keyUndo ? -1 : 1);
            if (pos >= 0 && pos < history->count && (int32_t)strlen(history->entries[pos].text) < capacity) {
                history->position = pos; tx.historyMoved = true;
                strcpy(buffer, history->entries[pos].text); *length = (int32_t)strlen(buffer);
                ClayWidgets__MoveCaret(ctx, history->entries[pos].cursor, false);
                ctx->textSelectionAnchor = history->entries[pos].anchor;
            }
        }
    } else if (history) {
        history->count = 0;
        if (result) result->historyUnavailable = true;
    }
    if (readOnly || tx.historyMoved || ctx->input.compositionLength > 0) {
        ctx->input.keyBackspace = ctx->input.keyDelete = ctx->input.keyCut = ctx->input.keyPaste = false;
        ctx->input.keyEnter = false;
        ctx->input.textUtf8Length = 0;
    }
    return tx;
}

static bool ClayWidgets__EndEdit(ClayWidgets_Context *ctx, char *buffer, int32_t *length, bool changed,
    ClayWidgets_TextHistory *history, ClayWidgets_ValidateTextFunction validate, void *data,
    ClayWidgets_EditResult *result, ClayWidgets__EditTransaction tx, bool multiline, bool readOnly) {
    changed = changed || tx.historyMoved;
    if (changed && validate && tx.before && !validate(buffer, *length, data)) {
        strcpy(buffer, tx.before); *length = (int32_t)strlen(buffer);
        ctx->textCursor = tx.cursor; ctx->textSelectionAnchor = tx.anchor;
        if (history && tx.historyMoved) history->position = tx.historyPosition;
        changed = false;
        if (result) result->rejected = true;
    }
    free(tx.before);
    if (changed && history && !tx.historyMoved) {
        if (*length < CLAY_WIDGETS_HISTORY_BYTES && history->count > 0) {
            history->count = history->position + 1;
            if (history->count == CLAY_WIDGETS_HISTORY_DEPTH) {
                memmove(history->entries, history->entries + 1, sizeof(history->entries[0]) * (CLAY_WIDGETS_HISTORY_DEPTH - 1));
                history->count--;
            }
            history->position = history->count++;
            ClayWidgets__StoreSnapshot(&history->entries[history->position], ctx, buffer);
        } else { history->count = 0; if (result) result->historyUnavailable = true; }
    }
    if (result) {
        result->changed = changed;
        result->clipboardFailed = ctx->clipboardFailed;
        result->submitted = !readOnly && tx.input.compositionLength <= 0 && tx.input.keyEnter && (!multiline || tx.input.controlDown);
        result->cancelled = tx.input.keyEscape;
    }
    ctx->input = tx.input;
    return changed;
}

typedef struct ClayWidgets__EditFocusState {
    bool over, focused, justFocused;
} ClayWidgets__EditFocusState;

// Focus bookkeeping for an editor: the I-beam cursor, Tab registration, blur
// on a press elsewhere, and - once focused - claiming the context's single
// caret/selection and keeping it on UTF-8 boundaries inside the buffer.
static ClayWidgets__EditFocusState ClayWidgets__EditFocus(ClayWidgets_Context *ctx, Clay_ElementId id,
    const char *buffer, int32_t length) {
    ClayWidgets__EditFocusState state = {0};
    state.over = ClayWidgets_Hovered(ctx, id);
    // I-beam over the editable text, held through a drag-selection even when
    // the pointer leaves the field.
    if (state.over || (ctx->textInputId == id.id && ctx->textPointerSelecting)) {
        ClayWidgets_SetCursor(ctx, CLAY_WIDGETS_CURSOR_TEXT);
    }
    ClayWidgets_RegisterFocusable(ctx, id, state.over);
    if (ctx->input.pointerPressed && !state.over && ctx->focusedId == id.id) {
        ctx->focusedId = 0;
    }
    state.focused = ctx->focusedId == id.id;

    if (state.focused) ctx->declaredEditorId = id.id;
    state.justFocused = state.focused && ctx->textInputId != id.id;
    if (state.justFocused) {
        ctx->textInputId = id.id;
        ctx->textCursor = length;
        ctx->textSelectionAnchor = length;
        ctx->textScrollX = 0.0f;
        ctx->textPreferredX = -1.0f;
        ctx->textPointerSelecting = false;
        ctx->caretBlinkTime = 0.0f;
    }
    if (ctx->textInputId == id.id) {
        ClayWidgets__ClampSelectionToLength(ctx, length);
        while (ctx->textCursor > 0 && ctx->textCursor < length && ClayWidgets__IsUtf8ContinuationByte((unsigned char)buffer[ctx->textCursor])) --ctx->textCursor;
        while (ctx->textSelectionAnchor > 0 && ctx->textSelectionAnchor < length && ClayWidgets__IsUtf8ContinuationByte((unsigned char)buffer[ctx->textSelectionAnchor])) --ctx->textSelectionAnchor;
    }
    return state;
}

// True when the pointer is placing or dragging the caret this frame, i.e. when
// the editor should hit-test the pointer and call ClayWidgets__EditPointer.
static bool ClayWidgets__EditPointerActive(const ClayWidgets_Context *ctx, bool pressedInside) {
    return pressedInside || (ctx->input.pointerDown && ctx->textPointerSelecting);
}

// Pointer selection. `hit` is the byte offset under the pointer, which each
// editor finds its own way. A press places the caret (Shift extends) and
// starts a drag-selection; a double click selects the word instead; a drag
// extends the selection to `hit`.
static void ClayWidgets__EditPointer(ClayWidgets_Context *ctx, Clay_ElementId id, const char *buffer,
    int32_t length, bool pressedInside, int32_t hit) {
    if (!pressedInside) {
        ClayWidgets__MoveCaret(ctx, hit, true);
        return;
    }
    bool isDoubleClick = ClayWidgets__WasDoubleClick(ctx, id.id);
    ClayWidgets__RecordClick(ctx, id.id);

    int32_t wordStart = 0;
    int32_t wordEnd = 0;
    if (isDoubleClick && length > 0) {
        ClayWidgets__FindWordBounds(buffer, length, hit, &wordStart, &wordEnd);
    }
    if (wordEnd > wordStart) {
        ctx->textSelectionAnchor = wordStart;
        ctx->textCursor = wordEnd;
        ctx->textPreferredX = -1.0f;
        ctx->textPointerSelecting = false;
        ctx->caretBlinkTime = 0.0f;
    } else {
        ClayWidgets__MoveCaret(ctx, hit, ctx->input.shiftDown);
        ctx->textPointerSelecting = true;
    }
}

// Caret keys both editors share: select all, and Left/Right by character or
// (with Control) by word, collapsing a selection to its near edge first.
// Home/End and vertical movement differ per editor and follow this call.
static void ClayWidgets__EditMoveKeys(ClayWidgets_Context *ctx, const char *buffer, int32_t length) {
    bool extend = ctx->input.shiftDown;
    bool hadSelection = ClayWidgets__HasSelection(ctx);
    int32_t selStart = 0;
    int32_t selEnd = 0;
    ClayWidgets__SelectionRange(ctx, &selStart, &selEnd);

    if (ctx->input.keySelectAll && length > 0) {
        ctx->textSelectionAnchor = 0;
        ctx->textCursor = length;
        ctx->textPreferredX = -1.0f;
        ctx->caretBlinkTime = 0.0f;
    }

    if (ctx->input.keyLeft) {
        int32_t target = (hadSelection && !extend)
            ? selStart
            : (ctx->input.controlDown ? ClayWidgets__WordLeft(buffer, ctx->textCursor) : ClayWidgets__Utf8PrevBoundary(buffer, ctx->textCursor));
        ClayWidgets__MoveCaret(ctx, target, extend);
    }

    if (ctx->input.keyRight) {
        int32_t target = (hadSelection && !extend)
            ? selEnd
            : (ctx->input.controlDown ? ClayWidgets__WordRight(buffer, length, ctx->textCursor) : ClayWidgets__Utf8NextBoundary(buffer, length, ctx->textCursor));
        ClayWidgets__MoveCaret(ctx, target, extend);
    }
}

// Pastes the clipboard at the caret, replacing any selection. A single-line
// field takes the text up to the first line break; a multi-line one takes it
// all, with CR and CRLF normalized to LF.
static bool ClayWidgets__EditPaste(ClayWidgets_Context *ctx, char *buffer, int32_t *length, int32_t capacity, bool multiline) {
    const char *clip = ctx->getClipboardText ? ctx->getClipboardText(ctx->clipboardUserData) : NULL;
    if (!clip) {
        return false;
    }
    if (!multiline) {
        int32_t clipLength = 0;
        while (clip[clipLength] != '\0' && clip[clipLength] != '\n' && clip[clipLength] != '\r'
            && clipLength < capacity - 1) {
            clipLength++;
        }
        return ClayWidgets__InsertTextAtCaret(ctx, buffer, length, capacity, clip, clipLength);
    }

    int32_t start, end;
    ClayWidgets__SelectionRange(ctx, &start, &end);
    int32_t available = capacity - 1 - *length + (end - start);
    int32_t count = ClayWidgets__StrLenBounded(clip, available);
    char *normalized = NULL;
    if (memchr(clip, '\r', (size_t)count)) {
        // CRLF occupies one output byte. Keep reading until the normalized
        // prefix fills the available space, then insert it on a UTF-8 boundary.
        normalized = count <= (int32_t)sizeof(ctx->clipboardScratch)
            ? ctx->clipboardScratch : (char *)malloc((size_t)count);
        if (normalized) {
            int32_t written = 0;
            while (written < count && *clip) {
                char c = *clip++;
                if (c == '\r' && *clip == '\n') ++clip;
                normalized[written++] = c == '\r' ? '\n' : c;
            }
            count = written;
        } else {
            ctx->clipboardFailed = true;
            count = 0;
        }
        clip = normalized;
    }
    bool changed = ClayWidgets__InsertTextAtCaret(ctx, buffer, length, capacity, clip, count);
    if (normalized && normalized != ctx->clipboardScratch) free(normalized);
    return changed;
}

// Keys that change the text, shared by both editors: Backspace/Delete (by
// character, by word with Control, or the selection), copy/cut, paste and
// typed text. Returns true when the buffer changed. Enter differs per editor
// and follows this call.
static bool ClayWidgets__EditChangeKeys(ClayWidgets_Context *ctx, char *buffer, int32_t *length, int32_t capacity, bool multiline) {
    bool changed = false;

    if (ctx->input.keyBackspace) {
        if (ClayWidgets__DeleteSelection(buffer, length, ctx)) {
            changed = true;
        } else if (ctx->textCursor > 0) {
            int32_t from = ctx->input.controlDown ? ClayWidgets__WordLeft(buffer, ctx->textCursor) : ClayWidgets__Utf8PrevBoundary(buffer, ctx->textCursor);
            memmove(buffer + from, buffer + ctx->textCursor, (size_t)(*length - ctx->textCursor + 1));
            *length -= (ctx->textCursor - from);
            ClayWidgets__MoveCaret(ctx, from, false);
            changed = true;
        }
    }

    if (ctx->input.keyDelete) {
        if (ClayWidgets__DeleteSelection(buffer, length, ctx)) {
            changed = true;
        } else if (ctx->textCursor < *length) {
            int32_t to = ctx->input.controlDown ? ClayWidgets__WordRight(buffer, *length, ctx->textCursor) : ClayWidgets__Utf8NextBoundary(buffer, *length, ctx->textCursor);
            memmove(buffer + ctx->textCursor, buffer + to, (size_t)(*length - to + 1));
            *length -= (to - ctx->textCursor);
            ctx->caretBlinkTime = 0.0f;
            changed = true;
        }
    }

    // Clipboard, via the functions injected with ClayWidgets_SetClipboardFunctions
    // (ignored when none are set). Copy/cut act on the selection.
    if ((ctx->input.keyCopy || ctx->input.keyCut) && ClayWidgets__HasSelection(ctx)) {
        int32_t copyStart = 0;
        int32_t copyEnd = 0;
        ClayWidgets__SelectionRange(ctx, &copyStart, &copyEnd);
        bool copied = ClayWidgets__CopyToClipboard(ctx, buffer + copyStart, copyEnd - copyStart);
        if (copied && ctx->input.keyCut && ClayWidgets__DeleteSelection(buffer, length, ctx)) {
            changed = true;
        }
    }

    if (ctx->input.keyPaste && ClayWidgets__EditPaste(ctx, buffer, length, capacity, multiline)) {
        changed = true;
    }

    if (ctx->input.textUtf8 && ctx->input.textUtf8Length > 0
        && ClayWidgets__InsertTextAtCaret(ctx, buffer, length, capacity, ctx->input.textUtf8, ctx->input.textUtf8Length)) {
        changed = true;
    }
    return changed;
}

// Selection and caret rectangles float above the text and follow its parent's clip.
static void ClayWidgets__EditOverlay(ClayWidgets_Context *ctx, float x, float y,
    float width, float height, Clay_Color color, float radius) {
    CLAY_AUTO_ID({
        .layout = { .sizing = { .width = CLAY_SIZING_FIXED(width), .height = CLAY_SIZING_FIXED(height) } },
        .backgroundColor = color,
        .cornerRadius = CLAY_CORNER_RADIUS(radius),
        .floating = {
            .offset = { x, y },
            .zIndex = ClayWidgets__OverlayZ(ctx, 1),
            .attachPoints = { .element = CLAY_ATTACH_POINT_LEFT_TOP, .parent = CLAY_ATTACH_POINT_LEFT_TOP },
            .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH,
            .attachTo = CLAY_ATTACH_TO_PARENT,
            .clipTo = CLAY_CLIP_TO_ATTACHED_PARENT,
        },
    }) {}
}

static bool ClayWidgets__NeedsImeCaret(const ClayWidgets_Context *ctx) {
    return ctx->ime || (ctx->input.compositionUtf8 && ctx->input.compositionLength > 0);
}

static void ClayWidgets__Composition(ClayWidgets_Context *ctx, Clay_ElementId anchor, float x, float y, float height) {
    Clay_BoundingBox caret = Clay_GetElementData(anchor).boundingBox;
    caret.x += x; caret.y += y; caret.width = 1; caret.height = height;
    if (ctx->ime) ctx->ime(caret, ctx->input.compositionUtf8, ctx->input.compositionLength, ctx->input.compositionCursor, ctx->imeUserData);
    if (!ctx->input.compositionUtf8 || ctx->input.compositionLength <= 0) return;
    Clay_String preedit = { .length = ctx->input.compositionLength, .chars = ctx->input.compositionUtf8 };
    CLAY_AUTO_ID({ .layout={ .sizing={.width=CLAY_SIZING_FIT(0),.height=CLAY_SIZING_FIXED(height)} },
        .backgroundColor=ctx->theme.surfaceColor,
        .floating={ .offset={x,y},.parentId=anchor.id,.zIndex=ClayWidgets__OverlayZ(ctx,2),
            .attachPoints={.element=CLAY_ATTACH_POINT_LEFT_TOP,.parent=CLAY_ATTACH_POINT_LEFT_TOP},
            .pointerCaptureMode=CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH,
            .attachTo=CLAY_ATTACH_TO_ELEMENT_WITH_ID,.clipTo=CLAY_CLIP_TO_ATTACHED_PARENT },
        .border={ .color=ctx->theme.accentColor,.width={.bottom=1} } }) {
        ClayWidgets__TextLine(ctx, preedit, ctx->theme.textColor);
    }
}
#endif
#endif
