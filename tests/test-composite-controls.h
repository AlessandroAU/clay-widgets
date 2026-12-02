static void TestCustomTableCells() {
    struct Tasks {
        bool done[64] = {};
        Clay_ElementId checkboxes[64] = {};
        int draws = 0;
    } tasks;
    int32_t order[64];
    bool selection[64] = {};
    selection[2] = true;
    for (int i = 0; i < 64; ++i) order[i] = i;
    auto table = CLAY_ID("TaskGrid");
    ClayWidgets_TableState state = {};
    ClayWidgets_TableOptions options = {96, 32, 40, false};
    ClayWidgets_TableColumn columns[] = {{CLAY_STRING("Name"), CLAY_SIZING_FIXED(140)},
        {CLAY_STRING("Done"), CLAY_SIZING_FIXED(100)}};
    ClayWidgets_DrawTableCellFunction cells[] = {nullptr,
        [](ClayWidgets_Context *ctx, Clay_ElementId id, int32_t record, int32_t col, void *data) {
            CHECK(col == 1);
            auto &t = *static_cast<Tasks *>(data);
            ++t.draws;
            t.checkboxes[record] = id;
            ClayWidgets_Checkbox(ctx, id, CLAY_STRING("Done"), &t.done[record]);
        }};
    auto draw = [&] {
        tasks.draws = 0;
        ClayWidgets_DataTableEx(&ui, table, columns, 2, 64,
            [](int32_t, int32_t, void *) { return CLAY_STRING("Task"); },
            [](int32_t a, int32_t b, int32_t, void *) { return b - a; },
            &tasks, order, selection, &state, options, cells);
    };
    Frame(MakeInput(), draw);
    ClayWidgets_RequestFocus(&ui, ClayWidgets__ChildId(table, CLAY_STRING("TableHeader"), 0));
    auto enter = MakeInput(); enter.keyEnter = true;
    Frame(enter, draw);
    CHECK(order[0] == 63 && tasks.draws > 0 && tasks.draws < 10);
    auto id = tasks.checkboxes[63];
    auto box = Clay_GetElementData(id).boundingBox;
    CHECK(box.width > 0 && box.height > 0);
    auto click = [&] {
        Frame(PressAt(box.x + 4, box.y + 4), draw);
        Frame(ReleaseAt(box.x + 4, box.y + 4), draw);
    };
    click();
    CHECK(tasks.done[63] && !tasks.done[0] && selection[2] && !selection[63] && !state.selectionChanged);
    auto body = ClayWidgets__ChildId(table, CLAY_STRING("TableBody"), 0);
    auto scroll = Clay_GetScrollContainerData(body);
    CHECK(scroll.found);
    scroll.scrollPosition->y = -960;
    tasks.checkboxes[63] = {};
    Frame(MakeInput(), draw);
    CHECK(!tasks.checkboxes[63].id && tasks.draws < 10);
    scroll.scrollPosition->y = 0;
    Frame(MakeInput(), draw);
    CHECK(tasks.checkboxes[63].id == id.id && tasks.done[63]);
    options.disabled = true;
    click();
    CHECK(tasks.done[63] && selection[2] && !selection[63]);
    options.disabled = false;
    auto row = ClayWidgets__ChildId(table, CLAY_STRING("DataRow"), 63);
    box = Clay_GetElementData(ClayWidgets__ChildId(row, CLAY_STRING("DataCell"), 0)).boundingBox;
    click();
    CHECK(selection[63] && !selection[2]);
}

static void TestKeyboardTreeView() {
    bool open = false;
    ClayWidgets_TreeItem children[] = {{CLAY_ID("TreeTestFile"), CLAY_STRING("main.cpp")}};
    ClayWidgets_TreeItem roots[] = {
        {CLAY_ID("TreeTestFolder"), CLAY_STRING("src"), children, 1, &open},
        {CLAY_ID("TreeTestOther"), CLAY_STRING("README")}};
    auto tree = CLAY_ID("TreeTest"), after = CLAY_ID("AfterTree");
    uint32_t current = 0;
    bool disabled = false;
    const ClayWidgets_TreeItem *activated = nullptr;
    std::vector<ClayWidgets_SemanticNode> nodes;
    ClayWidgets_SetSemanticFunction(&ui, [](const ClayWidgets_SemanticNode *n, void *data) {
        static_cast<std::vector<ClayWidgets_SemanticNode> *>(data)->push_back(*n);
    }, &nodes);
    auto draw = [&] {
        nodes.clear();
        if (disabled) ClayWidgets_BeginDisabled(&ui);
        activated = ClayWidgets_TreeView(&ui, tree, CLAY_STRING("Files"), roots, 2, &current);
        if (disabled) ClayWidgets_EndDisabled(&ui);
        ClayWidgets_Button(&ui, after, CLAY_STRING("Next"));
    };
    auto key = [&](bool ClayWidgets_Input::*field) {
        auto input = MakeInput(); input.*field = true; Frame(input, draw);
    };
    Frame(MakeInput(), draw);
    key(&ClayWidgets_Input::keyTab);
    CHECK(ui.focusCount == 2 && ui.focusedId == tree.id && current == roots[0].id.id);
    key(&ClayWidgets_Input::keyRight);
    CHECK(open && current == roots[0].id.id);
    key(&ClayWidgets_Input::keyRight);
    CHECK(current == children[0].id.id);
    bool sawFocusedChild = false, sawBranch = false;
    for (const auto &n : nodes) {
        if (n.id.id == roots[0].id.id) sawBranch = n.expandable && n.expanded && n.parentId == tree.id;
        if (n.id.id == current) sawFocusedChild = n.role == CLAY_WIDGETS_ROLE_TREE_ITEM && n.focused
            && !n.expandable && n.parentId == roots[0].id.id;
    }
    CHECK(sawFocusedChild && sawBranch);
    key(&ClayWidgets_Input::keyEnter); CHECK(activated == children);
    key(&ClayWidgets_Input::keyDown); CHECK(current == roots[1].id.id);
    key(&ClayWidgets_Input::keyUp); CHECK(current == children[0].id.id);
    key(&ClayWidgets_Input::keyLeft); CHECK(current == roots[0].id.id && open);
    key(&ClayWidgets_Input::keyLeft); CHECK(!open);
    key(&ClayWidgets_Input::keyDown); CHECK(current == roots[1].id.id);
    key(&ClayWidgets_Input::keyHome); CHECK(current == roots[0].id.id);
    key(&ClayWidgets_Input::keyEnd); CHECK(current == roots[1].id.id);
    key(&ClayWidgets_Input::keyTab); CHECK(ui.focusedId == after.id);
    auto box = Clay_GetElementData(roots[0].id).boundingBox;
    Frame(PressAt(box.x + 5, box.y + 5), draw);
    Frame(ReleaseAt(box.x + 5, box.y + 5), draw);
    CHECK(open && current == roots[0].id.id && ui.focusedId == tree.id);
    ClayWidgets_RequestFocus(&ui, children[0].id);
    key(&ClayWidgets_Input::keyLeft);
    CHECK(current == roots[0].id.id && open);
    disabled = true;
    key(&ClayWidgets_Input::keyLeft);
    CHECK(open && ui.focusedId != tree.id && ui.focusCount == 1);
    ClayWidgets_SetSemanticFunction(&ui, nullptr, nullptr);
}

static void TestSharedActions() {
    int calls = 0;
    ClayWidgets_Action action = {CLAY_STRING("Delete task"), {127, CLAY_STRING("Delete")}, false,
        [](void *data) { ++*static_cast<int *>(data); }, &calls};
    char title[32] = "Task";
    auto editor = CLAY_ID("ActionEditor"), button = CLAY_ID("ActionButton"), menu = CLAY_ID("ActionMenu");
    bool modalOpen = false, showMenu = true;
    auto draw = [&] {
        ClayWidgets_TextInput(&ui, editor, CLAY_STRING("Task title"), title, sizeof(title), {});
        ClayWidgets_ActionButton(&ui, button, &action, {});
        if (showMenu && ClayWidgets_BeginMenu(&ui, menu, CLAY_STRING("File"))) {
            ClayWidgets_ActionMenuItem(&ui, CLAY_ID("ActionItem"), &action);
            ClayWidgets_EndMenu(&ui, menu);
        }
        auto modal = CLAY_ID("ActionModal");
        if (ClayWidgets_BeginModal(&ui, modal, CLAY_STRING("Confirm"), &modalOpen)) ClayWidgets_EndModal(&ui, modal);
        ClayWidgets_ActionShortcut(&ui, &action);
        CHECK(!ClayWidgets_ActionShortcut(&ui, &action)); // first match consumes the press
    };
    Frame(MakeInput(), draw);
    ClayWidgets_RequestFocus(&ui, editor);
    auto home = MakeInput(); home.keyHome = true; Frame(home, draw);
    auto del = MakeInput(); del.keyDelete = true; del.shortcutKey = 127;
    Frame(del, draw);
    CHECK(!strcmp(title, "ask") && calls == 0);
    ClayWidgets_RequestFocus(&ui, button);
    Frame(MakeInput(), draw);
    Frame(del, draw); CHECK(calls == 1);
    auto shifted = del; shifted.shiftDown = true; Frame(shifted, draw); CHECK(calls == 1);
    auto enter = MakeInput(); enter.keyEnter = true;
    Frame(enter, draw); CHECK(calls == 2);
    action.disabled = true;
    Frame(del, draw); Frame(enter, draw); CHECK(calls == 2);
    action.disabled = false;
    ClayWidgets_RequestFocus(&ui, menu);
    Frame(enter, draw);
    CHECK(ui.openMenuId == menu.id);
    Frame(del, draw); CHECK(calls == 2);
    Frame(enter, draw); CHECK(calls == 3 && !ui.openMenuId);
    action.disabled = true;
    ClayWidgets_RequestFocus(&ui, menu);
    Frame(enter, draw);
    auto itemBox = Clay_GetElementData(CLAY_ID("ActionItem")).boundingBox;
    Frame(PressAt(itemBox.x + 4, itemBox.y + 4), draw);
    Frame(ReleaseAt(itemBox.x + 4, itemBox.y + 4), draw);
    CHECK(calls == 3 && ui.openMenuId == menu.id);
    auto escape = MakeInput(); escape.keyEscape = true;
    Frame(escape, draw);
    action.disabled = false;
    modalOpen = true; Frame(del, draw); CHECK(calls == 3);
    Frame(escape, draw);
    ClayWidgets_RequestFocus(&ui, menu);
    Frame(enter, draw); CHECK(ui.openMenuId == menu.id);
    showMenu = false;
    Frame(del, draw); CHECK(calls == 4);
    action.shortcut.shift = true;
    Frame(del, draw); CHECK(calls == 4);
    Frame(shifted, draw); CHECK(calls == 5);
}
