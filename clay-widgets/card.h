#ifndef CLAY_WIDGETS_CARD_H
#define CLAY_WIDGETS_CARD_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before card.h"
#endif

// A card / group box: a bordered, padded surface with an optional title header
// and a separator, used to group related controls. Begin/End wrap the body:
//
//   ClayWidgets_BeginCard(&ui, CLAY_ID("Network"), CLAY_STRING("Network"), {});
//   ClayWidgets_Checkbox(&ui, CLAY_ID("Wifi"), CLAY_STRING("Wi-Fi"), &wifi);
//   ClayWidgets_Slider(&ui, CLAY_ID("Bw"), bw, opts);
//   ClayWidgets_EndCard(&ui);
//
// Pass an empty title for an untitled panel (no header row or separator).
typedef struct ClayWidgets_CardOptions {
    // Zero-initialized, a card grows to its parent's width and fits its
    // content's height. Set either axis to size it explicitly (a zero width
    // always means "grow", so ask for a fitted width with a non-zero minimum).
    Clay_SizingAxis width;
    Clay_SizingAxis height;
} ClayWidgets_CardOptions;
void ClayWidgets_BeginCard(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String title, ClayWidgets_CardOptions options);
void ClayWidgets_EndCard(ClayWidgets_Context *ctx);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

void ClayWidgets_BeginCard(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String title, ClayWidgets_CardOptions options) {
    if (!ctx) {
        return;
    }
    Clay_SizingAxis width = options.width;
    if (width.type == CLAY__SIZING_TYPE_FIT && width.size.minMax.min == 0.0f && width.size.minMax.max == 0.0f) {
        width = CLAY_SIZING_GROW(0);
    }

    bool caption = ClayWidgets__IsBeveled(ctx) && title.length > 0 && title.chars;
    Clay_Padding padding = CLAY_PADDING_ALL(ctx->theme.spacing.lg);
    if (caption) padding.top = 0;
    ClayWidgets_SetEdge(ctx, id, caption ? CLAY_WIDGETS_EDGE_GROUP : CLAY_WIDGETS_EDGE_RAISED);
    ClayWidgets__BeginElement(id, CLAY__INIT(Clay_ElementDeclaration) {
        .layout = {
            .sizing = { .width = width, .height = options.height },
            .padding = padding,
            .childGap = ctx->theme.spacing.md,
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
        },
        .backgroundColor = ctx->theme.surfaceAltColor,
        .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusMd),
        .border = ClayWidgets__Border(ctx, ctx->theme.borderColor),
    });

    if (caption) {
        CLAY_AUTO_ID({
            .layout = { .padding = { .left = 3, .right = 3 } },
            .backgroundColor = ctx->theme.surfaceAltColor,
        }) {
            ClayWidgets__Text(ctx, title, ctx->theme.textColor);
        }
    } else if (title.length > 0 && title.chars) {
        // A section header: the heading font at a size between body and page
        // heading, followed by a divider that separates it from the body.
        CLAY_TEXT(title, {
            .textColor = ctx->theme.textColor,
            .fontId = ctx->theme.fontHeading,
            .fontSize = (uint16_t)(ctx->theme.fontSizeBody + 2),
        });
        ClayWidgets_Separator(ctx);
    }
}

void ClayWidgets_EndCard(ClayWidgets_Context *ctx) {
    if (!ctx) {
        return;
    }
    ClayWidgets__EndElement(); // card surface
}

#endif

#endif
