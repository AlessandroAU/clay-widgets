#ifndef CLAY_WIDGETS_ACTION_H
#define CLAY_WIDGETS_ACTION_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before action.h"
#endif

typedef struct ClayWidgets_Shortcut {
    int32_t key;
    Clay_String label;
    bool control, shift, alt;
} ClayWidgets_Shortcut;

typedef struct ClayWidgets_Action {
    Clay_String label;
    ClayWidgets_Shortcut shortcut;
    bool disabled;
    void (*invoke)(void *userData);
    void *userData;
} ClayWidgets_Action;

bool ClayWidgets_ActionButton(ClayWidgets_Context *ctx, Clay_ElementId id, const ClayWidgets_Action *action,
    ClayWidgets_ButtonOptions options);
bool ClayWidgets_ActionMenuItem(ClayWidgets_Context *ctx, Clay_ElementId id, const ClayWidgets_Action *action);
// Dispatch application shortcuts after declaring widgets and overlays, before EndFrame.
bool ClayWidgets_ActionShortcut(ClayWidgets_Context *ctx, const ClayWidgets_Action *action);

#ifdef CLAY_WIDGETS_IMPLEMENTATION
static bool ClayWidgets__InvokeAction(ClayWidgets_Context *ctx, const ClayWidgets_Action *action) {
    if (ctx->input.shortcutKey == action->shortcut.key) ctx->input.shortcutKey = 0;
    action->invoke(action->userData);
    return true;
}

bool ClayWidgets_ActionButton(ClayWidgets_Context *ctx, Clay_ElementId id, const ClayWidgets_Action *action,
    ClayWidgets_ButtonOptions options) {
    if (!ctx || !action) return false;
    options.disabled = options.disabled || action->disabled || !action->invoke;
    return ClayWidgets_Button(ctx, id, action->label, options) && ClayWidgets__InvokeAction(ctx, action);
}

bool ClayWidgets_ActionMenuItem(ClayWidgets_Context *ctx, Clay_ElementId id, const ClayWidgets_Action *action) {
    if (!ctx || !action) return false;
    ClayWidgets_BeginDisabled(ctx, action->disabled || !action->invoke);
    bool chosen = ClayWidgets__MenuRow(ctx, id, action->label, NULL, action->shortcut.label);
    ClayWidgets_EndDisabled(ctx);
    return chosen && ClayWidgets__InvokeAction(ctx, action);
}

bool ClayWidgets_ActionShortcut(ClayWidgets_Context *ctx, const ClayWidgets_Action *action) {
    if (!ctx || !action || !action->invoke || action->disabled || ctx->disabledDepth || ctx->shortcutsBlocked
        || ctx->input.compositionLength > 0) return false;
    const ClayWidgets_Shortcut *key = &action->shortcut;
    return key->key && key->key == ctx->input.shortcutKey && key->control == ctx->input.controlDown
        && key->shift == ctx->input.shiftDown && key->alt == ctx->input.altDown && ClayWidgets__InvokeAction(ctx, action);
}
#endif
#endif
