#ifndef CLAY_WIDGETS_TOGGLE_H
#define CLAY_WIDGETS_TOGGLE_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before toggle.h"
#endif

// An on/off switch. Behaves like a checkbox (click or focus+Enter flips the
// bound bool) but reads as a sliding pill: the track fills with the accent
// color when on and a round knob slides from left (off) to right (on). Pass an
// empty label for a compact, label-less switch. Returns true on the frame the
// value changes. Wrap it in ClayWidgets_BeginDisabled to grey it out.
bool ClayWidgets_Toggle(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String text, bool *value);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

bool ClayWidgets_Toggle(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String text, bool *value) {
    if (!ctx || !value) {
        return false;
    }
    if (ClayWidgets__IsBeveled(ctx)) return ClayWidgets_Checkbox(ctx, id, text, value);
    bool disabled = ctx->disabledDepth > 0;

    ClayWidgets__Interaction interaction = ClayWidgets__InteractButton(ctx, id, id);
    bool over = interaction.over;
    bool focused = interaction.focused;
    bool clicked = interaction.clicked;
    if (clicked) *value = !*value;

    // Built from the same inline-control size as the check box and radio, so a
    // row mixing all three lines up at any type scale. The ratios reproduce the
    // original 40x22 track with its 18px knob at 16px body text.
    const float trackPad = 2.0f;
    const float trackHeight = ClayWidgets__ControlSize(ctx) + 2.0f;
    const float trackWidth = roundf(trackHeight * 1.8f);
    const float knobSize = trackHeight - 2.0f * trackPad;

    // Track fills with the accent when on; the knob slides from left (off) to
    // right (on). The Clay color transition eases the track fill; the knob's
    // horizontal position is an eased scalar (0 = off, 1 = on) driven into
    // the track's left padding, since a slide isn't a property of one element.
    Clay_Color trackColor = *value ? ctx->theme.accentColor : ctx->theme.surfaceAltColor;
    Clay_Color knobColor = ctx->theme.onAccentColor;
    if (disabled) {
        // The disabled scope has already muted the accent an on-track uses.
        if (!*value) trackColor = ClayWidgets__MixColor(trackColor, ctx->theme.surfaceColor, ctx->theme.disabledMix);
        knobColor = ClayWidgets__MixColor(knobColor, ctx->theme.surfaceColor, ctx->theme.disabledMix);
    }
    float knobT = ClayWidgets__AnimTo(ctx, id.id, *value ? 1.0f : 0.0f, 18.0f);
    float knobTravel = trackWidth - 2.0f * trackPad - knobSize;
    uint16_t knobLeftPad = (uint16_t)(trackPad + knobT * knobTravel + 0.5f);

    // On, the accent fill already draws the pill, so an outline would only add a
    // seam between the fill and the surface behind it. Off, the track is
    // surfaceAltColor, which a theme is free to set equal to its surface color -
    // there the outline is the only thing showing the control is present at all.
    // Hover and focus outline in either state, because that ring is the focus
    // affordance and dropping it would leave keyboard users without one.
    uint16_t trackOutline = (uint16_t)((!*value || focused || over) ? 1 : 0);
    // Same reasoning for the knob: it carries itself against the accent fill, but
    // not against an unfilled track.
    uint16_t knobOutline = (uint16_t)(*value ? 0 : 1);

    // The track owns a color transition, so it needs an id that is stable
    // across frames by contract - Clay's auto ids are derived from the parent
    // id and child position, which happens to be stable here but is
    // documented as unsupported for transitions.
    Clay_ElementId trackId = ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsToggleTrack"), 0);

    CLAY(id, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_FIT(0, 0), .height = CLAY_SIZING_FIT(0, 0) },
            .childGap = ctx->theme.spacing.sm,
            .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
            .layoutDirection = CLAY_LEFT_TO_RIGHT,
        },
    }) {
        CLAY(trackId, {
            .layout = {
                .sizing = {
                    .width = CLAY_SIZING_FIXED(trackWidth),
                    .height = CLAY_SIZING_FIXED(trackHeight),
                },
                .padding = { .left = knobLeftPad, .right = (uint16_t)trackPad, .top = (uint16_t)trackPad, .bottom = (uint16_t)trackPad },
                .childAlignment = {
                    .x = CLAY_ALIGN_X_LEFT,
                    .y = CLAY_ALIGN_Y_CENTER,
                },
            },
            .backgroundColor = trackColor,
            .cornerRadius = CLAY_CORNER_RADIUS(trackHeight * 0.5f),
            .border = {
                .color = (focused || over) ? ctx->theme.focusRingColor : ctx->theme.borderColor,
                .width = { .left = trackOutline, .right = trackOutline, .top = trackOutline, .bottom = trackOutline },
            },
            .transition = ClayWidgets__ColorTransition(ctx),
        }) {
            CLAY_AUTO_ID({
                .layout = {
                    .sizing = {
                        .width = CLAY_SIZING_FIXED(knobSize),
                        .height = CLAY_SIZING_FIXED(knobSize),
                    },
                },
                .backgroundColor = knobColor,
                .cornerRadius = CLAY_CORNER_RADIUS(knobSize * 0.5f),
                .border = {
                    .color = ctx->theme.borderColor,
                    .width = { .left = knobOutline, .right = knobOutline, .top = knobOutline, .bottom = knobOutline },
                },
            }) {}
        }

        if (text.length > 0 && text.chars) {
            ClayWidgets__Text(ctx, text, ctx->theme.textColor);
        }
    }

    ClayWidgets__Describe(ctx, id, CLAY_WIDGETS_ROLE_CHECKBOX, text, *value, false);
    return clicked;
}

#endif

#endif
