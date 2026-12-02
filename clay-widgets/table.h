#ifndef CLAY_WIDGETS_TABLE_H
#define CLAY_WIDGETS_TABLE_H

#ifndef CLAY_WIDGETS_H
#error "Include widgets.h before table.h"
#endif

// A simple data table / grid. Define columns (title + a Clay sizing per column),
// call BeginTable to open the framed table and draw the header, then emit one
// TableRow per record, then EndTable. Rows are zebra-striped, hover-highlighted
// and selectable (TableRow returns true on click). Up to
// CLAY_WIDGETS_MAX_TABLE_COLUMNS columns. For sorting, column resizing,
// multi-selection or thousands of rows, use ClayWidgets_DataTable instead.
//
//   ClayWidgets_TableColumn cols[] = {
//       { CLAY_STRING("Name"), CLAY_SIZING_GROW(0) },
//       { CLAY_STRING("Size"), CLAY_SIZING_FIXED(90) },
//   };
//   if (ClayWidgets_BeginTable(&ui, CLAY_ID("Files"), cols, 2)) {
//       for (int r = 0; r < n; r++) {
//           Clay_String cells[] = { rows[r].name, rows[r].size };
//           if (ClayWidgets_TableRow(&ui, rowId(r), cells, 2, r, r == selectedRow)) selectedRow = r;
//       }
//       ClayWidgets_EndTable(&ui);
//   }
typedef struct ClayWidgets_TableColumn {
    Clay_String title;
    Clay_SizingAxis width;
} ClayWidgets_TableColumn;

// Emit rows and call EndTable only when BeginTable returns true.
bool ClayWidgets_BeginTable(ClayWidgets_Context *ctx, Clay_ElementId id, const ClayWidgets_TableColumn *columns, int32_t columnCount);
bool ClayWidgets_TableRow(ClayWidgets_Context *ctx, Clay_ElementId rowId, const Clay_String *cells, int32_t cellCount, int32_t rowIndex, bool selected);
void ClayWidgets_EndTable(ClayWidgets_Context *ctx);

#ifdef CLAY_WIDGETS_IMPLEMENTATION

// One table cell: padded, left-aligned, sized by its column, text on one line.
static void ClayWidgets__TableCell(ClayWidgets_Context *ctx, Clay_SizingAxis width, Clay_String text, Clay_TextElementConfig style) {
    style.wrapMode = CLAY_TEXT_WRAP_NONE;
    CLAY_AUTO_ID({
        .layout = {
            .sizing = { .width = width, .height = CLAY_SIZING_FIT(0, 0) },
            .padding = CLAY_PADDING_ALL(ctx->theme.spacing.sm),
            .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
        },
    }) {
        CLAY_TEXT(text, style);
    }
}

bool ClayWidgets_BeginTable(ClayWidgets_Context *ctx, Clay_ElementId id, const ClayWidgets_TableColumn *columns, int32_t columnCount) {
    if (!ctx || !columns || columnCount <= 0 || ctx->tableDepth >= CLAY_WIDGETS_MAX_TABLE_NESTING) {
        return false;
    }
    int32_t depth = ctx->tableDepth++;
    if (columnCount > CLAY_WIDGETS_MAX_TABLE_COLUMNS) {
        ClayWidgets__ReportError(ctx, CLAY_WIDGETS__ERROR_FLAG_TABLE_COLS,
            "table has more columns than CLAY_WIDGETS_MAX_TABLE_COLUMNS; extra columns are dropped.");
        columnCount = CLAY_WIDGETS_MAX_TABLE_COLUMNS;
    }
    ctx->tables[depth].lastRowId = 0;
    ctx->tables[depth].columnCount = columnCount;
    for (int32_t i = 0; i < columnCount; ++i) {
        ctx->tables[depth].columnWidths[i] = columns[i].width;
    }

    // The table clips horizontally (so columns can't spill past its rounded
    // frame), which makes Clay treat it as a scroll container. It can't scroll
    // vertically, so register it to let a vertical wheel fall through to an
    // enclosing scroll panel rather than being eaten here.
    ClayWidgets__RegisterWheelFallthrough(ctx, id);

    // A list view: white well, raised header buttons across the top.
    ClayWidgets_SetEdge(ctx, id, CLAY_WIDGETS_EDGE_SUNKEN);
    ClayWidgets__BeginElement(id, CLAY__INIT(Clay_ElementDeclaration) {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
            .padding = CLAY_PADDING_ALL((uint16_t)(ClayWidgets__IsBeveled(ctx) ? 2 : 0)),
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
        },
        .backgroundColor = ctx->theme.fieldColor,
        .cornerRadius = CLAY_CORNER_RADIUS((float)ctx->theme.radiusMd),
        .clip = { .horizontal = true, .vertical = false, .childOffset = { 0, 0 } },
        .border = ClayWidgets__Border(ctx, ctx->theme.borderColor),
    });

    // Header row: a darker strip with muted column titles, divided from the body.
    // The container's padding is zero except under a beveled theme, whose corner
    // radius is zero, so the container's radius is also the header's.
    float radius = (float)ctx->theme.radiusMd;
    Clay_ElementId headerRowId = ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsTableHeader"), 0);
    ClayWidgets_SetEdge(ctx, headerRowId, CLAY_WIDGETS_EDGE_RAISED_THIN);
    CLAY(headerRowId, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
            .childGap = 0,
            .layoutDirection = CLAY_LEFT_TO_RIGHT,
        },
        .backgroundColor = ctx->theme.surfaceColor,
        // The header sits on the container's top corners, and Clay clips to
        // rectangles - without the matching radius its fill paints a square
        // block outside the container's arc.
        .cornerRadius = { .topLeft = radius, .topRight = radius, .bottomLeft = 0, .bottomRight = 0 },
        .border = ClayWidgets__EdgeBorder(ctx, ctx->theme.borderColor, CLAY__INIT(Clay_BorderWidth) { 0, 0, 0, 1, 0 }),
    }) {
        // Column titles are muted and a size down from the body.
        Clay_TextElementConfig title = ClayWidgets__BodyText(ctx, ctx->theme.textMutedColor);
        title.fontSize = ctx->theme.fontSizeSmall;
        for (int32_t i = 0; i < columnCount; ++i) {
            ClayWidgets__TableCell(ctx, columns[i].width, columns[i].title, title);
        }
    }
    return true;
}

bool ClayWidgets_TableRow(ClayWidgets_Context *ctx, Clay_ElementId rowId, const Clay_String *cells, int32_t cellCount, int32_t rowIndex, bool selected) {
    if (!ctx || !cells || cellCount <= 0 || ctx->tableDepth <= 0) {
        return false;
    }
    int32_t depth = ctx->tableDepth - 1;
    ctx->tables[depth].lastRowId = rowId.id;

    ClayWidgets__Interaction interaction = ClayWidgets__InteractRow(ctx, rowId);
    ClayWidgets__RowColors colors = ClayWidgets__RowColorsFor(ctx, selected, interaction.over);
    if (!selected && !interaction.over && (rowIndex & 1) != 0 && !ClayWidgets__IsBeveled(ctx)) {
        colors.background = ctx->theme.surfaceColor; // zebra stripe; a classic list view is plain white
    }

    int32_t count = ClayWidgets__MinI32(cellCount, ctx->tables[depth].columnCount);
    CLAY(rowId, {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
            .childGap = 0,
            .layoutDirection = CLAY_LEFT_TO_RIGHT,
        },
        .backgroundColor = colors.background,
        .transition = ClayWidgets__ColorTransition(ctx),
    }) {
        for (int32_t i = 0; i < count; ++i) {
            ClayWidgets__TableCell(ctx, ctx->tables[depth].columnWidths[i], cells[i], ClayWidgets__BodyText(ctx, colors.text));
        }
    }

    return interaction.clicked;
}

void ClayWidgets_EndTable(ClayWidgets_Context *ctx) {
    if (!ctx || ctx->tableDepth <= 0) {
        return;
    }
    int32_t depth = --ctx->tableDepth;
    // The final row closes the container's bottom corners. Which row that is
    // only becomes known here, once the caller has stopped adding them, so the
    // radius is stamped onto its fill after layout instead of at declaration.
    if (ctx->tables[depth].lastRowId && ctx->theme.radiusMd > 0) {
        float radius = (float)ctx->theme.radiusMd;
        Clay_ElementId lastRow = CLAY__INIT(Clay_ElementId) CLAY__DEFAULT_STRUCT;
        lastRow.id = ctx->tables[depth].lastRowId;
        ClayWidgets_SetCornerRadius(ctx, lastRow,
            CLAY__INIT(Clay_CornerRadius) { 0.0f, 0.0f, radius, radius });
    }
    ClayWidgets__EndElement(); // table container
}

#endif

#endif
