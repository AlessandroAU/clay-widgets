#ifndef CLAY_WIDGETS_BUTTON_H
#define CLAY_WIDGETS_BUTTON_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before button.h"
#endif

typedef enum ClayWidgets_ButtonVariant {
    CLAY_WIDGETS_BUTTON_DEFAULT = 0,
    CLAY_WIDGETS_BUTTON_PRIMARY = 1,
    CLAY_WIDGETS_BUTTON_DANGER  = 2,
} ClayWidgets_ButtonVariant;

// Zero-initialize for a plain button: default variant, enabled, sized to its
// label.
typedef struct ClayWidgets_ButtonOptions {
    ClayWidgets_ButtonVariant variant;
    bool disabled;
    // Optional sizing override. The zero value is CLAY_SIZING_FIT(0, 0) on
    // both axes, i.e. the default wrap-to-label behavior; set it for e.g. a
    // fixed square icon button or a full-width toolbar button.
    Clay_Sizing sizing;
} ClayWidgets_ButtonOptions;

// Returns true on the frame the button is clicked (a release over the button
// the press started on, or Enter/Space while focused).
bool ClayWidgets_Button(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String text, ClayWidgets_ButtonOptions options);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

bool ClayWidgets_Button(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String text, ClayWidgets_ButtonOptions options) {
    if (!ctx) {
        return false;
    }
    ClayWidgets_BeginDisabled(ctx, options.disabled);
    bool disabled = ctx->disabledDepth > 0;
    ClayWidgets__Interaction interaction = ClayWidgets__InteractButton(ctx, id, id);

    // Per-variant resting / hover / pressed fills and text color. DEFAULT is
    // theme-driven; PRIMARY and DANGER derive hover and pressed from their own
    // base (the theme's accent, or the danger color badges and toasts share).
    Clay_Color base = ctx->theme.surfaceAltColor;
    Clay_Color hover = ctx->theme.hoverColor;
    Clay_Color pressed = ctx->theme.pressedColor;
    Clay_Color textColor = ctx->theme.textColor;
    bool classic = ClayWidgets__IsBeveled(ctx);
    if (!classic && (options.variant == CLAY_WIDGETS_BUTTON_PRIMARY || options.variant == CLAY_WIDGETS_BUTTON_DANGER)) {
        base = options.variant == CLAY_WIDGETS_BUTTON_PRIMARY ? ctx->theme.accentColor : ctx->theme.dangerColor;
        hover = ClayWidgets__MixColor(base, CLAY__INIT(Clay_Color) {255, 255, 255, 255}, 0.12f);
        pressed = ClayWidgets__MixColor(base, CLAY__INIT(Clay_Color) {0, 0, 0, 255}, 0.15f);
        textColor = ctx->theme.onAccentColor;
    }

    Clay_Color color = interaction.active ? pressed : interaction.over ? hover : base;
    if (disabled) {
        // Every variant flattens to the same muted plate with muted text.
        color = ClayWidgets__MixColor(ctx->theme.surfaceAltColor, ctx->theme.surfaceColor, ctx->theme.disabledMix);
        textColor = ctx->theme.textMutedColor;
    }

    // Pressed sinks the edge and, on a beveled theme, nudges the label a pixel
    // down and right along with it - the classic "button goes in" cue. A
    // disabled button keeps its raised edge and greys out only the label.
    Clay_Padding padding = CLAY_PADDING_ALL(ctx->theme.spacing.md);
    if (classic) {
        padding.left = padding.right = options.sizing.width.type == CLAY__SIZING_TYPE_FIXED ? 1 : ctx->theme.spacing.lg;
        padding.top = padding.bottom = options.sizing.height.type == CLAY__SIZING_TYPE_FIXED ? 1 : 4;
    }
    if (interaction.active && classic && padding.right > 0 && padding.bottom > 0) {
        padding.left = (uint16_t)(padding.left + 1);
        padding.top = (uint16_t)(padding.top + 1);
        padding.right = (uint16_t)(padding.right - 1);
        padding.bottom = (uint16_t)(padding.bottom - 1);
    }
    ClayWidgets_Edge edge = options.variant == CLAY_WIDGETS_BUTTON_PRIMARY && !disabled
        ? CLAY_WIDGETS_EDGE_DEFAULT_BUTTON : CLAY_WIDGETS_EDGE_RAISED;
    ClayWidgets_SetEdge(ctx, id, interaction.active ? CLAY_WIDGETS_EDGE_SUNKEN : edge);
    if (interaction.focused) {
        ClayWidgets__FocusRect(ctx, id);
    }

    CLAY(id, {
        .layout = {
            .sizing = options.sizing,
            .padding = padding,
            .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER },
        },
        .backgroundColor = color,
        .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusMd),
        .border = ClayWidgets__Border(ctx, interaction.focused ? ctx->theme.focusRingColor : ctx->theme.borderColor),
        .transition = ClayWidgets__ColorTransition(ctx),
    }) {
        Clay_TextElementConfig label = ClayWidgets__BodyText(ctx, textColor);
        label.textAlignment = CLAY_TEXT_ALIGN_CENTER;
        CLAY_TEXT(text, label);
    }

    ClayWidgets__Describe(ctx, id, CLAY_WIDGETS_ROLE_BUTTON, text, false, false);
    ClayWidgets_EndDisabled(ctx);
    return interaction.clicked;
}

#endif

#endif
