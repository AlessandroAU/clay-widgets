#ifndef CLAY_WIDGETS_TREE_H
#define CLAY_WIDGETS_TREE_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before tree.h"
#endif

// Tree view rows. The caller owns the hierarchy and recurses; these draw one
// indented row each. TreeNode is a branch: it shows a twisty, toggles the
// caller's `expanded` bool on click, and returns the (possibly updated) expanded
// state - declare the node's children only when it returns true, passing
// depth + 1. TreeLeaf is a leaf row (indented to align under a branch's label)
// and returns true on the frame it is clicked. Depth is 0 for roots.
//
//   if (ClayWidgets_TreeNode(&ui, CLAY_ID("Src"), CLAY_STRING("src"), 0, &srcOpen)) {
//       ClayWidgets_TreeLeaf(&ui, CLAY_ID("Main"), CLAY_STRING("main.cpp"), 1);
//   }
bool ClayWidgets_TreeNode(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String label, int32_t depth, bool *expanded);
bool ClayWidgets_TreeLeaf(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String label, int32_t depth);

typedef struct ClayWidgets_TreeItem {
    Clay_ElementId id;
    Clay_String label;
    const struct ClayWidgets_TreeItem *children;
    int32_t childCount;
    bool *expanded; // caller-owned branch state; null for leaves
} ClayWidgets_TreeItem;

// One Tab stop. currentId remembers the active row across frames. Returns the
// activated leaf (borrowed from items) on click or Enter, otherwise null.
const ClayWidgets_TreeItem *ClayWidgets_TreeView(ClayWidgets_Context *ctx, Clay_ElementId id,
    Clay_String label, const ClayWidgets_TreeItem *items, int32_t count, uint32_t *currentId);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

// Renders one indented tree row. `twisty` is the disclosure glyph for branches
// or an empty string for leaves (which still reserve the glyph's width so labels
// line up).
static void ClayWidgets__DrawTreeRow(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String label,
    int32_t depth, Clay_String twisty, bool over, bool focused) {
    if (depth < 0) {
        depth = 0;
    }
    bool classic = ClayWidgets__IsBeveled(ctx);
    uint16_t indent = (uint16_t)(ctx->theme.spacing.sm + depth * 18);

    CLAY(id, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
            .padding = { .left = indent, .right = ctx->theme.spacing.sm, .top = ctx->theme.spacing.xs, .bottom = ctx->theme.spacing.xs },
            .childGap = ctx->theme.spacing.xs,
            .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
            .layoutDirection = CLAY_LEFT_TO_RIGHT,
        },
        .backgroundColor = classic ? ctx->theme.fieldColor : (over || focused) ? ctx->theme.selectionColor : ClayWidgets__FadeToClear(ctx->theme.selectionColor),
        .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusSm),
        .border = { .color = ctx->theme.focusRingColor, .width = { .left = (uint16_t)(focused && !classic ? 2 : 0) } },
        .transition = ClayWidgets__ColorTransition(ctx),
    }) {
        CLAY_AUTO_ID({
            .layout = {
                .sizing = { .width = CLAY_SIZING_FIXED(14), .height = CLAY_SIZING_FIT(0, 0) },
                .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER },
            },
        }) {
            if (twisty.length > 0 && twisty.chars) {
                if (classic) {
                    CLAY_AUTO_ID({
                        .layout = {
                            .sizing = { .width = CLAY_SIZING_FIXED(9), .height = CLAY_SIZING_FIXED(9) },
                            .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER },
                        },
                        .border = { .color = ctx->theme.borderColor, .width = CLAY_BORDER_ALL(1) },
                    }) {
                        CLAY_AUTO_ID({
                            .layout = { .sizing = { .width = CLAY_SIZING_FIXED(5), .height = CLAY_SIZING_FIXED(1) } },
                            .backgroundColor = ctx->theme.textColor,
                        }) {
                            if (twisty.chars[0] == '>') CLAY_AUTO_ID({
                                .layout = { .sizing = { .width = CLAY_SIZING_FIXED(1), .height = CLAY_SIZING_FIXED(5) } },
                                .backgroundColor = ctx->theme.textColor,
                                .floating = {
                                    .attachPoints = { .element = CLAY_ATTACH_POINT_CENTER_CENTER, .parent = CLAY_ATTACH_POINT_CENTER_CENTER },
                                    .pointerCaptureMode = CLAY_POINTER_CAPTURE_MODE_PASSTHROUGH,
                                    .attachTo = CLAY_ATTACH_TO_PARENT, .clipTo = CLAY_CLIP_TO_ATTACHED_PARENT,
                                },
                            }) {}
                        }
                    }
                } else {
                    ClayWidgets__Text(ctx, twisty, (over || focused) ? ctx->theme.onSelectionColor : ctx->theme.textMutedColor);
                }
            }
        }
        if (classic) {
            CLAY_AUTO_ID({
                .layout = { .padding = { .left = 2, .right = 2 } },
                .backgroundColor = focused ? ctx->theme.selectionColor : ctx->theme.fieldColor,
            }) {
                ClayWidgets__TextLine(ctx, label, focused ? ctx->theme.onSelectionColor : ctx->theme.textColor);
            }
        } else {
            ClayWidgets__TextLine(ctx, label, (over || focused) ? ctx->theme.onSelectionColor : ctx->theme.textColor);
        }
    }

}

static bool ClayWidgets__TreeRow(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String label, int32_t depth, Clay_String twisty) {
    ClayWidgets__Interaction interaction = ClayWidgets__InteractRow(ctx, id);
    ClayWidgets__DrawTreeRow(ctx, id, label, depth, twisty, interaction.over, false);
    return interaction.clicked;
}

bool ClayWidgets_TreeNode(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String label, int32_t depth, bool *expanded) {
    if (!ctx || !expanded) {
        return false;
    }
    Clay_String twisty = *expanded ? CLAY_STRING("v") : CLAY_STRING(">");
    if (ClayWidgets__TreeRow(ctx, id, label, depth, twisty)) {
        *expanded = !(*expanded);
    }
    return *expanded;
}

bool ClayWidgets_TreeLeaf(ClayWidgets_Context *ctx, Clay_ElementId id, Clay_String label, int32_t depth) {
    if (!ctx) {
        return false;
    }
    Clay_String none = { 0 };
    return ClayWidgets__TreeRow(ctx, id, label, depth, none);
}

typedef struct ClayWidgets__TreeNavigation {
    const ClayWidgets_TreeItem *current, *previous, *next, *parent, *last, *hovered, *requested;
} ClayWidgets__TreeNavigation;

static bool ClayWidgets__TreeBranch(const ClayWidgets_TreeItem *item) {
    return item->expanded && item->children && item->childCount > 0;
}

static void ClayWidgets__TreeSemantic(ClayWidgets_Context *ctx, Clay_ElementId id, uint32_t parent,
    ClayWidgets_SemanticRole role, Clay_String label, bool focused, bool branch, bool expanded) {
    if (!ctx->semantic) return;
    ClayWidgets_SemanticNode node = {0};
    node.id = id; node.parentId = parent; node.role = role; node.label = label;
    node.bounds = Clay_GetElementData(id).boundingBox;
    node.focused = focused; node.disabled = ctx->disabledDepth > 0;
    node.expandable = branch; node.expanded = expanded;
    ctx->semantic(&node, ctx->semanticUserData);
}

static void ClayWidgets__ScanTree(ClayWidgets_Context *ctx, const ClayWidgets_TreeItem *items, int32_t count,
    const ClayWidgets_TreeItem *parent, uint32_t currentId, ClayWidgets__TreeNavigation *nav) {
    for (int32_t i = 0; i < count; ++i) {
        const ClayWidgets_TreeItem *item = &items[i];
        if (nav->current && nav->current == nav->last) nav->next = item;
        if (item->id.id == currentId) {
            nav->current = item;
            nav->previous = nav->last;
            nav->parent = parent;
        }
        nav->last = item;
        ClayWidgets__KeepPointerCapture(ctx, item->id);
        if (Clay_PointerOver(item->id)) nav->hovered = item;
        if (ctx->requestedFocusId == item->id.id) nav->requested = item;
        if (ClayWidgets__TreeBranch(item) && *item->expanded)
            ClayWidgets__ScanTree(ctx, item->children, item->childCount, item, currentId, nav);
    }
}

static void ClayWidgets__DrawTreeItems(ClayWidgets_Context *ctx, const ClayWidgets_TreeItem *items,
    int32_t count, int32_t depth, uint32_t parent, uint32_t focusedRow) {
    for (int32_t i = 0; i < count; ++i) {
        const ClayWidgets_TreeItem *item = &items[i];
        bool branch = ClayWidgets__TreeBranch(item);
        bool expanded = branch && *item->expanded;
        bool focused = item->id.id == focusedRow;
        bool over = ClayWidgets__Hovered(ctx, item->id);
        if (over) ClayWidgets__SetCursor(ctx, CLAY_WIDGETS_CURSOR_POINTER);
        Clay_String twisty = branch ? (expanded ? CLAY_STRING("v") : CLAY_STRING(">")) : CLAY_STRING("");
        ClayWidgets__DrawTreeRow(ctx, item->id, item->label, depth, twisty, over, focused);
        ClayWidgets__TreeSemantic(ctx, item->id, parent, CLAY_WIDGETS_ROLE_TREE_ITEM, item->label, focused, branch, expanded);
        if (expanded) ClayWidgets__DrawTreeItems(ctx, item->children, item->childCount, depth + 1, item->id.id, focusedRow);
    }
}

const ClayWidgets_TreeItem *ClayWidgets_TreeView(ClayWidgets_Context *ctx, Clay_ElementId id,
    Clay_String label, const ClayWidgets_TreeItem *items, int32_t count, uint32_t *currentId) {
    if (!ctx || !currentId || count < 0 || (count && !items)) return NULL;
    ClayWidgets__TreeNavigation nav = {0};
    uint32_t previous = *currentId;
    ClayWidgets__ScanTree(ctx, items, count, NULL, previous ? previous : (count ? items[0].id.id : 0), &nav);
    const ClayWidgets_TreeItem *current = nav.current ? nav.current : (count ? items : NULL);
    if (nav.requested && !ctx->disabledDepth &&
        (!ctx->focusTrapId || ctx->currentModalId == ctx->focusTrapId)) {
        current = nav.requested;
        ctx->requestedFocusId = id.id;
    }
    if (current && current != nav.current) {
        // A focus request or a model edit changed the starting row.
        nav = CLAY__INIT(ClayWidgets__TreeNavigation) {0};
        ClayWidgets__ScanTree(ctx, items, count, NULL, current->id.id, &nav);
    }
    bool focused = current && ClayWidgets__RegisterFocusable(ctx, id, nav.hovered != NULL);
    if (!current && ctx->focusedId == id.id) ctx->focusedId = 0;
    const ClayWidgets_TreeItem *activated = NULL;
    if (focused) {
        bool activate = ctx->input.keyEnter || ctx->input.keySpace;
        if (nav.hovered && ctx->input.pointerPressed) {
            current = nav.hovered;
            ClayWidgets__CapturePointer(ctx, current->id.id);
        }
        if (nav.hovered && ctx->releasedActiveId == nav.hovered->id.id && ClayWidgets__ConsumeClick(ctx, true)) {
            current = nav.hovered;
            activate = true;
        }
        bool branch = ClayWidgets__TreeBranch(current);
        if (activate) {
            if (branch) *current->expanded = !*current->expanded;
            else activated = current;
        } else if (ctx->input.keyRight && branch) {
            if (*current->expanded) current = &current->children[0];
            else *current->expanded = true;
        } else if (ctx->input.keyLeft) {
            if (branch && *current->expanded) *current->expanded = false;
            else if (nav.parent) current = nav.parent;
        } else if (ctx->input.keyHome) current = items;
        else if (ctx->input.keyEnd) current = nav.last;
        else if (ctx->input.keyDown && nav.next) current = nav.next;
        else if (ctx->input.keyUp && nav.previous) current = nav.previous;
    }
    *currentId = current ? current->id.id : 0;
    if (focused && (previous != *currentId || ctx->input.keyTab)) {
        ClayWidgets__Reveal(ctx, current->id);
    }
    ClayWidgets__TreeSemantic(ctx, id, ctx->currentModalId, CLAY_WIDGETS_ROLE_TREE, label, false, false, false);
    CLAY(id, { .layout = { .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0) },
        .layoutDirection = CLAY_TOP_TO_BOTTOM } }) {
        ClayWidgets__DrawTreeItems(ctx, items, count, 0, id.id, focused ? *currentId : 0);
    }
    return activated;
}

#endif

#endif
