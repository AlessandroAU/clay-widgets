#ifndef CLAY_WIDGETS_CORE_H
#define CLAY_WIDGETS_CORE_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before core.h"
#endif

void ClayWidgets_Init(ClayWidgets_Context *ctx, ClayWidgets_Theme theme);
void ClayWidgets_SetMeasureTextFunction(ClayWidgets_Context *ctx, ClayWidgets_MeasureTextFunction measureText, void *userData);

// Optional: wire the platform clipboard (e.g. raylib's Get/SetClipboardText)
// so a focused text input supports copy/cut/paste. Without it those keys are
// ignored. `setText` returns false when the platform write fails, which a cut
// then treats as "keep the selection" (see ClayWidgets_EditResult).
void ClayWidgets_SetClipboardFunctions(
    ClayWidgets_Context *ctx,
    ClayWidgets_GetClipboardTextFunction getText,
    ClayWidgets_SetClipboardTextFunction setText,
    void *userData
);

// Optional: receive a message when a compile-time cap is exceeded at runtime
// (scratch strings, focus order, table columns, the state pool, decorations,
// wheel routes), once per category per frame.
// With no handler installed, the CLAY_WIDGETS_ASSERT backstop fires instead.
void ClayWidgets_SetErrorHandler(ClayWidgets_Context *ctx, ClayWidgets_ErrorHandlerFunction handler, void *userData);

void ClayWidgets_BeginFrame(
    ClayWidgets_Context *ctx,
    ClayWidgets_Input input,
    Clay_Dimensions layoutSize,
    bool enableDragScroll
);

// Retained per-widget state for immediate-mode widgets: returns `size` bytes
// of POD storage keyed by element id, zero-initialized the first time an id
// is seen and persistent across frames for as long as the id keeps requesting
// it (and pool pressure allows - slots whose id has stopped asking are
// recycled least-recently-used). This is the building block for stateful
// widgets that need more than the caller passes in: drag origins, hover
// timers, scroll offsets, caret state.
//
// Rules:
//  - `size` must fit CLAY_WIDGETS_STATE_SLOT_SIZE; the id must be nonzero.
//  - Call it with the same size for a given id every time; the block is raw
//    bytes, not versioned.
//  - Returns NULL when the request is invalid or every slot belongs to a
//    widget touched within the last frame (reported via the error handler);
//    callers must degrade gracefully - skip the stateful behavior, don't crash.
//  - Storage may be recycled once the id stops requesting it, so treat the
//    zeroed state as the "widget just (re)appeared" state, not an error.
void *ClayWidgets_GetState(ClayWidgets_Context *ctx, uint32_t id, int32_t size);

Clay_RenderCommandArray ClayWidgets_EndFrame(ClayWidgets_Context *ctx);

// The cursor the hovered widget wants this frame (pointer over buttons and
// other click targets, I-beam over editable text, default otherwise). Call
// after ClayWidgets_EndFrame and apply via the platform cursor API, e.g.:
//
//   switch (ClayWidgets_GetCursor(&ui)) {
//       case CLAY_WIDGETS_CURSOR_POINTER: SetMouseCursor(MOUSE_CURSOR_POINTING_HAND); break;
//       case CLAY_WIDGETS_CURSOR_TEXT:    SetMouseCursor(MOUSE_CURSOR_IBEAM); break;
//       default:                          SetMouseCursor(MOUSE_CURSOR_DEFAULT); break;
//   }
ClayWidgets_Cursor ClayWidgets_GetCursor(const ClayWidgets_Context *ctx);

// Inert, muted scope: widgets declared between Begin and End take no input,
// drop keyboard focus and draw greyed out when `disabled` is true. This is the
// one disabling mechanism - a widget's own `disabled` option opens the same
// scope around itself. Scopes nest, and a scope inside a disabled one stays
// disabled whatever it passes. Always pair Begin with End, also when
// `disabled` is false.
void ClayWidgets_BeginDisabled(ClayWidgets_Context *ctx, bool disabled);
void ClayWidgets_EndDisabled(ClayWidgets_Context *ctx);

// Ask for a classic 3D edge on the element with this id, painted by EndFrame
// into the render command array (see ClayWidgets_Edge). A no-op unless the
// theme's edgeStyle is BEVEL, so calling it unconditionally is safe: on a flat
// theme the element keeps whatever Clay border it declared. Call it in the same
// frame the element is declared - before or after, order doesn't matter.
void ClayWidgets_SetEdge(ClayWidgets_Context *ctx, Clay_ElementId id, ClayWidgets_Edge edge);

// Ask for a hard drop shadow behind the element with this id - for floating
// chrome that should look like it lifts off the surface (menus, dropdowns,
// dialogs, toasts). A no-op while theme.shadowOffset is 0.
void ClayWidgets_SetShadow(ClayWidgets_Context *ctx, Clay_ElementId id);

// Round the corners of an element's fill after the fact. Clay clips to
// rectangles, so a child that reaches a rounded container's corner paints a
// square block outside the arc unless it carries the matching radius itself;
// most widgets can pass that radius when they declare the child, but some only
// learn which child lands on the corner later (a table's last row, say). This
// applies the radius to the element's own background rectangle at EndFrame.
// Unlike the edge and shadow tags it is not theme-dependent: it fixes geometry,
// not style.
void ClayWidgets_SetCornerRadius(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_CornerRadius radius);

// Adapter callbacks execute during layout. Strings are borrowed for that call.
void ClayWidgets_SetSemanticFunction(ClayWidgets_Context *ctx, ClayWidgets_SemanticFunction fn, void *userData);
void ClayWidgets_SetImeFunction(ClayWidgets_Context *ctx, ClayWidgets_ImeFunction fn, void *userData);
// Describe a custom widget to the semantic adapter. Bounds, focus, the
// enclosing dialog and the disabled scope are filled in from `node.id`.
void ClayWidgets_Semantic(ClayWidgets_Context *ctx, ClayWidgets_SemanticNode node);
// Move keyboard focus to a widget the next time it is declared.
void ClayWidgets_RequestFocus(ClayWidgets_Context *ctx, Clay_ElementId id);

// Custom controls can use the same interaction rules as built-in widgets.
// Call RegisterFocusable once per Tab stop. It also renews pointer capture.
// For a non-focusable drag, call KeepPointerCapture every frame it exists.
bool ClayWidgets_Hovered(const ClayWidgets_Context *ctx, Clay_ElementId id);
bool ClayWidgets_RegisterFocusable(ClayWidgets_Context *ctx, Clay_ElementId id, bool over);
void ClayWidgets_CapturePointer(ClayWidgets_Context *ctx, Clay_ElementId id);
void ClayWidgets_KeepPointerCapture(ClayWidgets_Context *ctx, Clay_ElementId id);
bool ClayWidgets_IsDragging(const ClayWidgets_Context *ctx, Clay_ElementId id);
void ClayWidgets_SetCursor(ClayWidgets_Context *ctx, ClayWidgets_Cursor cursor);
void ClayWidgets_ClearFocus(ClayWidgets_Context *ctx);
bool ClayWidgets_IsEditing(const ClayWidgets_Context *ctx);
// Use this instead of RegisterFocusable for an arrow-key control.
bool ClayWidgets_RegisterNavigation(ClayWidgets_Context *ctx, Clay_ElementId id, bool over);
bool ClayWidgets_HasNavigationFocus(const ClayWidgets_Context *ctx);

typedef struct ClayWidgets_Interaction {
    bool over, focused, active, clicked;
} ClayWidgets_Interaction;
// Handles focus registration, press capture, release, Enter and Space. Draw the
// element with this id and describe it with ClayWidgets_Semantic.
ClayWidgets_Interaction ClayWidgets_InteractButton(ClayWidgets_Context *ctx, Clay_ElementId id);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

#include <math.h>
#include <string.h>
#include <stdlib.h>

// Overflow categories for ClayWidgets__ReportError; one report per category
// per frame so a persistent overflow doesn't spam the handler.
#define CLAY_WIDGETS__ERROR_FLAG_SCRATCH    (1u << 0)
#define CLAY_WIDGETS__ERROR_FLAG_FOCUSABLES (1u << 1)
#define CLAY_WIDGETS__ERROR_FLAG_TABLE_COLS (1u << 2)
#define CLAY_WIDGETS__ERROR_FLAG_STATE      (1u << 3)
#define CLAY_WIDGETS__ERROR_FLAG_DECORATIONS (1u << 4)
#define CLAY_WIDGETS__ERROR_FLAG_WHEEL_ROUTES (1u << 5)

static int16_t ClayWidgets__OverlayZ(ClayWidgets_Context *ctx, int16_t offset) {
    int32_t base = ctx->overlayDepth ? ctx->overlayBases[ctx->overlayDepth - 1] : 0;
    return (int16_t)(base + offset);
}

static bool ClayWidgets__PushOverlay(ClayWidgets_Context *ctx, int16_t offset) {
    if (!ctx || ctx->overlayDepth >= 16) return false;
    ctx->shortcutsBlocked = true;
    int16_t z = ClayWidgets__OverlayZ(ctx, offset);
    ctx->overlayBases[ctx->overlayDepth++] = z;
    return true;
}

static void ClayWidgets__PopOverlay(ClayWidgets_Context *ctx) {
    if (ctx->overlayDepth) ctx->overlayDepth--;
}

static void ClayWidgets__ReportError(ClayWidgets_Context *ctx, uint32_t flag, const char *message) {
    if (!ctx || (ctx->frameErrorFlags & flag)) {
        return;
    }
    ctx->frameErrorFlags |= flag;
    if (ctx->errorHandler) {
        ctx->errorHandler(message, ctx->errorHandlerUserData);
        return;
    }
    CLAY_WIDGETS_ASSERT(message);
}

// The only places the library touches Clay's internal (double-underscore)
// API: the open/configure/close triple that Begin/End style widgets need
// because the CLAY() macro's block scoping can't span two function calls, and
// the seeded string hash behind CLAY_SIDI_LOCAL. Isolated here so a Clay
// upgrade that changes internals is a one-file fix.
//
// NOTE: the declaration argument is evaluated BEFORE the element opens (it's
// a function argument), unlike the CLAY() macro where the struct is built
// after Clay__OpenElementWithId runs. Never call open-element-sensitive
// functions like Clay_GetScrollOffset() inside the declaration passed here -
// they would read the parent. For scroll containers use
// ClayWidgets__BeginScrollElement, which stamps the offset after opening.
static void ClayWidgets__BeginElement(Clay_ElementId id, Clay_ElementDeclaration declaration) {
    Clay__OpenElementWithId(id);
    Clay__ConfigureOpenElementPtr(&declaration);
}

// BeginElement for scroll containers: opens the element first, then fills
// clip.childOffset from the element's own retained scroll offset.
// Clay_GetScrollOffset() reads the *currently open* element, so it must run
// after the open - calling it in the declaration argument would read the
// parent and freeze the content at offset zero.
static void ClayWidgets__BeginScrollElement(Clay_ElementId id, Clay_ElementDeclaration declaration) {
    Clay__OpenElementWithId(id);
    declaration.clip.childOffset = Clay_GetScrollOffset();
    Clay__ConfigureOpenElementPtr(&declaration);
}

static void ClayWidgets__EndElement(void) {
    Clay__CloseElement();
}

// Derives a per-item child id from a widget's own id (used as the hash seed)
// and an item index - the same mechanism as CLAY_SIDI_LOCAL, so items of two
// instances of the same widget can't collide by construction.
static Clay_ElementId ClayWidgets__ChildId(Clay_ElementId parent, Clay_String label, int32_t index) {
    return Clay__HashStringWithOffset(label, (uint32_t)index, parent.id);
}

static bool ClayWidgets__IsBeveled(const ClayWidgets_Context *ctx);

// One-line input field height (text input, combo trigger): the body font plus
// vertical breathing room. Shared so mixed rows of fields line up exactly.
static float ClayWidgets__FieldHeight(const ClayWidgets_Context *ctx) {
    if (ClayWidgets__IsBeveled(ctx)) return (float)ctx->theme.fontSizeBody + 7.0f;
    return (float)(ctx->theme.fontSizeBody + (int32_t)ctx->theme.spacing.md + 8);
}

// The side of a small control that sits inline with a label - a check box, a
// radio, the height a toggle is built from. Derived from the body text so the
// control keeps its proportion to the label beside it at any type scale, and
// whole-pixel so its border and mark stay crisp. The +4 reproduces the 20px
// controls this library shipped with when body text was 16.
static float ClayWidgets__ControlSize(const ClayWidgets_Context *ctx) {
    if (ClayWidgets__IsBeveled(ctx)) return fmaxf(9.0f, (float)ctx->theme.fontSizeBody - 1.0f);
    return (float)ctx->theme.fontSizeBody + 4.0f;
}

// Text in the body font and size - what nearly every label in the library is.
static Clay_TextElementConfig ClayWidgets__BodyText(const ClayWidgets_Context *ctx, Clay_Color color) {
    Clay_TextElementConfig config = CLAY__INIT(Clay_TextElementConfig) CLAY__DEFAULT_STRUCT;
    config.textColor = color;
    config.fontId = ctx->theme.fontBody;
    config.fontSize = ctx->theme.fontSizeBody;
    return config;
}

// Body text that wraps to its container.
static void ClayWidgets__Text(const ClayWidgets_Context *ctx, Clay_String text, Clay_Color color) {
    CLAY_TEXT(text, ClayWidgets__BodyText(ctx, color));
}

// Body text on one line that never wraps: rows, menu items, cells, fields.
static void ClayWidgets__TextLine(const ClayWidgets_Context *ctx, Clay_String text, Clay_Color color) {
    Clay_TextElementConfig config = ClayWidgets__BodyText(ctx, color);
    config.wrapMode = CLAY_TEXT_WRAP_NONE;
    CLAY_TEXT(text, config);
}

static float ClayWidgets__Clamp(float value, float minValue, float maxValue) {
    if (value < minValue) {
        return minValue;
    }
    if (value > maxValue) {
        return maxValue;
    }
    return value;
}

static int32_t ClayWidgets__StrLenBounded(const char *text, int32_t maxLength) {
    int32_t len = 0;
    if (!text || maxLength <= 0) {
        return 0;
    }
    while (len < maxLength && text[len] != '\0') {
        len++;
    }
    return len;
}

static Clay_String ClayWidgets__StringFromCString(const char *text) {
    Clay_String result = {0};
    if (!text) {
        result.chars = "";
        result.length = 0;
        result.isStaticallyAllocated = true;
        return result;
    }
    result.chars = text;
    result.length = ClayWidgets__StrLenBounded(text, CLAY_WIDGETS_TEXT_MAX_BYTES);
    result.isStaticallyAllocated = false;
    return result;
}

// Claims the next scratch buffer for a dynamic per-frame string. Clay holds
// the returned pointer until render, so claiming more than
// CLAY_WIDGETS_TEXT_SCRATCH_COUNT buffers in one frame reuses a live one and
// corrupts earlier widgets' text - report that loudly instead of rendering
// garbage silently.
static char *ClayWidgets__ClaimScratch(ClayWidgets_Context *ctx) {
    if (ctx->textScratchNext >= CLAY_WIDGETS_TEXT_SCRATCH_COUNT) {
        ClayWidgets__ReportError(ctx, CLAY_WIDGETS__ERROR_FLAG_SCRATCH,
            "text scratch pool exhausted: more than CLAY_WIDGETS_TEXT_SCRATCH_COUNT dynamic "
            "strings (stepper/slider values) in one frame; earlier values will render corrupted. "
            "Define CLAY_WIDGETS_TEXT_SCRATCH_COUNT larger.");
    }
    char *buf = ctx->textScratch[ctx->textScratchNext % CLAY_WIDGETS_TEXT_SCRATCH_COUNT];
    ctx->textScratchNext++;
    return buf;
}

// Formats an integer into one of the context's scratch buffers and returns a
// Clay_String pointing at it. Valid until the buffer is reused (see
// ClayWidgets__ClaimScratch).
static Clay_String ClayWidgets__ScratchInt(ClayWidgets_Context *ctx, int32_t value) {
    Clay_String result = {0};
    if (!ctx) {
        result.chars = "";
        result.isStaticallyAllocated = true;
        return result;
    }

    char *buf = ClayWidgets__ClaimScratch(ctx);

    char digits[16];
    int32_t digitCount = 0;
    uint32_t magnitude;
    bool negative = value < 0;
    if (negative) {
        // Negate in int64 first: -INT32_MIN overflows int32_t, but fits in int64_t.
        magnitude = (uint32_t)(-(int64_t)value);
    } else {
        magnitude = (uint32_t)value;
    }
    if (magnitude == 0) {
        digits[digitCount++] = '0';
    }
    while (magnitude > 0 && digitCount < (int32_t)sizeof(digits)) {
        digits[digitCount++] = (char)('0' + (magnitude % 10u));
        magnitude /= 10u;
    }

    int32_t length = 0;
    if (negative) {
        buf[length++] = '-';
    }
    for (int32_t i = digitCount - 1; i >= 0; --i) {
        buf[length++] = digits[i];
    }
    buf[length] = '\0';

    result.chars = buf;
    result.length = length;
    result.isStaticallyAllocated = false;
    return result;
}

// Formats a float into one of the context's scratch buffers with `decimals`
// fractional digits (rounded), returning a Clay_String pointing at it. Valid
// until the buffer is reused (see ClayWidgets__ClaimScratch). stdio-free,
// like ClayWidgets__ScratchInt.
static Clay_String ClayWidgets__ScratchFloat(ClayWidgets_Context *ctx, float value, int32_t decimals) {
    Clay_String result = {0};
    if (!ctx) {
        result.chars = "";
        result.isStaticallyAllocated = true;
        return result;
    }
    if (decimals < 0) decimals = 0;
    if (decimals > 6) decimals = 6;

    char *buf = ClayWidgets__ClaimScratch(ctx);
    const int32_t cap = (int32_t)sizeof(ctx->textScratch[0]) - 1; // leave room for NUL

    bool negative = value < 0.0f;
    double mag = negative ? -(double)value : (double)value;

    uint64_t scale = 1;
    for (int32_t i = 0; i < decimals; ++i) scale *= 10u;

    // The double -> uint64_t conversion below is undefined for NaN, infinity,
    // and any magnitude that overflows uint64_t once scaled. Render NaN as 0
    // and clamp the rest (also catches +Inf); 9e18 leaves headroom below
    // UINT64_MAX for the scale multiply and the +0.5 rounding.
    if (mag != mag) mag = 0.0;
    double maxSafe = 9.0e18 / (double)scale;
    if (mag > maxSafe) mag = maxSafe;

    // Round to `decimals` places, then split into whole and fractional parts.
    uint64_t scaled = (uint64_t)(mag * (double)scale + 0.5);
    uint64_t intPart = scaled / scale;
    uint64_t fracPart = scaled % scale;

    char digits[20];
    int32_t digitCount = 0;
    if (intPart == 0) {
        digits[digitCount++] = '0';
    }
    while (intPart > 0 && digitCount < (int32_t)sizeof(digits)) {
        digits[digitCount++] = (char)('0' + (int)(intPart % 10u));
        intPart /= 10u;
    }

    int32_t length = 0;
    if (negative && length < cap) {
        buf[length++] = '-';
    }
    for (int32_t i = digitCount - 1; i >= 0 && length < cap; --i) {
        buf[length++] = digits[i];
    }
    if (decimals > 0 && length < cap) {
        buf[length++] = '.';
        // Emit fractional digits most-significant first, zero-padded to `decimals`.
        uint64_t divisor = scale / 10u;
        for (int32_t i = 0; i < decimals && length < cap; ++i) {
            uint64_t d = divisor > 0 ? (fracPart / divisor) % 10u : 0u;
            buf[length++] = (char)('0' + (int)d);
            if (divisor > 0) divisor /= 10u;
        }
    }
    buf[length] = '\0';

    result.chars = buf;
    result.length = length;
    result.isStaticallyAllocated = false;
    return result;
}

static Clay_Color ClayWidgets__MixColor(Clay_Color a, Clay_Color b, float t) {
    float clamped = ClayWidgets__Clamp(t, 0.0f, 1.0f);
    Clay_Color mixed = {
        .r = a.r + (b.r - a.r) * clamped,
        .g = a.g + (b.g - a.g) * clamped,
        .b = a.b + (b.b - a.b) * clamped,
        .a = a.a + (b.a - a.a) * clamped,
    };
    return mixed;
}

#ifndef CLAY_WIDGETS_ANIM_HOVER_DURATION
#define CLAY_WIDGETS_ANIM_HOVER_DURATION 0.12f
#endif

#ifndef CLAY_WIDGETS_ANIM_ENTER_DURATION
#define CLAY_WIDGETS_ANIM_ENTER_DURATION 0.18f
#endif

// Enter-transition initial state: start fully transparent so an appearing
// element fades its own fill in from alpha 0 to its target color. Only the
// element's own rectangle fades - Clay transitions do not cascade to child
// elements - so this is used on solid overlays (a modal scrim) whose visual is
// just their own fill, not on panels that host crisp child text.
static Clay_TransitionData ClayWidgets__FadeInInitialState(Clay_TransitionData targetState, Clay_TransitionProperty properties) {
    (void)properties;
    targetState.backgroundColor.a = 0;
    return targetState;
}

// Fade-in transition for a modal scrim: its dim overlay eases from transparent
// to its target alpha when the modal opens, while the dialog on top stays crisp.
// ALLOW_INTERACTIONS keeps the dialog clickable during the fade (the default
// would disable the subtree's input while entering). Zeroed when animations are
// off, so the scrim snaps to full dim.
static Clay_TransitionElementConfig ClayWidgets__ScrimFadeIn(const ClayWidgets_Context *ctx) {
    Clay_TransitionElementConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    if (ctx && ctx->animationsEnabled) {
        cfg.handler = Clay_EaseOut;
        cfg.duration = CLAY_WIDGETS_ANIM_ENTER_DURATION;
        cfg.properties = CLAY_TRANSITION_PROPERTY_BACKGROUND_COLOR;
        cfg.interactionHandling = CLAY_TRANSITION_ALLOW_INTERACTIONS_WHILE_TRANSITIONING_POSITION;
        cfg.enter.setInitialState = ClayWidgets__FadeInInitialState;
        // TRIGGER (not SKIP) so a root-attached overlay fades in whenever it
        // appears, even on the very first frame its parent (the root) also
        // appears - otherwise a modal opened on frame 0 would pop in at full dim.
        cfg.enter.trigger = CLAY_TRANSITION_ENTER_TRIGGER_ON_FIRST_PARENT_FRAME;
    }
    return cfg;
}

// The resting "cleared" background for a surface that fades a hover/selected
// fill in and out. Returns the fill's own RGB with alpha 0 - NOT {0,0,0,0}.
// Because a color transition eases every channel, a {0,0,0,0} resting state
// would drag the RGB through black as the alpha ramps, so a fill appears to fade
// in from a dark flash instead of from its true hue. Keeping the RGB fixed and
// easing only the alpha fades cleanly from/to nothing. At rest (alpha 0) nothing
// is drawn, so this is visually identical to full transparency when idle.
static Clay_Color ClayWidgets__FadeToClear(Clay_Color fill) {
    fill.a = 0;
    return fill;
}

// Background-color transition used by interactive surfaces (buttons, list/table
// rows, tabs, cells) so hover / selected / pressed color changes fade in over a
// short ease instead of snapping. Clay retains the previous frame's rendered
// color per element id and eases toward the new target whenever it changes, so a
// widget only needs to drop this into its element's `.transition` field and keep
// setting `.backgroundColor` to the desired target as it already does.
//
// Returns a zeroed (handler == NULL) config when animations are disabled, which
// Clay treats as no transition at all - giving instant, deterministic colors for
// screenshots and honoring a reduce-motion preference.
static Clay_TransitionElementConfig ClayWidgets__ColorTransition(const ClayWidgets_Context *ctx) {
    Clay_TransitionElementConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    // Disabled widgets snap: greying out is a state change, not feedback.
    if (ctx && ctx->animationsEnabled && !ctx->disabledDepth && !ClayWidgets__IsBeveled(ctx)) {
        cfg.handler = Clay_EaseOut;
        cfg.duration = CLAY_WIDGETS_ANIM_HOVER_DURATION;
        cfg.properties = CLAY_TRANSITION_PROPERTY_BACKGROUND_COLOR;
    }
    return cfg;
}

// `report` is false for internal best-effort users (animations), which degrade
// silently when the pool is full instead of raising the error handler.
static void *ClayWidgets__State(ClayWidgets_Context *ctx, uint32_t id, int32_t size, bool report) {
    if (!ctx || id == 0) {
        return NULL;
    }
    if (size <= 0 || size > CLAY_WIDGETS_STATE_SLOT_SIZE) {
        ClayWidgets__ReportError(ctx, CLAY_WIDGETS__ERROR_FLAG_STATE,
            "widget state request exceeds CLAY_WIDGETS_STATE_SLOT_SIZE bytes; the widget's "
            "stateful behavior is skipped. Define CLAY_WIDGETS_STATE_SLOT_SIZE larger.");
        return NULL;
    }

    // One scan finds the id's existing slot, the first empty slot, and the
    // least-recently-requested reclaimable slot. A slot requested this frame or
    // last frame belongs to a widget still on screen and is never recycled;
    // ages use wrap-safe unsigned subtraction.
    ClayWidgets_StateSlot *empty = NULL;
    ClayWidgets_StateSlot *stalest = NULL;
    uint32_t stalestAge = 0;
    for (int32_t i = 0; i < CLAY_WIDGETS_MAX_STATE_SLOTS; ++i) {
        ClayWidgets_StateSlot *slot = &ctx->states[i];
        if (slot->id == id) {
            slot->frame = ctx->animFrame;
            return slot->data.bytes;
        }
        if (slot->id == 0) {
            if (!empty) {
                empty = slot;
            }
            continue;
        }
        uint32_t age = ctx->animFrame - slot->frame;
        if (age >= 2 && age > stalestAge) {
            stalest = slot;
            stalestAge = age;
        }
    }

    ClayWidgets_StateSlot *claimed = empty ? empty : stalest;
    if (!claimed) {
        if (report) ClayWidgets__ReportError(ctx, CLAY_WIDGETS__ERROR_FLAG_STATE,
            "widget state pool exhausted: more than CLAY_WIDGETS_MAX_STATE_SLOTS widgets kept "
            "state this frame; further widgets lose their stateful behavior (drags, hover "
            "timers). Define CLAY_WIDGETS_MAX_STATE_SLOTS larger.");
        return NULL;
    }
    claimed->id = id;
    claimed->frame = ctx->animFrame;
    memset(claimed->data.bytes, 0, sizeof(claimed->data.bytes));
    return claimed->data.bytes;
}

void *ClayWidgets_GetState(ClayWidgets_Context *ctx, uint32_t id, int32_t size) {
    return ClayWidgets__State(ctx, id, size, true);
}

typedef struct ClayWidgets__AnimState {
    float value;
    uint32_t frame; // last frame the value was requested; 0 = never
} ClayWidgets__AnimState;

// Eases a per-id scalar toward `target` each frame and returns the current
// value - the counterpart to Clay's declarative transitions, for effects that
// aren't a property of a single element (e.g. a toggle knob sliding across its
// track). `speed` is an exponential-smoothing rate per second, so the motion
// is frame-rate independent. On the first request for an id, or when its widget
// reappears after being absent, the value snaps to the target so widgets render
// settled instead of sweeping in from a stale value. Returns `target` unchanged
// when animations are disabled or the state pool is full.
static float ClayWidgets__AnimTo(ClayWidgets_Context *ctx, uint32_t id, float target, float speed) {
    if (!ctx || !ctx->animationsEnabled || id == 0) {
        return target;
    }
    // Kept in the widget state pool, under a salted key so the animation never
    // shares a slot with state the widget itself keeps under its id.
    ClayWidgets__AnimState *anim = (ClayWidgets__AnimState *)ClayWidgets__State(
        ctx, id ^ 0x416E696Du, (int32_t)sizeof(ClayWidgets__AnimState), false);
    if (!anim) {
        return target;
    }

    // First request, or not requested last frame (the widget reappeared):
    // start settled rather than sweeping from wherever it left off.
    if (anim->frame == 0 || ctx->animFrame - anim->frame > 1) {
        anim->value = target;
        anim->frame = ctx->animFrame;
        return target;
    }

    // Already advanced this frame (a second call for the same id in one frame):
    // return the current value instead of easing again, which would apply dt
    // twice and make the motion frame-rate dependent.
    if (anim->frame == ctx->animFrame) {
        return anim->value;
    }

    // Skip easing on a non-positive or non-finite dt. `!(dt > 0.0f)` also rejects
    // NaN (any comparison with NaN is false); a bare `dt < 0.0f` would let a NaN
    // through and permanently poison the value.
    float dt = ctx->input.deltaTime;
    if (!(dt > 0.0f)) {
        dt = 0.0f;
    }
    float factor = 1.0f - expf(-dt * speed);
    anim->value += (target - anim->value) * factor;
    if (fabsf(target - anim->value) < 0.0015f) {
        anim->value = target;
    }
    anim->frame = ctx->animFrame;
    return anim->value;
}

ClayWidgets_Cursor ClayWidgets_GetCursor(const ClayWidgets_Context *ctx) {
    return ctx ? ctx->cursor : CLAY_WIDGETS_CURSOR_DEFAULT;
}

// Called by widgets while hovered (or mid-drag) to request a cursor for this
// frame. Later declarations overwrite earlier ones, so an overlay drawn on
// top of a widget (a text area's scrollbar over its text) wins naturally.
void ClayWidgets_SetCursor(ClayWidgets_Context *ctx, ClayWidgets_Cursor cursor) {
    if (ctx && !ctx->disabledDepth) {
        ctx->cursor = cursor;
    }
}

static bool ClayWidgets__ConsumeClick(ClayWidgets_Context *ctx, bool over) {
    if (!ctx) {
        return false;
    }
    if (ctx->input.pointerReleased && over && !ctx->clickConsumed) {
        ctx->clickConsumed = true;
        return true;
    }
    return false;
}

static int32_t ClayWidgets__MinI32(int32_t a, int32_t b) {
    return a < b ? a : b;
}

static int32_t ClayWidgets__MaxI32(int32_t a, int32_t b) {
    return a > b ? a : b;
}

static bool ClayWidgets__IsUtf8ContinuationByte(unsigned char byte) {
    return (byte & 0xC0u) == 0x80u;
}

static bool ClayWidgets__IsWordByte(unsigned char byte) {
    return (byte >= '0' && byte <= '9')
        || (byte >= 'A' && byte <= 'Z')
        || (byte >= 'a' && byte <= 'z')
        || byte == '_'
        || byte >= 0x80u;
}

static int32_t ClayWidgets__Utf8PrevBoundary(const char *text, int32_t offset) {
    if (!text || offset <= 0) {
        return 0;
    }
    int32_t result = offset - 1;
    while (result > 0 && ClayWidgets__IsUtf8ContinuationByte((unsigned char)text[result])) {
        result--;
    }
    return result;
}

static int32_t ClayWidgets__Utf8NextBoundary(const char *text, int32_t length, int32_t offset) {
    if (!text || offset >= length) {
        return length;
    }
    int32_t result = offset + 1;
    while (result < length && ClayWidgets__IsUtf8ContinuationByte((unsigned char)text[result])) {
        result++;
    }
    return result;
}

static void ClayWidgets__FindWordBounds(const char *text, int32_t length, int32_t cursor, int32_t *start, int32_t *end) {
    if (!start || !end) {
        return;
    }

    *start = ClayWidgets__MaxI32(0, ClayWidgets__MinI32(cursor, length));
    *end = *start;
    if (!text || length <= 0) {
        return;
    }

    int32_t probe = *start;
    if (probe == length && probe > 0) {
        probe = ClayWidgets__Utf8PrevBoundary(text, probe);
    }

    if (probe < length && !ClayWidgets__IsWordByte((unsigned char)text[probe]) && probe > 0) {
        int32_t previous = ClayWidgets__Utf8PrevBoundary(text, probe);
        if (ClayWidgets__IsWordByte((unsigned char)text[previous])) {
            probe = previous;
        }
    }

    if (probe >= length || !ClayWidgets__IsWordByte((unsigned char)text[probe])) {
        return;
    }

    int32_t wordStart = probe;
    while (wordStart > 0) {
        int32_t previous = ClayWidgets__Utf8PrevBoundary(text, wordStart);
        if (!ClayWidgets__IsWordByte((unsigned char)text[previous])) {
            break;
        }
        wordStart = previous;
    }

    int32_t wordEnd = ClayWidgets__Utf8NextBoundary(text, length, probe);
    while (wordEnd < length && ClayWidgets__IsWordByte((unsigned char)text[wordEnd])) {
        wordEnd = ClayWidgets__Utf8NextBoundary(text, length, wordEnd);
    }

    *start = wordStart;
    *end = wordEnd;
}

static void ClayWidgets__ClampSelectionToLength(ClayWidgets_Context *ctx, int32_t length) {
    if (!ctx) {
        return;
    }
    ctx->textCursor = ClayWidgets__MaxI32(0, ClayWidgets__MinI32(ctx->textCursor, length));
    ctx->textSelectionAnchor = ClayWidgets__MaxI32(0, ClayWidgets__MinI32(ctx->textSelectionAnchor, length));
}

static void ClayWidgets__MoveCaret(ClayWidgets_Context *ctx, int32_t offset, bool extend) {
    if (!ctx) {
        return;
    }
    ctx->textCursor = offset;
    if (!extend) {
        ctx->textSelectionAnchor = offset;
    }
    // Any caret motion invalidates the text area's remembered Up/Down column;
    // its vertical navigation re-stamps it after calling this.
    ctx->textPreferredX = -1.0f;
    ctx->caretBlinkTime = 0.0f;
}

static Clay_Dimensions ClayWidgets__MeasureSlice(
    ClayWidgets_Context *ctx,
    const char *text,
    int32_t length
) {
    Clay_Dimensions out = {0};
    if (!ctx || !ctx->measureText || !text || length <= 0) {
        return out;
    }
    // Editors measure in the body font, the one they draw their text in.
    Clay_TextElementConfig config = ClayWidgets__BodyText(ctx, CLAY__INIT(Clay_Color) CLAY__DEFAULT_STRUCT);
    config.wrapMode = CLAY_TEXT_WRAP_NONE;
    return ctx->measureText(CLAY__INIT(Clay_StringSlice) { .length = length, .chars = text, .baseChars = text }, &config, ctx->measureTextUserData);
}

static float ClayWidgets__MeasureWidth(
    ClayWidgets_Context *ctx,
    const char *text,
    int32_t length
) {
    return ClayWidgets__MeasureSlice(ctx, text, length).width;
}

static void ClayWidgets__UpdateTextScroll(
    ClayWidgets_Context *ctx,
    uint32_t id,
    const char *text,
    int32_t length,
    float availableWidth
) {
    if (!ctx || ctx->textInputId != id) {
        return;
    }

    // Reserve a couple of pixels at the right so a caret sitting at the very end of
    // the text stays inside the clip instead of being scissored off its edge.
    const float caretPad = 2.0f;
    float totalWidth = ClayWidgets__MeasureWidth(ctx, text, length);
    if (totalWidth + caretPad <= availableWidth || availableWidth <= 0.0f) {
        ctx->textScrollX = 0.0f;
        return;
    }

    float maxScroll = totalWidth + caretPad - availableWidth;
    float caretX = ClayWidgets__MeasureWidth(ctx, text, ctx->textCursor);
    float scrollX = ClayWidgets__Clamp(ctx->textScrollX, 0.0f, maxScroll);

    if (caretX < scrollX) {
        scrollX = caretX;
    } else if (caretX > scrollX + availableWidth - caretPad) {
        scrollX = caretX - availableWidth + caretPad;
    }

    ctx->textScrollX = ClayWidgets__Clamp(scrollX, 0.0f, maxScroll);
}

static bool ClayWidgets__HasSelection(const ClayWidgets_Context *ctx) {
    return ctx && ctx->textCursor != ctx->textSelectionAnchor;
}

static void ClayWidgets__SelectionRange(const ClayWidgets_Context *ctx, int32_t *start, int32_t *end) {
    if (!ctx || !start || !end) {
        return;
    }
    *start = ClayWidgets__MinI32(ctx->textCursor, ctx->textSelectionAnchor);
    *end = ClayWidgets__MaxI32(ctx->textCursor, ctx->textSelectionAnchor);
}

static int32_t ClayWidgets__FindCursorFromLocalX(
    ClayWidgets_Context *ctx,
    const char *text,
    int32_t length,
    float localX
) {
    if (!text || length <= 0 || localX <= 0.0f) {
        return 0;
    }

    float previousWidth = 0.0f;
    int32_t offset = 0;
    while (offset < length) {
        int32_t next = ClayWidgets__Utf8NextBoundary(text, length, offset);
        float nextWidth = ClayWidgets__MeasureWidth(ctx, text, next);
        float midpoint = previousWidth + (nextWidth - previousWidth) * 0.5f;
        if (localX < midpoint) {
            return offset;
        }
        previousWidth = nextWidth;
        offset = next;
    }

    return length;
}

static bool ClayWidgets__DeleteSelection(char *buffer, int32_t *length, ClayWidgets_Context *ctx) {
    if (!buffer || !length || !ctx || !ClayWidgets__HasSelection(ctx)) {
        return false;
    }
    int32_t start = 0;
    int32_t end = 0;
    ClayWidgets__SelectionRange(ctx, &start, &end);
    memmove(buffer + start, buffer + end, (size_t)(*length - end + 1));
    *length -= (end - start);
    ClayWidgets__MoveCaret(ctx, start, false);
    return true;
}

static bool ClayWidgets__InsertTextAtCaret(
    ClayWidgets_Context *ctx,
    char *buffer,
    int32_t *length,
    int32_t capacity,
    const char *text,
    int32_t textLength
) {
    if (!ctx || !buffer || !length || capacity <= 0 || !text || textLength <= 0) {
        return false;
    }

    ClayWidgets__ClampSelectionToLength(ctx, *length);
    int32_t selectionLength = ClayWidgets__HasSelection(ctx)
        ? ClayWidgets__MaxI32(ctx->textCursor, ctx->textSelectionAnchor) - ClayWidgets__MinI32(ctx->textCursor, ctx->textSelectionAnchor) : 0;
    int32_t available = capacity - 1 - *length + selectionLength;
    int32_t toCopy = textLength < available ? textLength : available;
    // Walk complete, valid UTF-8 scalars. Reject malformed or incomplete tails.
    int32_t valid = 0;
    while (valid < toCopy) {
        unsigned char c = (unsigned char)text[valid];
        int32_t n = c < 0x80 ? 1 : c >= 0xC2 && c <= 0xDF ? 2 : c >= 0xE0 && c <= 0xEF ? 3 : c >= 0xF0 && c <= 0xF4 ? 4 : 0;
        if (!n || valid + n > toCopy || c == 0) break;
        bool good = true;
        for (int32_t j = 1; j < n; ++j) good = good && ClayWidgets__IsUtf8ContinuationByte((unsigned char)text[valid + j]);
        if (n >= 3) {
            unsigned char b = (unsigned char)text[valid + 1];
            good = good && !(c == 0xE0 && b < 0xA0) && !(c == 0xED && b >= 0xA0)
                && !(c == 0xF0 && b < 0x90) && !(c == 0xF4 && b >= 0x90);
        }
        if (!good) break;
        valid += n;
    }
    toCopy = valid;
    if (toCopy <= 0) {
        return false;
    }
    ClayWidgets__DeleteSelection(buffer, length, ctx);
    int32_t insertAt = ctx->textCursor;
    memmove(buffer + insertAt + toCopy, buffer + insertAt, (size_t)(*length - insertAt + 1));
    memcpy(buffer + insertAt, text, (size_t)toCopy);
    *length += toCopy;
    ClayWidgets__MoveCaret(ctx, insertAt + toCopy, false);
    return true;
}

// Hands a slice of a text-input buffer to the platform clipboard. Staged
// through clipboardScratch because the platform setter wants a NUL-terminated
// string and the selection is a slice of the caller's buffer.
static bool ClayWidgets__CopyToClipboard(ClayWidgets_Context *ctx, const char *text, int32_t length) {
    if (!ctx) return false;
    ctx->clipboardFailed = true;
    if (!ctx->setClipboardText || !text || length <= 0) {
        return false;
    }
    int32_t cap = (int32_t)sizeof(ctx->clipboardScratch) - 1;
    char *copy = length > cap ? (char *)malloc((size_t)length + 1) : ctx->clipboardScratch;
    if (!copy) return false;
    memcpy(copy, text, (size_t)length); copy[length] = '\0';
    bool copied = ctx->setClipboardText(copy, ctx->clipboardUserData);
    if (copy != ctx->clipboardScratch) free(copy);
    ctx->clipboardFailed = !copied;
    return copied;
}

static bool ClayWidgets__WasDoubleClick(ClayWidgets_Context *ctx, uint32_t id) {
    if (!ctx) {
        return false;
    }
    float dx = ctx->input.mouseX - ctx->lastClickX;
    float dy = ctx->input.mouseY - ctx->lastClickY;
    float distanceSquared = dx * dx + dy * dy;
    return ctx->lastClickId == id
        && (ctx->elapsedTime - ctx->lastClickTime) <= 0.30f
        && distanceSquared <= 36.0f;
}

static void ClayWidgets__RecordClick(ClayWidgets_Context *ctx, uint32_t id) {
    if (!ctx) {
        return;
    }
    ctx->lastClickId = id;
    ctx->lastClickTime = ctx->elapsedTime;
    ctx->lastClickX = ctx->input.mouseX;
    ctx->lastClickY = ctx->input.mouseY;
}

static int32_t ClayWidgets__FindFocusableIndex(const ClayWidgets_Context *ctx, uint32_t id) {
    if (!ctx) {
        return -1;
    }
    for (int32_t index = 0; index < ctx->focusCount; ++index) {
        if (ctx->focusOrder[index] == id) {
            return index;
        }
    }
    return -1;
}

// Tab moves focus forward through last frame's registration order;
// Shift+Tab moves backward. Both wrap.
static void ClayWidgets__AdvanceFocus(ClayWidgets_Context *ctx) {
    if (!ctx || !ctx->input.keyTab || ctx->focusCount <= 0) {
        return;
    }

    int32_t currentIndex = ClayWidgets__FindFocusableIndex(ctx, ctx->focusedId);
    int32_t nextIndex;
    if (ctx->input.shiftDown) {
        nextIndex = (currentIndex > 0) ? currentIndex - 1 : ctx->focusCount - 1;
    } else {
        nextIndex = (currentIndex >= 0) ? (currentIndex + 1) % ctx->focusCount : 0;
    }
    ctx->focusedId = ctx->focusOrder[nextIndex];
}

void ClayWidgets_SetSemanticFunction(ClayWidgets_Context *ctx, ClayWidgets_SemanticFunction fn, void *data) {
    if (ctx) { ctx->semantic = fn; ctx->semanticUserData = data; }
}
void ClayWidgets_SetImeFunction(ClayWidgets_Context *ctx, ClayWidgets_ImeFunction fn, void *data) {
    if (ctx) { ctx->ime = fn; ctx->imeUserData = data; }
}
void ClayWidgets_RequestFocus(ClayWidgets_Context *ctx, Clay_ElementId id) {
    if (ctx) ctx->requestedFocusId = id.id;
}
void ClayWidgets_Semantic(ClayWidgets_Context *ctx, ClayWidgets_SemanticNode node) {
    if (!ctx || !ctx->semantic) return;
    node.bounds = Clay_GetElementData(node.id).boundingBox;
    // A node's parent is the dialog it is declared in; the dialog's own parent
    // is the dialog that encloses it.
    node.parentId = ctx->currentModalId;
    if (node.parentId == node.id.id && ctx->overlayDepth > 0) node.parentId = ctx->modalParents[ctx->overlayDepth - 1];
    node.focused = ctx->focusedId == node.id.id;
    node.disabled = node.disabled || ctx->disabledDepth > 0;
    ctx->semantic(&node, ctx->semanticUserData);
}

// The common case of ClayWidgets_Semantic: a labelled control with a role.
static void ClayWidgets__Describe(ClayWidgets_Context *ctx, Clay_ElementId id, ClayWidgets_SemanticRole role,
    Clay_String label, bool selected, bool disabled) {
    ClayWidgets_SemanticNode node = {0};
    node.id = id; node.role = role; node.label = label; node.selected = selected; node.disabled = disabled;
    ClayWidgets_Semantic(ctx, node);
}

static void ClayWidgets__ScrollIntoView(Clay_ElementId item, Clay_ElementId panel);

// The stack of open scroll containers a nested widget can scroll or forward
// the wheel to: scroll panels, a modal's body, a data table's body.
static void ClayWidgets__PushScrollPanel(ClayWidgets_Context *ctx, Clay_ElementId content) {
    if (ctx->scrollPanelDepth < CLAY_WIDGETS_MAX_SCROLL_NESTING) {
        ctx->scrollPanelStack[ctx->scrollPanelDepth] = content.id;
    }
    ctx->scrollPanelDepth++;
}

static void ClayWidgets__PopScrollPanel(ClayWidgets_Context *ctx) {
    if (ctx->scrollPanelDepth > 0) {
        ctx->scrollPanelDepth--;
    }
}

// The innermost open scroll container, or a zero id outside any (or when
// nested past CLAY_WIDGETS_MAX_SCROLL_NESTING).
static Clay_ElementId ClayWidgets__CurrentScrollPanel(const ClayWidgets_Context *ctx) {
    Clay_ElementId panel = CLAY__INIT(Clay_ElementId) CLAY__DEFAULT_STRUCT;
    if (ctx->scrollPanelDepth > 0 && ctx->scrollPanelDepth <= CLAY_WIDGETS_MAX_SCROLL_NESTING) {
        panel.id = ctx->scrollPanelStack[ctx->scrollPanelDepth - 1];
    }
    return panel;
}

// Scrolls the enclosing scroll container, if any, so `item` is visible.
static void ClayWidgets__Reveal(const ClayWidgets_Context *ctx, Clay_ElementId item) {
    ClayWidgets__ScrollIntoView(item, ClayWidgets__CurrentScrollPanel(ctx));
}
// Keep capture tied to declared interaction, including invisible or clipped controls.
void ClayWidgets_KeepPointerCapture(ClayWidgets_Context *ctx, Clay_ElementId id) {
    if (ctx && !ctx->disabledDepth && ctx->activeId == id.id) ctx->activeDeclaredId = id.id;
}

static void ClayWidgets__CapturePointer(ClayWidgets_Context *ctx, uint32_t id) {
    ctx->activeId = id;
    ctx->activeDeclaredId = id;
}

bool ClayWidgets_RegisterFocusable(ClayWidgets_Context *ctx, Clay_ElementId id, bool over) {
    if (!ctx) {
        return false;
    }

    // While a focus trap (modal) was active last frame, widgets outside it are
    // unreachable: they don't join the Tab order and give up keyboard focus,
    // so Enter can't activate a control behind the scrim.
    if (ctx->disabledDepth || (ctx->focusTrapId != 0 && ctx->currentModalId != ctx->focusTrapId && !ctx->focusFirst)) {
        if (ctx->focusedId == id.id) {
            ctx->focusedId = 0;
        }
        return false;
    }

    ClayWidgets_KeepPointerCapture(ctx, id);
    if (ctx->focusCount < CLAY_WIDGETS_MAX_FOCUSABLES) {
        ctx->focusOrder[ctx->focusCount++] = id.id;
    } else {
        ClayWidgets__ReportError(ctx, CLAY_WIDGETS__ERROR_FLAG_FOCUSABLES,
            "focus order full: more than CLAY_WIDGETS_MAX_FOCUSABLES interactive widgets in one "
            "frame; extra widgets are skipped by Tab. Define CLAY_WIDGETS_MAX_FOCUSABLES larger.");
    }

    if (ctx->input.pointerPressed && over) {
        ctx->focusedId = id.id;
    }
    if (ctx->focusFirst) { ctx->focusedId = id.id; ctx->focusFirst = false; }
    if (ctx->requestedFocusId == id.id) { ctx->focusedId = id.id; ctx->requestedFocusId = 0; }
    if (ctx->focusedId == id.id && ctx->input.keyTab) {
        ClayWidgets__Reveal(ctx, id);
    }

    return ctx->focusedId == id.id;
}

static bool ClayWidgets__ActivateFocused(ClayWidgets_Context *ctx, Clay_ElementId id) {
    return ctx && !ctx->disabledDepth && ctx->focusedId == id.id && (ctx->input.keyEnter || ctx->input.keySpace);
}

// Pointer-over test for hover styling and hit testing: never true inside a
// disabled scope, so a disabled widget can't light up under the pointer.
bool ClayWidgets_Hovered(const ClayWidgets_Context *ctx, Clay_ElementId id) {
    return ctx && !ctx->disabledDepth && Clay_PointerOver(id);
}

// What the pointer and keyboard did to one element this frame. Every clickable
// widget gets it from one of the two functions below, so hover, cursor, focus,
// press capture and the disabled scope behave the same everywhere.
typedef ClayWidgets_Interaction ClayWidgets__Interaction;

// A control that owns its click: a button, check box, radio, tab, header.
// It joins the Tab order, a press captures the pointer and focuses it, and it
// clicks on a release over the element the press started on, or on Enter/Space
// while focused. focusId may be a shared group id (a stepper's two buttons);
// the group then registers once for Tab traversal itself.
static ClayWidgets__Interaction ClayWidgets__InteractButton(ClayWidgets_Context *ctx,
    Clay_ElementId id, Clay_ElementId focusId) {
    ClayWidgets__Interaction result = {0};
    if (ctx->disabledDepth) {
        if (ctx->activeId == id.id) ctx->activeId = 0;
        if (ctx->focusedId == id.id) ctx->focusedId = 0;
        return result;
    }
    result.over = Clay_PointerOver(id);
    result.focused = focusId.id == id.id
        ? ClayWidgets_RegisterFocusable(ctx, id, result.over) : ctx->focusedId == focusId.id;
    ClayWidgets_KeepPointerCapture(ctx, id);
    if (result.over) ClayWidgets_SetCursor(ctx, CLAY_WIDGETS_CURSOR_POINTER);
    if (result.over && ctx->input.pointerPressed) {
        ClayWidgets__CapturePointer(ctx, id.id);
        ctx->focusedId = focusId.id;
    }
    result.active = ctx->input.pointerDown && ctx->activeId == id.id;
    result.clicked = ClayWidgets__ConsumeClick(ctx, result.over && ctx->releasedActiveId == id.id);
    if (focusId.id == id.id && ClayWidgets__ActivateFocused(ctx, id)) result.clicked = true;
    return result;
}

ClayWidgets_Interaction ClayWidgets_InteractButton(ClayWidgets_Context *ctx, Clay_ElementId id) {
    if (!ctx) return CLAY__INIT(ClayWidgets_Interaction) CLAY__DEFAULT_STRUCT;
    return ClayWidgets__InteractButton(ctx, id, id);
}

void ClayWidgets_CapturePointer(ClayWidgets_Context *ctx, Clay_ElementId id) {
    if (ctx && !ctx->disabledDepth && ctx->input.pointerDown) ClayWidgets__CapturePointer(ctx, id.id);
}

bool ClayWidgets_IsDragging(const ClayWidgets_Context *ctx, Clay_ElementId id) {
    return ctx && !ctx->disabledDepth && id.id && ctx->activeId == id.id && ctx->input.pointerDown;
}

void ClayWidgets_ClearFocus(ClayWidgets_Context *ctx) {
    if (!ctx) return;
    ctx->focusedId = ctx->requestedFocusId = ctx->textInputId = 0;
    ctx->textPointerSelecting = false;
}

bool ClayWidgets_IsEditing(const ClayWidgets_Context *ctx) {
    return ctx && ctx->textInputId && ctx->focusedId == ctx->textInputId;
}

bool ClayWidgets_HasNavigationFocus(const ClayWidgets_Context *ctx) {
    return ctx && ctx->navigationId && ctx->navigationId == ctx->focusedId;
}

bool ClayWidgets_RegisterNavigation(ClayWidgets_Context *ctx, Clay_ElementId id, bool over) {
    if (!ClayWidgets_RegisterFocusable(ctx, id, over)) return false;
    ctx->navigationId = id.id;
    return true;
}

// A row in a list, table, tree or menu: hover and a click on release. It takes
// no focus of its own (its list is the Tab stop, if anything is) and does not
// capture the pointer, so a drag that starts on a row can still scroll the
// panel it sits in.
static ClayWidgets__Interaction ClayWidgets__InteractRow(ClayWidgets_Context *ctx, Clay_ElementId id) {
    ClayWidgets__Interaction result = {0};
    result.over = ClayWidgets_Hovered(ctx, id);
    if (result.over) ClayWidgets_SetCursor(ctx, CLAY_WIDGETS_CURSOR_POINTER);
    result.clicked = ClayWidgets__ConsumeClick(ctx, result.over);
    return result;
}

// Fill and text color of a selectable row - a list or table row, a menu or
// dropdown item, a tree row. Selected rows take the muted accent; the row under
// the pointer or the keyboard highlight takes the theme's selection bar and its
// text color; any other row is clear (see ClayWidgets__FadeToClear), so the
// highlight fades in and out over whatever the list is drawn on.
typedef struct ClayWidgets__RowColors {
    Clay_Color background, text;
} ClayWidgets__RowColors;

static ClayWidgets__RowColors ClayWidgets__RowColorsFor(const ClayWidgets_Context *ctx, bool selected, bool highlighted) {
    ClayWidgets__RowColors colors = { ClayWidgets__FadeToClear(ctx->theme.selectionColor), ctx->theme.textColor };
    if (selected && !ClayWidgets__IsBeveled(ctx)) {
        colors.background = ctx->theme.accentMutedColor;
    } else if (selected || highlighted) {
        colors.background = ctx->theme.selectionColor;
        colors.text = ctx->theme.onSelectionColor;
    }
    return colors;
}

static bool ClayWidgets__TypeAhead(ClayWidgets_Context *ctx, uint32_t id);
static bool ClayWidgets__PrefixMatches(Clay_String text, const char *prefix, int32_t length);

typedef Clay_String (*ClayWidgets__ItemTextFunction)(int32_t index, void *userData);

// Item text for widgets handed a plain Clay_String array.
static Clay_String ClayWidgets__ArrayItemText(int32_t index, void *userData) {
    return ((const Clay_String *)userData)[index];
}

#define CLAY_WIDGETS__NAV_HORIZONTAL (1u << 0) // Left/Right step instead of Up/Down
#define CLAY_WIDGETS__NAV_WRAP       (1u << 1) // stepping past either end wraps around

// Keyboard navigation over `count` items for a focused list-like widget:
// Home/End jump to the ends, the arrow keys step (clamping at the ends unless
// WRAP is set), and - when `text` is given - typing jumps to the next item
// whose label starts with what was typed, searching from the current item.
// *index may be -1 for "nothing yet"; the first step then lands on item 0.
// Returns true when *index changed.
static bool ClayWidgets__NavigateIndex(ClayWidgets_Context *ctx, uint32_t id, int32_t count, int32_t *index,
    uint32_t flags, ClayWidgets__ItemTextFunction text, void *userData) {
    if (count <= 0) {
        return false;
    }
    int32_t before = *index;
    int32_t current = before < 0 ? -1 : (before >= count ? count - 1 : before);
    bool horizontal = (flags & CLAY_WIDGETS__NAV_HORIZONTAL) != 0;
    bool wrap = (flags & CLAY_WIDGETS__NAV_WRAP) != 0;

    if (ctx->input.keyHome) current = 0;
    if (ctx->input.keyEnd) current = count - 1;
    if (text && ClayWidgets__TypeAhead(ctx, id)) {
        for (int32_t i = 0; i < count; ++i) {
            int32_t candidate = ((current < 0 ? 0 : current) + i) % count;
            if (ClayWidgets__PrefixMatches(text(candidate, userData), ctx->typeAhead, ctx->typeAheadLength)) {
                current = candidate;
                break;
            }
        }
    }
    if (horizontal ? ctx->input.keyRight : ctx->input.keyDown) {
        current = current < 0 ? 0 : (current < count - 1 ? current + 1 : (wrap ? 0 : current));
    }
    if (horizontal ? ctx->input.keyLeft : ctx->input.keyUp) {
        current = current <= 0 ? (wrap && current == 0 ? count - 1 : 0) : current - 1;
    }
    *index = current;
    return current != before;
}

// Register every eligible clip, including those not hovered yet. The pointer
// can enter a field as its parent scrolls beneath it between frames.
static void ClayWidgets__RegisterWheelRoute(ClayWidgets_Context *ctx, Clay_ElementId clipId, uint32_t focusId) {
    if (!ctx) return;
    if (ctx->wheelRouteCount >= CLAY_WIDGETS_MAX_FOCUSABLES) {
        ClayWidgets__ReportError(ctx, CLAY_WIDGETS__ERROR_FLAG_WHEEL_ROUTES,
            "wheel routing table full; raise CLAY_WIDGETS_MAX_FOCUSABLES");
        return;
    }
    int32_t i = ctx->wheelRouteCount++;
    ctx->wheelRoutes[i].clipId = clipId.id;
    ctx->wheelRoutes[i].focusId = focusId;
    ctx->wheelRoutes[i].focusedPanelId = clipId.id;
    ctx->wheelRoutes[i].panelId = ClayWidgets__CurrentScrollPanel(ctx).id;
}

// Floating scrollbars may be the only hovered elements. Give the track its
// owner's wheel policy, including focus-dependent forwarding for text areas.
static void ClayWidgets__RegisterScrollbarWheel(ClayWidgets_Context *ctx,
    Clay_ElementId trackId, Clay_ElementId containerId) {
    int32_t owner = -1;
    for (int32_t i = 0; i < ctx->wheelRouteCount; ++i)
        if (ctx->wheelRoutes[i].clipId == containerId.id) owner = i;
    int32_t index = ctx->wheelRouteCount;
    ClayWidgets__RegisterWheelRoute(ctx, trackId, 0);
    if (ctx->wheelRouteCount == index) return;
    if (owner >= 0) {
        ctx->wheelRoutes[index] = ctx->wheelRoutes[owner];
        ctx->wheelRoutes[index].clipId = trackId.id;
    } else {
        ctx->wheelRoutes[index].panelId = containerId.id;
    }
}

static void ClayWidgets__RegisterWheelFallthrough(ClayWidgets_Context *ctx, Clay_ElementId clipId) {
    ClayWidgets__RegisterWheelRoute(ctx, clipId, 0);
}

static void ClayWidgets__ResolveWheelRoute(ClayWidgets_Context *ctx) {
    ctx->wheelFallthroughId = ctx->wheelFallthroughPanelId = 0;
    for (int32_t i = 0; i < ctx->wheelRouteCount; ++i) {
        if (ctx->wheelRoutes[i].focusId && ctx->wheelRoutes[i].focusId == ctx->focusedId) continue;
        for (int axis = 0; axis < 2; ++axis)
            if (ctx->scrollMomentumIds[axis] == ctx->wheelRoutes[i].clipId) ctx->scrollMomentumRemaining[axis] = 0;
    }
    Clay_ElementIdArray hovered = Clay_GetPointerOverIds();
    for (int32_t h = 0; h < hovered.length; ++h) {
        for (int32_t i = 0; i < ctx->wheelRouteCount; ++i) {
            if (ctx->wheelRoutes[i].clipId != hovered.internalArray[h].id) continue;
            // Resolve focused editors explicitly too, so direct and smooth
            // wheels select the same container regardless of Clay's pool order.
            ctx->wheelFallthroughId = ctx->wheelRoutes[i].clipId;
            ctx->wheelFallthroughPanelId = ctx->wheelRoutes[i].focusId && ctx->wheelRoutes[i].focusId == ctx->focusedId
                ? ctx->wheelRoutes[i].focusedPanelId : ctx->wheelRoutes[i].panelId;
        }
    }
    ctx->wheelRouteCount = 0;
}

static int32_t ClayWidgets__CursorFromMouse(
    ClayWidgets_Context *ctx,
    const char *buffer,
    int32_t length,
    float mouseX,
    float contentOriginX,
    float scrollX
) {
    float localX = (mouseX - contentOriginX) + scrollX;
    return ClayWidgets__FindCursorFromLocalX(ctx, buffer, length, localX);
}

void ClayWidgets_Init(ClayWidgets_Context *ctx, ClayWidgets_Theme theme) {
    if (!ctx) {
        return;
    }
    memset(ctx, 0, sizeof(*ctx));
    ctx->theme = theme;
    ctx->animationsEnabled = true;
    ctx->scrollMomentumTime = 0.10f;
}

void ClayWidgets_SetMeasureTextFunction(ClayWidgets_Context *ctx, ClayWidgets_MeasureTextFunction measureText, void *userData) {
    if (!ctx) {
        return;
    }
    ctx->measureText = measureText;
    ctx->measureTextUserData = userData;
}

void ClayWidgets_SetClipboardFunctions(
    ClayWidgets_Context *ctx,
    ClayWidgets_GetClipboardTextFunction getText,
    ClayWidgets_SetClipboardTextFunction setText,
    void *userData
) {
    if (!ctx) {
        return;
    }
    ctx->getClipboardText = getText;
    ctx->setClipboardText = setText;
    ctx->clipboardUserData = userData;
}

void ClayWidgets_SetErrorHandler(ClayWidgets_Context *ctx, ClayWidgets_ErrorHandlerFunction handler, void *userData) {
    if (!ctx) {
        return;
    }
    ctx->errorHandler = handler;
    ctx->errorHandlerUserData = userData;
}

static void ClayWidgets__UpdateWheelMomentum(ClayWidgets_Context *ctx, Clay_Vector2 wheel) {
    Clay_ElementId target = {0};
    Clay_ElementIdArray hovered = Clay_GetPointerOverIds();
    for (int32_t i=0;i<hovered.length;++i) {
        if (Clay_GetScrollContainerData(hovered.internalArray[i]).found) target=hovered.internalArray[i];
    }
    bool interrupted = ctx->input.pointerDown || ctx->input.pointerPressed || ctx->input.pointerRightPressed
        || ctx->input.keyHome || ctx->input.keyEnd || ctx->input.keyUp || ctx->input.keyDown
        || ctx->input.keyLeft || ctx->input.keyRight || ctx->input.keyTab || ctx->input.keyEscape;
    float dt = ctx->input.deltaTime > 0 ? ctx->input.deltaTime : 0;
    float fraction = -expm1f(-dt / ctx->scrollMomentumTime);
    for (int axis=0;axis<2;++axis) {
        float delta = axis ? wheel.y : wheel.x;
        Clay_ElementId destination = target;
        if (axis && ctx->wheelFallthroughId) destination.id = ctx->wheelFallthroughPanelId;
        if (interrupted) ctx->scrollMomentumRemaining[axis]=0;
        if (delta != 0) {
            // A new target or direction takes over immediately; residual motion
            // never transfers from one panel to another.
            if (ctx->scrollMomentumIds[axis]!=destination.id || delta*ctx->scrollMomentumRemaining[axis]<0)
                ctx->scrollMomentumRemaining[axis]=0;
            ctx->scrollMomentumIds[axis]=destination.id;
            Clay_ScrollContainerData dest=Clay_GetScrollContainerData(destination);
            if (dest.found && dest.scrollPosition) {
                ctx->scrollMomentumPosition[axis]=axis ? dest.scrollPosition->y : dest.scrollPosition->x;
                ctx->scrollMomentumRemaining[axis]+=delta*10.0f;
            }
        }
        Clay_ElementId id={0};id.id=ctx->scrollMomentumIds[axis];
        Clay_ScrollContainerData scroll=Clay_GetScrollContainerData(id);
        if (!scroll.found || !scroll.scrollPosition || !(axis ? scroll.config.vertical : scroll.config.horizontal)) {
            ctx->scrollMomentumRemaining[axis]=0;continue;
        }
        float *position=axis ? &scroll.scrollPosition->y : &scroll.scrollPosition->x;
        // Reveal-selection and application-controlled scrolling take precedence.
        if (delta==0 && fabsf(*position-ctx->scrollMomentumPosition[axis])>0.01f) ctx->scrollMomentumRemaining[axis]=0;
        float maximum=fmaxf(0,axis ? scroll.contentDimensions.height-scroll.scrollContainerDimensions.height
            : scroll.contentDimensions.width-scroll.scrollContainerDimensions.width);
        float pending=ctx->scrollMomentumRemaining[axis];
        float step=fabsf(pending)<0.05f ? pending : pending*fraction;
        float next=ClayWidgets__Clamp(*position+step,-maximum,0);
        ctx->scrollMomentumRemaining[axis]=((next<=-maximum && pending<0) || (next>=0 && pending>0)) ? 0 : pending-step;
        *position=next;
        ctx->scrollMomentumPosition[axis]=next;
    }
}

// Classic 3D edges and drop shadows ------------------------------------------
//
// Under a beveled theme an element's edge is four colors (an outer and an inner
// band, each split across the top/left and bottom/right diagonal) and a Clay
// element carries exactly one border color. Nesting four wrapper elements per
// control to get four colors would cost layout elements, distort hit testing
// and touch every widget's sizing, so the edges are painted after layout
// instead: widgets tag their element with ClayWidgets_SetEdge, and EndFrame
// splices plain rectangle commands into the render command array around each
// tagged element's own background rectangle. Renderers see ordinary rectangles.

#define CLAY_WIDGETS__DECOR_SHADOW (1u << 0)
#define CLAY_WIDGETS__DECOR_FOCUS  (1u << 1)
#define CLAY_WIDGETS__DECOR_CORNER (1u << 2)
#define CLAY_WIDGETS__DECOR_BLOCKS (1u << 3)

// Slot for `id` in the open-addressed decoration table, or NULL when the table
// is full (create) or the id isn't decorated (lookup).
static ClayWidgets_Decoration *ClayWidgets__FindDecoration(ClayWidgets_Context *ctx, uint32_t id, bool create) {
    uint32_t mask = (uint32_t)CLAY_WIDGETS_MAX_DECORATIONS - 1u;
    uint32_t slot = id & mask;
    for (uint32_t probe = 0; probe <= mask; ++probe) {
        ClayWidgets_Decoration *entry = &ctx->decorations[(slot + probe) & mask];
        if (entry->id == id) {
            return entry;
        }
        if (entry->id == 0) {
            if (!create) {
                return NULL;
            }
            entry->id = id;
            entry->edge = CLAY_WIDGETS_EDGE_NONE;
            entry->flags = 0;
            ctx->decorationCount++;
            return entry;
        }
    }
    return NULL;
}

// This frame's slot for an element, reporting the one way it can fail.
static ClayWidgets_Decoration *ClayWidgets__DecorationSlot(ClayWidgets_Context *ctx, Clay_ElementId id) {
    if (!ctx || id.id == 0) {
        return NULL;
    }
    ClayWidgets_Decoration *entry = ClayWidgets__FindDecoration(ctx, id.id, true);
    if (!entry) {
        ClayWidgets__ReportError(ctx, CLAY_WIDGETS__ERROR_FLAG_DECORATIONS,
            "decoration table full - raise CLAY_WIDGETS_MAX_DECORATIONS");
    }
    return entry;
}

// Merges a 3D edge request into this frame's table. Requests for the same
// element accumulate, so a widget can ask for an edge and a shadow separately.
// Bevel-only: on a flat theme there is no edge to paint.
static void ClayWidgets__Decorate(ClayWidgets_Context *ctx, Clay_ElementId id, ClayWidgets_Edge edge, uint8_t flags) {
    if (!ctx || ctx->theme.edgeStyle != CLAY_WIDGETS_EDGE_STYLE_BEVEL) {
        return;
    }
    ClayWidgets_Decoration *entry = ClayWidgets__DecorationSlot(ctx, id);
    if (!entry) {
        return;
    }
    if (edge != CLAY_WIDGETS_EDGE_NONE) {
        entry->edge = (uint8_t)edge;
    }
    entry->flags |= flags;
}

void ClayWidgets_SetEdge(ClayWidgets_Context *ctx, Clay_ElementId id, ClayWidgets_Edge edge) {
    ClayWidgets__Decorate(ctx, id, edge, 0);
}

void ClayWidgets_SetShadow(ClayWidgets_Context *ctx, Clay_ElementId id) {
    if (ctx && ctx->theme.shadowOffset > 0) {
        ClayWidgets__Decorate(ctx, id, CLAY_WIDGETS_EDGE_NONE, CLAY_WIDGETS__DECOR_SHADOW);
    }
}

void ClayWidgets_SetCornerRadius(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_CornerRadius radius) {
    ClayWidgets_Decoration *entry = ClayWidgets__DecorationSlot(ctx, id);
    if (!entry) {
        return;
    }
    entry->flags |= CLAY_WIDGETS__DECOR_CORNER;
    entry->corner = radius;
}

// Draws the focus rectangle inside a beveled control. Flat themes show focus by
// recoloring the border instead, so this is bevel-only.
static void ClayWidgets__FocusRect(ClayWidgets_Context *ctx, Clay_ElementId id) {
    ClayWidgets__Decorate(ctx, id, CLAY_WIDGETS_EDGE_NONE, CLAY_WIDGETS__DECOR_FOCUS);
}

// True while the theme draws classic beveled chrome instead of flat borders.
// Widgets consult it only where the two looks genuinely differ in more than a
// color - a white field that must not tint on focus, a check mark instead of a
// filled chip, a label that shifts into a pressed edge.
static bool ClayWidgets__IsBeveled(const ClayWidgets_Context *ctx) {
    return ctx && ctx->theme.edgeStyle == CLAY_WIDGETS_EDGE_STYLE_BEVEL;
}

static uint16_t ClayWidgets__ScrollBarWidth(const ClayWidgets_Context *ctx) {
    return (uint16_t)(ClayWidgets__IsBeveled(ctx) ? CLAY_WIDGETS_SCROLLBAR_WIDTH + 8 : CLAY_WIDGETS_SCROLLBAR_WIDTH);
}

// The filled arrow used on the small square command buttons.
static void ClayWidgets__Arrow(Clay_Color color, bool down) {
    CLAY_AUTO_ID({ .layout = { .childAlignment = { .x = CLAY_ALIGN_X_CENTER }, .layoutDirection = CLAY_TOP_TO_BOTTOM } }) {
        for (int i = 0; i < 4; ++i) {
            float width = (float)(1 + 2 * (down ? 3 - i : i));
            CLAY_AUTO_ID({
                .layout = { .sizing = { .width = CLAY_SIZING_FIXED(width), .height = CLAY_SIZING_FIXED(1) } },
                .backgroundColor = color,
            }) {}
        }
    }
}

// The places where the two looks differ the same way in several widgets are
// answered here, so those widgets don't each branch on the edge style.

// Thickness of the edge a framed widget draws - a 1px line, or the two bands
// of a 3D edge - which is how far its content has to stay clear of the frame.
static uint16_t ClayWidgets__EdgeInset(const ClayWidgets_Context *ctx) {
    return (uint16_t)(ClayWidgets__IsBeveled(ctx) ? 2 : 1);
}

// Background of an editable field. Flat themes tint a focused field; a beveled
// field stays paper white, its sunken edge and focus rectangle carrying the
// state. Disabled, it flattens toward the surface.
static Clay_Color ClayWidgets__FieldFill(const ClayWidgets_Context *ctx, bool focused) {
    if (ctx->disabledDepth) {
        return ClayWidgets__MixColor(ctx->theme.fieldColor, ctx->theme.surfaceColor, ctx->theme.disabledMix);
    }
    return (focused && !ClayWidgets__IsBeveled(ctx)) ? ctx->theme.hoverColor : ctx->theme.fieldColor;
}

// Fill and label color of the chosen one in a row of toggle buttons (a
// segment, a pill tab). Flat themes fill it with the accent; a classic one is
// pushed in and keeps the control face, its sunken edge marking it.
static ClayWidgets__RowColors ClayWidgets__ToggledColors(const ClayWidgets_Context *ctx) {
    ClayWidgets__RowColors colors = { ctx->theme.accentColor, ctx->theme.surfaceColor };
    if (ClayWidgets__IsBeveled(ctx)) {
        colors.background = ctx->theme.pressedColor;
        colors.text = ctx->theme.textColor;
    }
    return colors;
}

// The Clay border a widget declares for one of its edges: the usual flat line,
// or nothing at all under a beveled theme, where the edge is painted from the
// decoration table instead and a flat line would just box it in.
static Clay_BorderElementConfig ClayWidgets__EdgeBorder(const ClayWidgets_Context *ctx, Clay_Color color, Clay_BorderWidth width) {
    Clay_BorderElementConfig border = CLAY__INIT(Clay_BorderElementConfig) CLAY__DEFAULT_STRUCT;
    if (!ctx || ctx->theme.edgeStyle == CLAY_WIDGETS_EDGE_STYLE_BEVEL) {
        return border;
    }
    border.color = color;
    border.width = width;
    return border;
}

// The common case: a 1px line on all four sides.
static Clay_BorderElementConfig ClayWidgets__Border(const ClayWidgets_Context *ctx, Clay_Color color) {
    Clay_BorderWidth width = CLAY__INIT(Clay_BorderWidth) CLAY__DEFAULT_STRUCT;
    width.left = 1;
    width.right = 1;
    width.top = 1;
    width.bottom = 1;
    return ClayWidgets__EdgeBorder(ctx, color, width);
}

// One band of a 3D edge: the color of its top/left run and of its bottom/right
// run. A raised edge is {light, dark} outside and {highlight, shadow} inside; a
// sunken edge is that mirrored, which is what makes it read as a hole.
typedef struct ClayWidgets__EdgeBand {
    Clay_Color topLeft;
    Clay_Color bottomRight;
} ClayWidgets__EdgeBand;

// Fills `bands` (outermost first) for an edge role and returns how many there
// are: 2 for the full classic edge, 1 for the thin variants, 0 for none.
static int32_t ClayWidgets__EdgeBands(const ClayWidgets_Theme *theme, ClayWidgets_Edge edge, ClayWidgets__EdgeBand bands[3]) {
    switch (edge) {
        case CLAY_WIDGETS_EDGE_TAB_PAGE:
        case CLAY_WIDGETS_EDGE_TAB:
        case CLAY_WIDGETS_EDGE_RAISED:
            bands[0] = CLAY__INIT(ClayWidgets__EdgeBand) { theme->edgeLightColor, theme->edgeDarkColor };
            bands[1] = CLAY__INIT(ClayWidgets__EdgeBand) { theme->edgeHighlightColor, theme->edgeShadowColor };
            return 2;
        case CLAY_WIDGETS_EDGE_SUNKEN:
            bands[0] = CLAY__INIT(ClayWidgets__EdgeBand) { theme->edgeShadowColor, theme->edgeHighlightColor };
            bands[1] = CLAY__INIT(ClayWidgets__EdgeBand) { theme->edgeDarkColor, theme->edgeLightColor };
            return 2;
        case CLAY_WIDGETS_EDGE_RAISED_THIN:
            bands[0] = CLAY__INIT(ClayWidgets__EdgeBand) { theme->edgeHighlightColor, theme->edgeShadowColor };
            return 1;
        case CLAY_WIDGETS_EDGE_SUNKEN_THIN:
            bands[0] = CLAY__INIT(ClayWidgets__EdgeBand) { theme->edgeShadowColor, theme->edgeHighlightColor };
            return 1;
        case CLAY_WIDGETS_EDGE_GROUP:
            bands[0] = CLAY__INIT(ClayWidgets__EdgeBand) { theme->edgeShadowColor, theme->edgeHighlightColor };
            bands[1] = CLAY__INIT(ClayWidgets__EdgeBand) { theme->edgeHighlightColor, theme->edgeShadowColor };
            return 2;
        case CLAY_WIDGETS_EDGE_DEFAULT_BUTTON:
            bands[0] = CLAY__INIT(ClayWidgets__EdgeBand) { theme->edgeDarkColor, theme->edgeDarkColor };
            bands[1] = CLAY__INIT(ClayWidgets__EdgeBand) { theme->edgeHighlightColor, theme->edgeDarkColor };
            bands[2] = CLAY__INIT(ClayWidgets__EdgeBand) { theme->edgeLightColor, theme->edgeShadowColor };
            return 3;
        case CLAY_WIDGETS_EDGE_FRAME:
            bands[0] = CLAY__INIT(ClayWidgets__EdgeBand) { theme->edgeDarkColor, theme->edgeDarkColor };
            return 1;
        case CLAY_WIDGETS_EDGE_NONE:
        default:
            return 0;
    }
}

static Clay_RenderCommand ClayWidgets__DecorationRect(const Clay_RenderCommand *source, float x, float y, float width, float height, Clay_Color color) {
    Clay_RenderCommand command = CLAY__INIT(Clay_RenderCommand) CLAY__DEFAULT_STRUCT;
    command.boundingBox = CLAY__INIT(Clay_BoundingBox) { x, y, width, height };
    command.renderData.rectangle.backgroundColor = color;
    command.userData = source->userData;
    command.id = source->id;
    command.zIndex = source->zIndex;
    command.commandType = CLAY_RENDER_COMMAND_TYPE_RECTANGLE;
    return command;
}

// Count and emit from the same snapped geometry so the in-place splice reserves
// exactly the required room. Bound the number of marks on very wide controls.
static int32_t ClayWidgets__PaintPattern(const ClayWidgets_Theme *theme, const ClayWidgets_Decoration *decoration,
    const Clay_RenderCommand *source, int32_t bands, Clay_RenderCommand *out) {
    float x = floorf(source->boundingBox.x), y = floorf(source->boundingBox.y);
    float w = floorf(source->boundingBox.x + source->boundingBox.width) - x;
    float h = floorf(source->boundingBox.y + source->boundingBox.height) - y;
    if (w <= 0 || h <= 0) return 0;
    if (decoration->flags & CLAY_WIDGETS__DECOR_BLOCKS) {
        float pitch = fmaxf(ceilf(w / 128), floorf(h * 0.72f) + 2);
        int32_t count = (int32_t)floorf((w + 1) / pitch);
        if (out) for (int32_t i = 0; i < count; ++i) {
            float offset = pitch * (i + 1) - 2;
            out[i] = ClayWidgets__DecorationRect(source, x + offset, y, fminf(2, w - offset), h, theme->surfaceAltColor);
        }
        return count;
    }
    if (!(decoration->flags & CLAY_WIDGETS__DECOR_FOCUS)) return 0;
    float inset = (float)bands + 1;
    x += inset; y += inset; w -= 2 * inset; h -= 2 * inset;
    if (w < 2 || h < 2) return 0;
    float dash = fmaxf(1, ceilf(fmaxf(w, h) / 256));
    float step = 2 * dash;
    int32_t nx = (int32_t)ceilf(w / step), ny = (int32_t)ceilf((h - 3) / step);
    if (out) {
        for (int32_t i = 0; i < nx; ++i) {
            float d = step * i, length = fminf(dash, w - d);
            *out++ = ClayWidgets__DecorationRect(source, x + d, y, length, 1, theme->focusRingColor);
            *out++ = ClayWidgets__DecorationRect(source, x + d, y + h - 1, length, 1, theme->focusRingColor);
        }
        for (int32_t i = 0; i < ny; ++i) {
            float d = 2 + step * i, length = fminf(dash, h - 1 - d);
            *out++ = ClayWidgets__DecorationRect(source, x, y + d, 1, length, theme->focusRingColor);
            *out++ = ClayWidgets__DecorationRect(source, x + w - 1, y + d, 1, length, theme->focusRingColor);
        }
    }
    return 2 * (nx + ny);
}

static int32_t ClayWidgets__DecorationRectsAfter(const ClayWidgets_Theme *theme,
    const ClayWidgets_Decoration *decoration, const Clay_RenderCommand *source) {
    ClayWidgets__EdgeBand bands[3];
    int32_t n = ClayWidgets__EdgeBands(theme, (ClayWidgets_Edge)decoration->edge, bands);
    return 4 * n + ClayWidgets__PaintPattern(theme, decoration, source, n, NULL);
}

// Paints the bands (and focus rectangle) for one decorated element into `out`,
// in draw order, and returns how many commands were written - always exactly
// what ClayWidgets__DecorationRectsAfter promised, so a band with no room left
// degrades to empty rectangles rather than desynchronising the splice.
// Geometry is snapped to whole pixels: a half-pixel highlight reads as a smear.
static int32_t ClayWidgets__PaintEdge(
    const ClayWidgets_Theme *theme,
    const ClayWidgets_Decoration *decoration,
    const Clay_RenderCommand *source,
    Clay_RenderCommand *out
) {
    ClayWidgets__EdgeBand bands[3];
    int32_t bandCount = ClayWidgets__EdgeBands(theme, (ClayWidgets_Edge)decoration->edge, bands);
    float x = floorf(source->boundingBox.x);
    float y = floorf(source->boundingBox.y);
    float width = floorf(source->boundingBox.x + source->boundingBox.width) - x;
    float height = floorf(source->boundingBox.y + source->boundingBox.height) - y;
    if (decoration->edge == CLAY_WIDGETS_EDGE_GROUP) {
        float captionInset = floorf(theme->fontSizeBody * 0.5f);
        y += captionInset;
        height -= captionInset;
    }
    int32_t written = 0;

    for (int32_t band = 0; band < bandCount; ++band) {
        float inset = (float)band;
        float bandWidth = width - inset * 2.0f;
        float bandHeight = height - inset * 2.0f;
        if (bandWidth < 1.0f || bandHeight < 1.0f) {
            for (int32_t i = 0; i < 4; ++i) {
                out[written++] = ClayWidgets__DecorationRect(source, x, y, 0.0f, 0.0f, bands[band].topLeft);
            }
            continue;
        }
        // Top/left first, bottom/right second: the second run wins the two
        // corners they share, which is what gives the classic mitred edge.
        float top = decoration->edge == CLAY_WIDGETS_EDGE_TAB_PAGE ? 0.0f : 1.0f;
        out[written++] = ClayWidgets__DecorationRect(source, x + inset, y + inset, bandWidth, top, bands[band].topLeft);
        out[written++] = ClayWidgets__DecorationRect(source, x + inset, y + inset, 1.0f, bandHeight, bands[band].topLeft);
        out[written++] = ClayWidgets__DecorationRect(source, x + inset, y + height - inset - 1.0f, bandWidth, decoration->edge == CLAY_WIDGETS_EDGE_TAB ? 0.0f : 1.0f, bands[band].bottomRight);
        out[written++] = ClayWidgets__DecorationRect(source, x + width - inset - 1.0f, y + inset, 1.0f, bandHeight, bands[band].bottomRight);
    }

    return written + ClayWidgets__PaintPattern(theme, decoration, source, bandCount, out + written);
}

// The two strips of a hard drop shadow: down the right side and along the
// bottom, offset diagonally so the element looks lifted off the surface.
static void ClayWidgets__PaintShadow(const ClayWidgets_Theme *theme, const Clay_RenderCommand *source, Clay_RenderCommand *out) {
    float offset = (float)theme->shadowOffset;
    float x = floorf(source->boundingBox.x);
    float y = floorf(source->boundingBox.y);
    float width = floorf(source->boundingBox.x + source->boundingBox.width) - x;
    float height = floorf(source->boundingBox.y + source->boundingBox.height) - y;
    out[0] = ClayWidgets__DecorationRect(source, x + width, y + offset, offset, height, theme->shadowColor);
    out[1] = ClayWidgets__DecorationRect(source, x + offset, y + height, width, offset, theme->shadowColor);
}

// Splices this frame's edges and shadows into Clay's render command array.
//
// Clay emits an element's own background rectangle (preceded by its scissor,
// when it clips) before descending into its children, so an edge painted right
// after that rectangle sits under the element's content - where a border
// belongs - and a shadow painted before the scissor sits under the element
// itself. The array is rewritten back-to-front in place, which is safe because
// the write cursor always leads the read cursor by the number of commands still
// to be inserted - and when there is nothing to insert the rewrite collapses to
// a self-copy that still stamps in the corner overrides.
static void ClayWidgets__PaintDecorations(ClayWidgets_Context *ctx, Clay_RenderCommandArray *commands) {
    if (!ctx || ctx->decorationCount == 0) {
        return;
    }

    int32_t extra = 0;
    for (int32_t i = 0; i < commands->length; ++i) {
        Clay_RenderCommand *command = Clay_RenderCommandArray_Get(commands, i);
        if (command->commandType != CLAY_RENDER_COMMAND_TYPE_RECTANGLE) {
            continue;
        }
        ClayWidgets_Decoration *decoration = ClayWidgets__FindDecoration(ctx, command->id, false);
        if (!decoration) {
            continue;
        }
        extra += ClayWidgets__DecorationRectsAfter(&ctx->theme, decoration, command);
        if (decoration->flags & CLAY_WIDGETS__DECOR_SHADOW) {
            extra += 2;
        }
    }
    if (commands->length + extra > commands->capacity) {
        // Every edge or none: a half-decorated frame looks broken, and the fix
        // is the same either way - give Clay a bigger arena.
        ClayWidgets__ReportError(ctx, CLAY_WIDGETS__ERROR_FLAG_DECORATIONS,
            "not enough render commands for beveled edges - raise Clay's maxElementCount");
        return;
    }

    Clay_RenderCommand *array = commands->internalArray;
    int32_t write = commands->length + extra;
    for (int32_t read = commands->length - 1; read >= 0; --read) {
        Clay_RenderCommand command = array[read];
        ClayWidgets_Decoration *decoration = command.commandType == CLAY_RENDER_COMMAND_TYPE_RECTANGLE
            ? ClayWidgets__FindDecoration(ctx, command.id, false)
            : NULL;
        if (!decoration) {
            array[--write] = command;
            continue;
        }

        if (decoration->flags & CLAY_WIDGETS__DECOR_CORNER) {
            command.renderData.rectangle.cornerRadius = decoration->corner;
        }

        int32_t after = ClayWidgets__DecorationRectsAfter(&ctx->theme, decoration, &command);
        write -= after;
        if (after > 0) {
            ClayWidgets__PaintEdge(&ctx->theme, decoration, &command, &array[write]);
        }
        array[--write] = command;
        if (decoration->flags & CLAY_WIDGETS__DECOR_SHADOW) {
            // Keep the shadow outside the element's own scissor, or it would be
            // clipped away by the very box it falls outside of.
            if (read > 0
                && array[read - 1].commandType == CLAY_RENDER_COMMAND_TYPE_SCISSOR_START
                && array[read - 1].id == command.id) {
                array[--write] = array[read - 1];
                read--;
            }
            write -= 2;
            ClayWidgets__PaintShadow(&ctx->theme, &command, &array[write]);
        }
    }
    commands->length += extra;
}

void ClayWidgets_BeginFrame(
    ClayWidgets_Context *ctx,
    ClayWidgets_Input input,
    Clay_Dimensions layoutSize,
    bool enableDragScroll
) {
    if (!ctx) {
        return;
    }

    ctx->input = input;
    ctx->shortcutsBlocked = false;
    ctx->activeDeclaredId = 0;
    ctx->navigationId = ctx->declaredEditorId = 0;
    ctx->popupDeclared = false;
    ctx->releasedActiveId = !input.pointerDown ? ctx->activeId : 0;
    if (!input.pointerDown) ctx->activeId = 0;
    ctx->layoutDimensions = layoutSize;
    ctx->textScratchNext = 0;
    ctx->scrollPanelDepth = 0;
    ctx->tableDepth = 0;
    ctx->splitDepth = 0;
    ctx->frameErrorFlags = 0;
    ctx->cursor = CLAY_WIDGETS_CURSOR_DEFAULT;
    ctx->overlayDepth = 0;
    // The focus trap is last frame's topmost modal: widgets declared before a
    // modal have already registered by the time BeginModal runs, so
    // registration during this frame's layout checks the previous frame's.
    ctx->focusTrapId = ctx->modalCount ? ctx->modalIds[ctx->modalCount - 1] : 0;
    ctx->modalCountPrev = ctx->modalCount;
    ctx->modalCount = 0;
    ctx->menuTriggerCountPrev = ctx->menuTriggerCount;
    ctx->menuTriggerCount = 0;
    if (ctx->decorationCount) {
        memset(ctx->decorations, 0, sizeof(ctx->decorations));
        ctx->decorationCount = 0;
    }
    ctx->currentModalId = 0;
    ctx->focusFirst = false;
    ctx->animFrame++;
    ctx->elapsedTime += input.deltaTime;
    ClayWidgets__AdvanceFocus(ctx);
    ctx->focusCount = 0;
    if (ctx->focusedId == ctx->textInputId) {
        ctx->caretBlinkTime += input.deltaTime;
        if (ctx->caretBlinkTime > 1.0f) {
            ctx->caretBlinkTime = fmodf(ctx->caretBlinkTime, 1.0f);
        }
    } else {
        ctx->textPointerSelecting = false;
        ctx->textInputId = 0;
        ctx->textCursor = 0;
        ctx->textSelectionAnchor = 0;
        ctx->textScrollX = 0.0f;
        ctx->textPreferredX = -1.0f;
        ctx->caretBlinkTime = 0.0f;
    }
    ctx->clickConsumed = ctx->suppressPointerRelease && input.pointerReleased && !input.pointerPressed;
    if (!input.pointerDown || input.pointerPressed || input.pointerReleased) ctx->suppressPointerRelease = false;

    Clay_SetLayoutDimensions(layoutSize);

    Clay_Vector2 pointerPosition = { input.mouseX, input.mouseY };
    Clay_Vector2 scrollDelta = { input.scrollX, input.scrollY };
    Clay_SetPointerState(pointerPosition, input.pointerDown);
    ClayWidgets__ResolveWheelRoute(ctx);

    // While a widget has captured the pointer (a slider or scroll-bar thumb being
    // dragged, a held button), suppress pointer drag-scrolling so moving the mouse
    // adjusts that widget instead of also scrolling the panel underneath it. The
    // wheel (scrollDelta) still passes through. activeId persists across the drag,
    // so this holds for every frame after the initial press.
    bool dragScroll = enableDragScroll && ctx->activeId == 0;
    bool smoothWheel = ctx->animationsEnabled && ctx->scrollMomentumTime > 0;
    Clay_Vector2 clayWheel = scrollDelta;
    if (ctx->wheelFallthroughId) clayWheel.y = 0;
    Clay_UpdateScrollContainers(dragScroll, smoothWheel ? CLAY__INIT(Clay_Vector2) {0} : clayWheel, input.deltaTime);
    if (smoothWheel) ClayWidgets__UpdateWheelMomentum(ctx,scrollDelta);
    else memset(ctx->scrollMomentumRemaining,0,sizeof(ctx->scrollMomentumRemaining));

    // Apply the routed wheel once to its resolved destination.
    if (!smoothWheel && scrollDelta.y != 0 && ctx->wheelFallthroughId && ctx->wheelFallthroughPanelId) {
        Clay_ElementId panelId = CLAY__INIT(Clay_ElementId) CLAY__DEFAULT_STRUCT;
        panelId.id = ctx->wheelFallthroughPanelId;
        Clay_ScrollContainerData panelScroll = Clay_GetScrollContainerData(panelId);
        if (panelScroll.found && panelScroll.scrollPosition) {
            float maxScroll = panelScroll.contentDimensions.height - panelScroll.scrollContainerDimensions.height;
            if (maxScroll < 0.0f) {
                maxScroll = 0.0f;
            }
            float y = panelScroll.scrollPosition->y + scrollDelta.y * 10.0f; // match Clay's wheel step
            panelScroll.scrollPosition->y = ClayWidgets__Clamp(y, -maxScroll, 0.0f);
        }
    }
    // Layout registers next frame's eligible clips afresh.
    ctx->wheelFallthroughId = 0;

    Clay_BeginLayout();
}

Clay_RenderCommandArray ClayWidgets_EndFrame(ClayWidgets_Context *ctx) {
    // Forward the frame's own deltaTime so Clay transitions and the widget
    // animations (ClayWidgets__AnimTo) can never run on different clocks.
    Clay_RenderCommandArray result = Clay_EndLayout(ctx ? ctx->input.deltaTime : 0.0f);
    ClayWidgets__PaintDecorations(ctx, &result);
    if (ctx && ctx->modalCount != ctx->modalCountPrev) memset(ctx->scrollMomentumRemaining,0,sizeof(ctx->scrollMomentumRemaining));
    // A removed editor cannot blur itself. Do this before restoring modal
    // focus so the opener can acquire its caret again on the next frame.
    if (ClayWidgets_IsEditing(ctx) && ctx->declaredEditorId != ctx->textInputId) {
        ctx->focusedId = ctx->textInputId = 0;
        ctx->textPointerSelecting = false;
    }
    if (ctx && ctx->modalCount < ctx->modalCountPrev) {
        ctx->focusedId = ctx->modalReturnFocus[ctx->modalCount];
    }
    if (ctx && ctx->activeId != ctx->activeDeclaredId) ctx->activeId = 0;
    // A popup whose owner was not declared this frame has left the screen.
    if (ctx && !ctx->popupDeclared) ctx->openPopupId = ctx->popupPanelId = 0;
    return result;
}

static void ClayWidgets__ScrollIntoView(Clay_ElementId item, Clay_ElementId panel) {
    Clay_ElementData box = Clay_GetElementData(item);
    Clay_ElementData viewport = Clay_GetElementData(panel);
    Clay_ScrollContainerData scroll = Clay_GetScrollContainerData(panel);
    if (!box.found || !viewport.found || !scroll.found || !scroll.scrollPosition) return;
    float top = box.boundingBox.y - viewport.boundingBox.y;
    float bottom = top + box.boundingBox.height;
    if (top < 0) scroll.scrollPosition->y -= top;
    else if (bottom > viewport.boundingBox.height) scroll.scrollPosition->y -= bottom - viewport.boundingBox.height;
    float max = scroll.contentDimensions.height - scroll.scrollContainerDimensions.height;
    scroll.scrollPosition->y = ClayWidgets__Clamp(scroll.scrollPosition->y, max > 0 ? -max : 0, 0);
}

static bool ClayWidgets__TypeAhead(ClayWidgets_Context *ctx, uint32_t id) {
    if (!ctx->input.textUtf8 || ctx->input.textUtf8Length <= 0 || ctx->input.controlDown) return false;
    if (ctx->typeAheadId != id || ctx->elapsedTime - ctx->typeAheadTime > 0.8f) ctx->typeAheadLength = 0;
    ctx->typeAheadId = id; ctx->typeAheadTime = ctx->elapsedTime;
    for (int32_t i = 0; i < ctx->input.textUtf8Length && ctx->typeAheadLength < 63; ++i)
        ctx->typeAhead[ctx->typeAheadLength++] = ctx->input.textUtf8[i];
    ctx->typeAhead[ctx->typeAheadLength] = 0;
    return true;
}
static bool ClayWidgets__PrefixMatches(Clay_String text, const char *prefix, int32_t length) {
    if (text.length < length || !text.chars) return false;
    for (int32_t i = 0; i < length; ++i) {
        unsigned char a = (unsigned char)text.chars[i], b = (unsigned char)prefix[i];
        if (a >= 'A' && a <= 'Z') a += 'a' - 'A';
        if (b >= 'A' && b <= 'Z') b += 'a' - 'A';
        if (a != b) return false;
    }
    return true;
}

// Popups ---------------------------------------------------------------------
//
// A popup is a floating panel that belongs to an owner widget and goes away
// when the user is done with it: a combo's dropdown, a menu-bar menu, a context
// menu. Only one is open at a time (ctx->openPopupId is its owner), so opening
// one closes any other, and the rules they share live here: how one is
// dismissed, where it goes on screen, what its panel looks like, and where
// keyboard focus returns when it closes.

static bool ClayWidgets__PopupIsOpen(const ClayWidgets_Context *ctx, Clay_ElementId owner) {
    return owner.id != 0 && ctx->openPopupId == owner.id;
}

// `returnFocusId` takes keyboard focus back when the popup is dismissed with
// Escape or by choosing an item.
static void ClayWidgets__OpenPopup(ClayWidgets_Context *ctx, Clay_ElementId owner, uint32_t returnFocusId) {
    ctx->openPopupId = owner.id;
    ctx->popupReturnFocus = returnFocusId;
    ctx->popupDeclared = true;
    ctx->shortcutsBlocked = true;
}

static void ClayWidgets__ClosePopup(ClayWidgets_Context *ctx, bool restoreFocus) {
    if (restoreFocus) {
        ctx->focusedId = ctx->popupReturnFocus;
    }
    ctx->openPopupId = 0;
    ctx->popupPanelId = 0;
}

// Call once a frame for an open popup, before declaring its panel: marks it
// alive for this frame and applies the shared dismissal rules. Escape closes it
// and hands focus back; a press that lands outside the panel, its scroll bar
// and `anchor` (the trigger it hangs from - pass a zero id when there is none)
// closes it and leaves focus wherever the press put it. Returns whether the
// popup is still open.
static bool ClayWidgets__KeepPopupOpen(ClayWidgets_Context *ctx, Clay_ElementId panel, Clay_ElementId anchor) {
    ctx->popupDeclared = true;
    ctx->shortcutsBlocked = true;
    if (ctx->input.keyEscape) {
        ctx->input.keyEscape = false;
        ClayWidgets__ClosePopup(ctx, true);
        return false;
    }
    if (ctx->input.pointerPressed
        && !Clay_PointerOver(panel)
        && !Clay_PointerOver(ClayWidgets__ChildId(panel, CLAY_STRING("ClayWidgetsScrollBarTrack"), 0))
        && !(anchor.id && Clay_PointerOver(anchor))) {
        ClayWidgets__ClosePopup(ctx, false);
        return false;
    }
    return true;
}

// Where a popup hanging off `anchor` goes. It opens below the anchor, or above
// when it doesn't fit below and there is more room above; `maxHeight` is the
// room on the chosen side and `shiftX` slides it left to stay inside the
// layout's right edge. Works from last frame's boxes, falling back to the
// estimates on the frame the popup opens.
typedef struct ClayWidgets__PopupPlacement {
    bool up;
    float maxHeight;
    float shiftX;
    float anchorWidth;
} ClayWidgets__PopupPlacement;

static ClayWidgets__PopupPlacement ClayWidgets__PlacePopup(const ClayWidgets_Context *ctx, Clay_ElementId anchor,
    Clay_ElementId panel, float estimatedWidth, float estimatedHeight, float gap) {
    ClayWidgets__PopupPlacement placement = { false, ctx->layoutDimensions.height, 0.0f, 0.0f };
    Clay_ElementData anchorData = Clay_GetElementData(anchor);
    Clay_ElementData panelData = Clay_GetElementData(panel);
    if (!anchorData.found) {
        return placement;
    }
    float width = panelData.found ? panelData.boundingBox.width : estimatedWidth;
    float height = panelData.found ? panelData.boundingBox.height : estimatedHeight;
    float spaceAbove = anchorData.boundingBox.y - gap;
    float spaceBelow = ctx->layoutDimensions.height - (anchorData.boundingBox.y + anchorData.boundingBox.height) - gap;
    placement.up = spaceBelow < height && spaceAbove > spaceBelow;
    placement.maxHeight = fmaxf(1.0f, placement.up ? spaceAbove : spaceBelow);
    placement.shiftX = fminf(0.0f, ctx->layoutDimensions.width - anchorData.boundingBox.x - width);
    placement.anchorWidth = anchorData.boundingBox.width;
    return placement;
}

// The standard look of a popup's panel: a bordered plate in the alternate
// surface color whose items stack vertically and scroll when they don't fit.
// The caller fills in sizing, padding and where it floats (and may restyle it)
// before handing it to ClayWidgets__BeginPopupPanel.
static Clay_ElementDeclaration ClayWidgets__PopupPanelDeclaration(const ClayWidgets_Context *ctx) {
    Clay_ElementDeclaration declaration = CLAY__INIT(Clay_ElementDeclaration) CLAY__DEFAULT_STRUCT;
    declaration.layout.layoutDirection = CLAY_TOP_TO_BOTTOM;
    declaration.backgroundColor = ctx->theme.surfaceAltColor;
    declaration.cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusSm);
    declaration.clip.vertical = true;
    declaration.border = ClayWidgets__Border(ctx, ctx->theme.borderColor);
    return declaration;
}

// Opens a popup's panel on its own overlay layer, raised and shadowed. Declare
// the items, then call ClayWidgets__EndPopupPanel. Returns false (and opens
// nothing) when the overlay stack is full.
static bool ClayWidgets__BeginPopupPanel(ClayWidgets_Context *ctx, Clay_ElementId panel, Clay_ElementDeclaration declaration) {
    if (!ClayWidgets__PushOverlay(ctx, 300)) {
        return false;
    }
    ctx->popupPanelId = panel.id;
    ClayWidgets_SetEdge(ctx, panel, CLAY_WIDGETS_EDGE_RAISED);
    ClayWidgets_SetShadow(ctx, panel);
    declaration.floating.zIndex = ClayWidgets__OverlayZ(ctx, 0);
    ClayWidgets__BeginScrollElement(panel, declaration);
    return true;
}

static void ClayWidgets__EndPopupPanel(ClayWidgets_Context *ctx) {
    ClayWidgets__EndElement();
    ClayWidgets__PopOverlay(ctx);
}

// disabledDepth counts the scopes open at or inside the one that disabled; an
// enabled scope outside any disabled one leaves no trace, which is why End can
// tell the two apart without a stack. Input and theme are swapped once, by the
// outermost disabling scope.
void ClayWidgets_BeginDisabled(ClayWidgets_Context *ctx, bool disabled) {
    if (!ctx) return;
    if (ctx->disabledDepth > 0) {
        ctx->disabledDepth++;
        return;
    }
    if (!disabled) return;
    ctx->disabledDepth = 1;
    ctx->enabledInput = ctx->input;
    ctx->enabledTheme = ctx->theme;
    memset(&ctx->input, 0, sizeof(ctx->input));
    ctx->input.deltaTime = ctx->enabledInput.deltaTime;
    ctx->theme.textColor = ctx->theme.textMutedColor;
    ctx->theme.accentColor = ClayWidgets__MixColor(ctx->theme.accentColor, ctx->theme.surfaceColor, ctx->theme.disabledMix);
}

void ClayWidgets_EndDisabled(ClayWidgets_Context *ctx) {
    if (!ctx || ctx->disabledDepth == 0) return;
    if (--ctx->disabledDepth == 0) {
        ctx->input = ctx->enabledInput;
        ctx->theme = ctx->enabledTheme;
    }
}

#endif

#endif
