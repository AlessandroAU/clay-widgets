// Tests for the behavior every widget gets from the shared core helpers: the
// disabled scope, press-captured clicks, the single open popup, index
// navigation, argument-free End calls and eased scalars in the state pool.

static Clay_Vector2 CenterOf(Clay_ElementId id) {
    Clay_BoundingBox box = Clay_GetElementData(id).boundingBox;
    return CLAY__INIT(Clay_Vector2) { box.x + box.width * 0.5f, box.y + box.height * 0.5f };
}

template <typename Body>
static void ClickOn(Clay_ElementId id, Body &&body) {
    Clay_Vector2 at = CenterOf(id);
    Frame(PressAt(at.x, at.y), body);
    Frame(ReleaseAt(at.x, at.y), body);
}

static void TestDisabledScope(void) {
    Clay_ElementId button = CLAY_ID("ScopeButton"), radio = CLAY_ID("ScopeRadio");
    bool outer = false, inner = false, clicked = false;
    int32_t choice = 0;
    Clay_Color liveText = ui.theme.textColor;
    Clay_Color textInside = {};
    auto body = [&] {
        ClayWidgets_BeginDisabled(&ui, outer);
        ClayWidgets_BeginDisabled(&ui, inner);
        textInside = ui.theme.textColor;
        if (ClayWidgets_Button(&ui, button, CLAY_STRING("Go"), {})) clicked = true;
        ClayWidgets_Radio(&ui, radio, CLAY_STRING("Pick"), 1, &choice);
        ClayWidgets_EndDisabled(&ui);
        ClayWidgets_EndDisabled(&ui);
    };

    // Enabled scopes leave no trace and the widgets work.
    Frame(MakeInput(), body);
    CHECK(ui.disabledDepth == 0 && SameColor(textInside, liveText));
    ClickOn(button, body); CHECK(clicked);
    ClickOn(radio, body); CHECK(choice == 1);

    // A scope inside a disabled one stays disabled whatever it passes, and the
    // outermost End restores the live input and theme.
    outer = true; inner = false; clicked = false; choice = 0;
    Frame(MakeInput(), body);
    CHECK(ui.disabledDepth == 0 && SameColor(ui.theme.textColor, liveText));
    CHECK(SameColor(textInside, ui.theme.textMutedColor));
    ClickOn(button, body); CHECK(!clicked);
    ClickOn(radio, body); CHECK(choice == 0);
    CHECK(ui.focusedId == 0);

    // Hovering a disabled control neither lights it up nor sets a cursor.
    Clay_Vector2 at = CenterOf(radio);
    ClayWidgets_Input hover = MakeInput(); hover.mouseX = at.x; hover.mouseY = at.y;
    Frame(hover, body);
    CHECK(ClayWidgets_GetCursor(&ui) == CLAY_WIDGETS_CURSOR_DEFAULT);

    // A widget's own `disabled` option is the same scope, opened and closed
    // around that one widget.
    ClayWidgets_ButtonOptions off = {}; off.disabled = true;
    bool offClicked = false, afterClicked = false;
    Clay_ElementId offId = CLAY_ID("ScopeOff"), afterId = CLAY_ID("ScopeAfter");
    auto optionBody = [&] {
        if (ClayWidgets_Button(&ui, offId, CLAY_STRING("Off"), off)) offClicked = true;
        if (ClayWidgets_Button(&ui, afterId, CLAY_STRING("After"), {})) afterClicked = true;
    };
    Frame(MakeInput(), optionBody);
    CHECK(ui.disabledDepth == 0 && SameColor(ui.theme.textColor, liveText));
    ClickOn(offId, optionBody); CHECK(!offClicked);
    ClickOn(afterId, optionBody); CHECK(afterClicked);
}

// Radios, tabs and collapsible headers click the way buttons do: on a release
// over the element the press started on.
static void TestPressCapturedClicks(void) {
    Clay_ElementId radio = CLAY_ID("CaptureRadio"), tab = CLAY_ID("CaptureTab"), header = CLAY_ID("CaptureHeader");
    Clay_ElementId elsewhere = CLAY_ID("CaptureElsewhere");
    int32_t choice = 0, page = 0;
    bool open = false;
    auto body = [&] {
        ClayWidgets_Radio(&ui, radio, CLAY_STRING("One"), 1, &choice);
        ClayWidgets_Tab(&ui, tab, CLAY_STRING("Page"), 1, &page, {});
        if (ClayWidgets_BeginCollapsible(&ui, header, CLAY_STRING("More"), &open)) ClayWidgets_EndCollapsible(&ui);
        CLAY(elsewhere, { .layout = { .sizing = { .width = CLAY_SIZING_FIXED(200), .height = CLAY_SIZING_FIXED(40) } } }) {}
    };
    Frame(MakeInput(), body);

    // Press somewhere else, release over each control: nothing happens.
    Clay_Vector2 away = CenterOf(elsewhere);
    for (Clay_ElementId target : { radio, tab, header }) {
        Clay_Vector2 at = CenterOf(target);
        Frame(PressAt(away.x, away.y), body);
        Frame(ReleaseAt(at.x, at.y), body);
    }
    CHECK(choice == 0 && page == 0 && !open);

    ClickOn(radio, body); CHECK(choice == 1);
    ClickOn(tab, body); CHECK(page == 1);
    ClickOn(header, body); CHECK(open);

    // A press takes keyboard focus and holds the pointer until release.
    Clay_Vector2 at = CenterOf(radio);
    Frame(PressAt(at.x, at.y), body);
    CHECK(ui.focusedId == radio.id && ui.activeId == radio.id);
    Frame(ReleaseAt(at.x, at.y), body);
}

// A combo dropdown, a menu and a context menu share one "open popup" slot.
static void TestSinglePopup(void) {
    Clay_ElementId combo = CLAY_ID("PopupCombo"), menu = CLAY_ID("PopupMenu"), context = CLAY_ID("PopupContext");
    Clay_ElementId item = CLAY_ID("PopupItem"), contextItem = CLAY_ID("PopupContextItem"), before = CLAY_ID("PopupBefore");
    Clay_String items[] = { CLAY_STRING("One"), CLAY_STRING("Two") };
    int32_t selected = 0;
    bool showCombo = true, contextOpen = false, picked = false;
    auto body = [&] {
        ClayWidgets_Button(&ui, before, CLAY_STRING("Before"), {});
        if (ClayWidgets_BeginMenu(&ui, menu, CLAY_STRING("File"))) {
            ClayWidgets_MenuItem(&ui, item, CLAY_STRING("New"));
            ClayWidgets_EndMenu(&ui);
        }
        if (showCombo) ClayWidgets_Combo(&ui, combo, CLAY_STRING(""), items, 2, &selected);
        contextOpen = ClayWidgets_BeginContextMenu(&ui, context);
        if (contextOpen) {
            if (ClayWidgets_MenuItem(&ui, contextItem, CLAY_STRING("Copy"))) picked = true;
            ClayWidgets_EndContextMenu(&ui);
        }
    };
    Frame(MakeInput(), body);

    // Opening the combo, then the menu, leaves only the menu open.
    Clay_ElementId trigger = ClayWidgets__ChildId(combo, CLAY_STRING("ClayWidgetsComboTrigger"), 0);
    ClickOn(trigger, body);
    CHECK(ui.openPopupId == combo.id);
    ui.focusedId = menu.id;
    ClayWidgets_Input enter = MakeInput(); enter.keyEnter = true;
    Frame(enter, body);
    CHECK(ui.openPopupId == menu.id);
    Frame(MakeInput(), body);
    CHECK(ui.openPopupId == menu.id && ui.overlayDepth == 0);

    // A context menu replaces it, and remembers where focus was.
    ui.focusedId = before.id;
    ClayWidgets_OpenContextMenu(&ui, context, 300, 300);
    Frame(MakeInput(), body);
    CHECK(ui.openPopupId == context.id && contextOpen);

    // Escape closes the popup and hands focus back.
    ClayWidgets_Input escape = MakeInput(); escape.keyEscape = true;
    Frame(escape, body);
    CHECK(ui.openPopupId == 0 && !contextOpen && ui.focusedId == before.id);

    // Choosing an item closes it too.
    ClayWidgets_OpenContextMenu(&ui, context, 300, 300);
    Frame(MakeInput(), body);
    Frame(MakeInput(), body);
    ClickOn(contextItem, body);
    CHECK(picked && ui.openPopupId == 0);

    // A press outside closes without moving focus back.
    ClickOn(trigger, body);
    CHECK(ui.openPopupId == combo.id);
    Frame(PressAt(kLayoutWidth - 4, kLayoutHeight - 4), body);
    CHECK(ui.openPopupId == 0);
    Frame(ReleaseAt(kLayoutWidth - 4, kLayoutHeight - 4), body);

    // A popup whose owner stops being declared is closed by EndFrame.
    ClickOn(trigger, body);
    CHECK(ui.openPopupId == combo.id);
    showCombo = false;
    Frame(MakeInput(), body);
    CHECK(ui.openPopupId == 0);
}

// One navigation helper serves every list-like widget.
static void TestIndexNavigation(void) {
    Clay_ElementId list = CLAY_ID("NavList"), segmented = CLAY_ID("NavSegmented");
    Clay_String items[] = { CLAY_STRING("Apple"), CLAY_STRING("Avocado"), CLAY_STRING("Banana"), CLAY_STRING("Blueberry") };
    int32_t picked = -1, segment = 1;
    auto body = [&] {
        ClayWidgets_ListBox(&ui, list, items, 4, &picked);
        ClayWidgets_Segmented(&ui, segmented, items, 4, &segment);
    };
    auto key = [&](bool ClayWidgets_Input::*field) {
        ClayWidgets_Input input = MakeInput();
        input.*field = true;
        Frame(input, body);
    };
    auto type = [&](const char *text) {
        ClayWidgets_Input input = MakeInput();
        input.textUtf8 = text;
        input.textUtf8Length = (int32_t)strlen(text);
        Frame(input, body);
    };
    Frame(MakeInput(), body);

    ui.focusedId = list.id;
    key(&ClayWidgets_Input::keyDown); CHECK(picked == 0);   // nothing selected: first step lands on item 0
    key(&ClayWidgets_Input::keyEnd); CHECK(picked == 3);
    key(&ClayWidgets_Input::keyDown); CHECK(picked == 3);   // a list clamps at its ends
    key(&ClayWidgets_Input::keyHome); CHECK(picked == 0);
    key(&ClayWidgets_Input::keyUp); CHECK(picked == 0);
    type("b"); CHECK(picked == 2);                          // type-ahead searches from the current item
    ui.typeAheadLength = 0;
    type("bl"); CHECK(picked == 3);
    CHECK(segment == 1);                                    // the unfocused widget ignored all of it

    ui.focusedId = segmented.id;
    key(&ClayWidgets_Input::keyRight); CHECK(segment == 2);
    key(&ClayWidgets_Input::keyEnd); CHECK(segment == 3);
    key(&ClayWidgets_Input::keyRight); CHECK(segment == 3);
    key(&ClayWidgets_Input::keyHome); CHECK(segment == 0);
    key(&ClayWidgets_Input::keyLeft); CHECK(segment == 0);
    key(&ClayWidgets_Input::keyDown); CHECK(segment == 0);  // a horizontal control ignores Up/Down
    CHECK(picked == 3);

    // Wrapping navigation, as an open combo or menu uses it.
    int32_t index = 3;
    ClayWidgets_Input down = MakeInput(); down.keyDown = true;
    ClayWidgets_BeginFrame(&ui, down, CLAY__INIT(Clay_Dimensions) {kLayoutWidth, kLayoutHeight}, false);
    CHECK(ClayWidgets__NavigateIndex(&ui, 77, 4, &index, CLAY_WIDGETS__NAV_WRAP, nullptr, nullptr) && index == 0);
    CHECK(!ClayWidgets__NavigateIndex(&ui, 77, 0, &index, CLAY_WIDGETS__NAV_WRAP, nullptr, nullptr));
    ClayWidgets_EndFrame(&ui);
}

// End calls take only the context; the library tracks what is open.
static void TestArgumentFreeEnds(void) {
    Clay_ElementId panel = CLAY_ID("EndsPanel"), inner = CLAY_ID("EndsInner"), card = CLAY_ID("EndsCard");
    Clay_ElementId table = CLAY_ID("EndsTable"), nested = CLAY_ID("EndsNestedTable"), split = CLAY_ID("EndsSplit");
    Clay_ElementId header = CLAY_ID("EndsHeader"), modal = CLAY_ID("EndsModal"), after = CLAY_ID("EndsAfter");
    ClayWidgets_TableColumn columns[] = { { CLAY_STRING("A"), CLAY_SIZING_GROW(0) }, { CLAY_STRING("B"), CLAY_SIZING_FIXED(60) } };
    ClayWidgets_TableColumn narrow[] = { { CLAY_STRING("N"), CLAY_SIZING_FIXED(40) } };
    Clay_String cells[] = { CLAY_STRING("x"), CLAY_STRING("y") };
    bool open = true, modalOpen = true;
    float ratio = 0.5f;
    int32_t outerColumnsAfterNested = 0;
    ClayWidgets_ScrollPanelOptions scroll = {};
    scroll.width = CLAY_SIZING_GROW(0); scroll.height = CLAY_SIZING_FIXED(120);
    ClayWidgets_SplitOptions splitOptions = {};
    splitOptions.sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(60) };
    auto body = [&] {
        ClayWidgets_BeginScrollPanel(&ui, panel, scroll);
        ClayWidgets_BeginScrollPanel(&ui, inner, scroll);
        for (int i = 0; i < 12; ++i) ClayWidgets_Label(&ui, CLAY_STRING("Tall content"));
        ClayWidgets_EndScrollPanel(&ui);
        ClayWidgets_BeginCard(&ui, card, CLAY_STRING("Card"), {});
        if (ClayWidgets_BeginCollapsible(&ui, header, CLAY_STRING("More"), &open)) {
            if (ClayWidgets_BeginTable(&ui, table, columns, 2)) {
                ClayWidgets_TableRow(&ui, CLAY_ID("EndsRow0"), cells, 2, 0, false);
                if (ClayWidgets_BeginTable(&ui, nested, narrow, 1)) {
                    ClayWidgets_TableRow(&ui, CLAY_ID("EndsNestedRow"), cells, 1, 0, false);
                    ClayWidgets_EndTable(&ui);
                }
                outerColumnsAfterNested = ui.tables[ui.tableDepth - 1].columnCount;
                ClayWidgets_TableRow(&ui, CLAY_ID("EndsRow1"), cells, 2, 1, false);
                ClayWidgets_EndTable(&ui);
            }
            ClayWidgets_EndCollapsible(&ui);
        }
        if (ClayWidgets_BeginSplit(&ui, split, &ratio, splitOptions)) {
            ClayWidgets_Label(&ui, CLAY_STRING("Left"));
            ClayWidgets_NextSplit(&ui);
            ClayWidgets_Label(&ui, CLAY_STRING("Right"));
            ClayWidgets_EndSplit(&ui);
        }
        ClayWidgets_EndCard(&ui);
        ClayWidgets_EndScrollPanel(&ui);
        if (ClayWidgets_BeginModal(&ui, modal, CLAY_STRING("Dialog"), &modalOpen, {})) {
            ClayWidgets_Label(&ui, CLAY_STRING("Body"));
            ClayWidgets_EndModal(&ui);
        }
        CLAY(after, { .layout = { .sizing = { .width = CLAY_SIZING_FIXED(50), .height = CLAY_SIZING_FIXED(10) } } }) {}
    };
    Frame(MakeInput(), body);
    Frame(MakeInput(), body);

    // Everything closed in order: the stacks are empty and the element declared
    // afterwards is a direct child of the test root, below the outer panel.
    CHECK(ui.scrollPanelDepth == 0 && ui.tableDepth == 0 && ui.splitDepth == 0 && ui.overlayDepth == 0);
    CHECK(g_errors.empty());
    CHECK(outerColumnsAfterNested == 2);
    Clay_ElementData afterBox = Clay_GetElementData(after);
    Clay_ElementData panelBox = Clay_GetElementData(panel);
    CHECK(afterBox.found && afterBox.boundingBox.x == 0.0f);
    CHECK(afterBox.boundingBox.y >= panelBox.boundingBox.y + panelBox.boundingBox.height);

    // Each scroll panel got its own scroll bar, the inner one included.
    Clay_ElementId innerContent = ClayWidgets__ChildId(inner, CLAY_STRING("ClayWidgetsScrollPanelContent"), 0);
    Clay_ElementId innerTrack = ClayWidgets__ChildId(innerContent, CLAY_STRING("ClayWidgetsScrollBarTrack"), 0);
    CHECK(Clay_GetElementData(innerTrack).found);
    Clay_ElementId divider = ClayWidgets__ChildId(split, CLAY_STRING("SplitDivider"), 0);
    CHECK(Clay_GetElementData(divider).found);

    // Unbalanced Ends are ignored rather than closing someone else's element.
    Frame(MakeInput(), [&] {
        ClayWidgets_EndTable(&ui);
        ClayWidgets_NextSplit(&ui);
        ClayWidgets_EndSplit(&ui);
        ClayWidgets_EndModal(&ui);
        ClayWidgets_EndDisabled(&ui);
        CLAY(after, { .layout = { .sizing = { .width = CLAY_SIZING_FIXED(50), .height = CLAY_SIZING_FIXED(10) } } }) {}
    });
    CHECK(Clay_GetElementData(after).found && Clay_GetElementData(after).boundingBox.y == 0.0f);
}

// Eased scalars live in the widget state pool, apart from the widget's own state.
static void TestEasedScalarsInStatePool(void) {
    const uint32_t id = 4242;
    auto frame = [&](float target) {
        float value = 0.0f;
        Frame(MakeInput(), [&] { value = ClayWidgets__AnimTo(&ui, id, target, 18.0f); });
        return value;
    };
    ui.animationsEnabled = false;
    CHECK(frame(1.0f) == 1.0f);                 // animations off: the target, immediately

    ui.animationsEnabled = true;
    CHECK(frame(0.0f) == 0.0f);                 // first request starts settled
    float moving = frame(1.0f);
    CHECK(moving > 0.0f && moving < 1.0f);      // then eases
    float later = frame(1.0f);
    CHECK(later > moving && later <= 1.0f);

    // The widget's own state under the same id is a different slot.
    Frame(MakeInput(), [&] {
        float *own = (float *)ClayWidgets_GetState(&ui, id, (int32_t)sizeof(float));
        CHECK(own && *own == 0.0f);
        ClayWidgets__AnimTo(&ui, id, 1.0f, 18.0f);
    });

    // Absent for a frame, it restarts settled instead of sweeping from a stale value.
    Frame(MakeInput(), [] {});
    Frame(MakeInput(), [] {});
    CHECK(frame(0.0f) == 0.0f);

    // A full pool skips animating without raising the error handler. The
    // scalar eased on the previous frame still holds one slot, so one fewer
    // request than the pool size fills it.
    g_errors.clear();
    Frame(MakeInput(), [&] {
        for (uint32_t i = 1; i < CLAY_WIDGETS_MAX_STATE_SLOTS; ++i) CHECK(ClayWidgets_GetState(&ui, 900000 + i, 4) != nullptr);
        CHECK(ClayWidgets__AnimTo(&ui, 5555, 0.25f, 18.0f) == 0.25f);
    });
    CHECK(g_errors.empty());
    ui.animationsEnabled = false;
}
