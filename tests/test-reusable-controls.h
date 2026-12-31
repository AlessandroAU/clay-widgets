// Controls used by hosts with their own keyboard shortcuts and canvas tools.
static void TestCustomInteraction() {
    const auto id = CLAY_ID("CustomButton");
    ClayWidgets_Interaction hit{};
    bool disabled = false;
    auto draw = [&] {
        ClayWidgets_BeginDisabled(&ui, disabled);
        hit = ClayWidgets_InteractButton(&ui, id);
        CLAY(id, { .layout = { .sizing = {CLAY_SIZING_FIXED(100), CLAY_SIZING_FIXED(36)} } }) {}
        ClayWidgets_EndDisabled(&ui);
    };
    Frame(MakeInput(), draw);
    Frame(PressAt(10, 10), draw);
    CHECK(hit.active && hit.focused && !hit.clicked && ClayWidgets_IsDragging(&ui, id));
    Frame(ReleaseAt(10, 10), draw);
    CHECK(hit.clicked && !ClayWidgets_IsDragging(&ui, id));
    auto key = MakeInput(); key.keyEnter = true;
    Frame(key, draw); CHECK(hit.clicked);
    disabled = true;
    Frame(key, draw); CHECK(!hit.focused && !hit.clicked);

    char text[8] = "";
    auto editor = [&] { ClayWidgets_TextInput(&ui, id, CLAY_STRING(""), text, sizeof text, {}); };
    ClayWidgets_RequestFocus(&ui, id);
    Frame(MakeInput(), editor); CHECK(ClayWidgets_IsEditing(&ui));
    Frame(MakeInput(), [] {});
    CHECK(!ClayWidgets_IsEditing(&ui) && ui.focusedId == 0 && !ui.shortcutsBlocked);
    Frame(MakeInput(), editor); CHECK(!ClayWidgets_IsEditing(&ui));
    key = MakeInput(); key.shortcutKey = 5;
    Frame(key, [&] {
        CHECK(!ClayWidgets_TakeShortcut(&ui, {5, {}, true}));
        CHECK(ClayWidgets_TakeShortcut(&ui, {5}));
        CHECK(!ClayWidgets_TakeShortcut(&ui, {5}));
    });
}

static void TestModalEditorFocus() {
    const auto outer = CLAY_ID("EditorOpener"), inner = CLAY_ID("DialogEditor");
    bool open = false;
    char before[16] = "", inside[16] = "";
    auto body = [&] {
        ClayWidgets_TextInput(&ui, outer, CLAY_STRING(""), before, sizeof(before), {});
        if (ClayWidgets_BeginModal(&ui, CLAY_ID("EditorDialog"), CLAY_STRING("Edit"), &open, {})) {
            ClayWidgets_TextInput(&ui, inner, CLAY_STRING(""), inside, sizeof(inside), {});
            ClayWidgets_EndModal(&ui);
        }
    };

    ClayWidgets_RequestFocus(&ui, outer);
    Frame(MakeInput(), body);
    CHECK(ClayWidgets_IsEditing(&ui) && ui.focusedId == outer.id);
    open = true;
    Frame(MakeInput(), body);
    ClayWidgets_RequestFocus(&ui, inner);
    Frame(MakeInput(), body);
    CHECK(ClayWidgets_IsEditing(&ui) && ui.focusedId == inner.id);

    // The inner editor disappears in the same frame as the modal. Retiring
    // its caret must leave the opener available for the next key press.
    open = false;
    Frame(MakeInput(), body);
    CHECK(ui.focusedId == outer.id);
    auto type = MakeInput();
    type.textUtf8 = "ok";
    type.textUtf8Length = 2;
    Frame(type, body);
    CHECK(ClayWidgets_IsEditing(&ui) && !strcmp(before, "ok") && inside[0] == 0);
    ClayWidgets_ClearFocus(&ui);
    Frame(MakeInput(), body);
    CHECK(!ClayWidgets_IsEditing(&ui) && !ui.shortcutsBlocked);
}

static void TestCheckboxStyle() {
    const auto original = ui.theme;
    bool on = true;
    auto id = CLAY_ID("GlyphCheckbox");
    auto commands = Frame(MakeInput(), [&] {
        ClayWidgets_ThemeScope outer(ui);
        ui.theme.checkGlyph = CLAY_STRING("V");
        ui.theme.checkboxSize = 17;
        ui.theme.checkFont = 7;
        {
            ClayWidgets_ThemeScope inner(ui);
            ui.theme.checkFontSize = 12;
            ClayWidgets_Checkbox(&ui, id, CLAY_STRING("Check"), &on);
        }
        CHECK(ui.theme.checkFont == 7 && ui.theme.checkFontSize == 0);
    });
    CHECK(ui.theme.checkboxSize == original.checkboxSize && ui.theme.checkGlyph.length == 0);
    CHECK(Clay_GetElementData(ClayWidgets__ChildId(id, CLAY_STRING("ClayWidgetsCheckboxBox"), 0)).boundingBox.width == 17);
    bool found = false;
    for (int i = 0; i < commands.length; ++i) {
        auto& c = commands.internalArray[i];
        if (c.commandType != CLAY_RENDER_COMMAND_TYPE_TEXT) continue;
        auto& text = c.renderData.text;
        if (text.fontId == 7 && text.fontSize == 12 && text.stringContents.length == 1 &&
            text.stringContents.chars[0] == 'V') found = true;
    }
    CHECK(found);
}

static void TestStandaloneDivider() {
    auto id = CLAY_ID("TrailingWidth");
    float width = 200;
    ClayWidgets_DividerOptions options{.minValue=100, .maxValue=400, .unitsPerPixel=-1, .keyStep=5,
                                        .resetOnRightClick=true, .resetValue=200};
    auto draw = [&] { ClayWidgets_Divider(&ui, id, &width, options); };
    Frame(MakeInput(), draw);
    Frame(PressAt(3, 30), draw);
    CHECK(width == 200 && ClayWidgets_HasNavigationFocus(&ui));
    auto drag = PressAt(45, 10); drag.pointerPressed = false;
    Frame(drag, draw); CHECK(width == 158);
    Frame(ReleaseAt(45, 10), draw);
    auto key = MakeInput(); key.keyRight = true;
    Frame(key, draw); CHECK(width == 153);
    key = MakeInput(); key.keyHome = true;
    Frame(key, draw); CHECK(width == 400);
    auto reset = MakeInput(); reset.pointerRightPressed = true; reset.mouseX = 3; reset.mouseY = 10;
    Frame(reset, draw); CHECK(width == 200);
    options.horizontal = true;
    options.unitsPerPixel = 0.01f; options.keyStep = .1f;
    options.minValue = 0; options.maxValue = 1; width = .4f;
    key = MakeInput(); key.keyDown = true;
    Frame(key, draw); CHECK(fabsf(width - .5f) < .001f);
    Frame(key, [&] { ClayWidgets_BeginDisabled(&ui, true); draw(); ClayWidgets_EndDisabled(&ui); });
    CHECK(fabsf(width - .5f) < .001f && !ClayWidgets_HasNavigationFocus(&ui));
}

static void TestDecimalEditing() {
    auto id = CLAY_ID("DecimalTrack");
    double value = 1;
    ClayWidgets_SliderInputOptions options = {
        .number = {.minValue=0, .maxValue=2, .step=.1, .decimals=1, .blurOnSubmit=true},
        .resetText=CLAY_STRING("R"), .resetValue=1,
        .fieldId=CLAY_ID("DecimalDraft"), .resetId=CLAY_ID("DecimalReset")};
    auto draw = [&] {
        ClayWidgets_SliderInput(&ui, id, &value, options);
        ClayWidgets_Tooltip(&ui, options.fieldId, CLAY_STRING("Exact value"), .5f);
    };
    auto type = [&](const char *draft) {
        ClayWidgets_RequestFocus(&ui, options.fieldId);
        auto input = MakeInput(); input.keySelectAll = true;
        Frame(input, draw);
        input = MakeInput(); input.textUtf8 = draft; input.textUtf8Length = (int32_t)strlen(draft);
        Frame(input, draw);
    };
    auto enter = MakeInput(); enter.keyEnter = true;
    Frame(MakeInput(), draw);
    type("1.15"); CHECK(value == 1);
    auto hover = MakeInput();
    auto field = Clay_GetElementData(options.fieldId).boundingBox;
    hover.mouseX = field.x + 5; hover.mouseY = field.y + 5;
    for (int i = 0; i < 35; ++i) Frame(hover, draw);
    Frame(enter, draw); CHECK(value == 1.2 && !ClayWidgets_IsEditing(&ui));
    for (auto invalid : {"nan", "inf", "12abc", "-", "1e999", "0x02"}) {
        type(invalid); Frame(enter, draw); CHECK(value == 1.2);
    }
    type("10"); Frame(enter, draw); CHECK(value == 2);
    type("0.5"); auto esc = MakeInput(); esc.keyEscape = true;
    Frame(esc, draw); CHECK(value == 2);
    type("0.4"); Frame(PressAt(-10,-10), draw); CHECK(value == 2);
    options.number.commitOnBlur = true;
    type("0.4"); Frame(PressAt(-10,-10), draw); CHECK(value == .4);
    auto box = Clay_GetElementData(id).boundingBox;
    float x = box.x + box.width * .575f, y = box.y + box.height/2;
    Frame(PressAt(x,y), draw); Frame(ReleaseAt(x,y), draw);
    CHECK(value == 1.2);
    Frame(PressAt(x,y), draw); CHECK(value == 1 && !ClayWidgets_IsDragging(&ui,id));
    Frame(ReleaseAt(x,y), draw);
    options.number.disabled = true;
    type("2"); Frame(enter, draw); CHECK(value == 1 && !ClayWidgets_IsEditing(&ui));
    options.number = {.minValue=-1, .maxValue=1, .step=.05, .decimals=2};
    type("-0.475"); Frame(enter, draw); CHECK(value == -.45);
    auto up = MakeInput(); up.keyUp = true;
    Frame(up, draw); CHECK(value == -.4);
}

static void TestVirtualRows() {
    std::vector<ClayWidgets_RowMeasure> cache(10000);
    auto id = CLAY_ID("MeasuredList");
    auto content = ClayWidgets__ScrollPanelContentId(id);
    ClayWidgets_VirtualRowsOptions options = {
        .panel = {CLAY_SIZING_FIXED(300),CLAY_SIZING_FIXED(200),10,8,6}, .rowHeight=30};
    struct Rows { int first, last, calls, height; } rows{0,0,0,20};
    auto render = [](ClayWidgets_Context *ctx, int32_t i, void *data) {
        auto &r = *(Rows *)data;
        if (r.calls++ == 0) r.first = i;
        r.last = i;
        ClayWidgets_Button(ctx, CLAY_IDI("Job", i), CLAY_STRING("Job"),
            {.sizing = {CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED((float)(r.height + (i%2)*20))}});
    };
    bool measured = true;
    auto draw = [&] {
        rows.calls = 0;
        ClayWidgets_VirtualRows(&ui,id,(int)cache.size(),measured ? cache.data() : nullptr,render,&rows,options);
        CHECK(rows.calls < 32);
    };
    for (int i=0; i<4; ++i) Frame(MakeInput(), draw);
    CHECK(rows.first == 0 && cache[0].height == 20 && cache[1].height == 40);
    auto scroll = Clay_GetScrollContainerData(content);
    CHECK(scroll.found && fabsf(scroll.contentDimensions.height - cache.back().bottom) < 1);
    *scroll.scrollPosition = {0, -scroll.contentDimensions.height + scroll.scrollContainerDimensions.height};
    for (int i=0; i<4; ++i) Frame(MakeInput(), draw);
    CHECK(rows.last == 9999 && rows.first > 9970 && cache[9999].height == 40);
    rows.height = 60;
    for (int i=0; i<3; ++i) Frame(MakeInput(), draw);
    CHECK(rows.last == 9999 && cache.back().height == 80);
    options.reveal = true; options.revealIndex = 5000;
    for (int i=0; i<3; ++i) Frame(MakeInput(), draw);
    CHECK(rows.first <= 5000 && rows.last >= 5000);
    options.reveal = false;
    // Explicit invalidation also expires measurements for off-screen rows.
    CHECK(cache.front().height == 20);
    options.invalidate = true;
    Frame(MakeInput(), draw);
    CHECK(cache.front().height == options.rowHeight);
    options.invalidate = false;
    cache.resize(2);
    for (int i=0; i<4; ++i) Frame(MakeInput(), draw);
    CHECK(rows.first == 0 && rows.last == 1 && cache[0].height == 60);
    measured = false; cache.resize(5000); rows.height = 10;
    options.reveal = true; options.revealIndex = 4999;
    for (int i=0; i<3; ++i) Frame(MakeInput(), draw);
    CHECK(rows.last == 4999 && rows.first > 4970);
    cache.clear(); Frame(MakeInput(), draw); CHECK(rows.calls == 0 && g_errors.empty());
    id = CLAY_ID("FirstFrameReveal");
    cache.resize(5000);
    Frame(MakeInput(), draw);
    options.reveal = false;
    // Replacing a panel can leave its new viewport at zero for a second frame.
    // The one-shot request must survive until Clay reports a usable height.
    for (int i=0; i<3; ++i) Frame(MakeInput(), draw);
    CHECK(rows.last == 4999 && rows.first > 4970);
}
