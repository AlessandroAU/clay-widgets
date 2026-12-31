// Headless unit tests for the clay-widgets library.
//
// Clay computes layout without a GPU - all it needs is a text-measurement
// callback - so these tests drive real frames (BeginFrame / widget calls /
// EndFrame) with synthetic ClayWidgets_Input and assert on widget state,
// context state and the returned render commands. No raylib, no window; they
// run in CI. Text is measured with a fake monospace font (8px per byte,
// 16px tall) so caret math is deterministic.
//
// Build & run:  make test

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define CLAY_IMPLEMENTATION
#include "clay.h"

// Overflow reports must be observable, not fatal: tests install an error
// handler and assert on the messages, so the abort() backstop is disabled.
#define CLAY_WIDGETS_ASSERT(message) ((void)0)
#define CLAY_WIDGETS_IMPLEMENTATION
#include "clay-widgets/widgets.h"

// ---------------------------------------------------------------------------
// Tiny test framework
// ---------------------------------------------------------------------------

static int g_checkCount = 0;
static int g_failCount = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        g_checkCount++;                                                    \
        if (!(cond)) {                                                     \
            std::printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_failCount++;                                                 \
        }                                                                  \
    } while (0)

// ---------------------------------------------------------------------------
// Harness: fake platform
// ---------------------------------------------------------------------------

static const float kFakeCharWidth = 8.0f;
static const float kFakeLineHeight = 16.0f;
static const float kLayoutWidth = 800.0f;
static const float kLayoutHeight = 600.0f;

static ClayWidgets_Context ui;
static std::vector<std::string> g_errors;
static std::string g_clipboard;

static Clay_Dimensions FakeMeasureText(Clay_StringSlice text, Clay_TextElementConfig *config, void *userData) {
    (void)config;
    (void)userData;
    Clay_Dimensions out = {};
    out.width = kFakeCharWidth * (float)text.length;
    out.height = kFakeLineHeight;
    return out;
}

static void TestErrorHandler(const char *message, void *userData) {
    (void)userData;
    g_errors.push_back(message);
}

static const char *TestGetClipboard(void *userData) {
    (void)userData;
    return g_clipboard.c_str();
}

static bool TestSetClipboard(const char *text, void *userData) {
    (void)userData;
    g_clipboard = text;
    return true;
}

static bool ErrorsContain(const char *needle) {
    for (const std::string &message : g_errors) {
        if (message.find(needle) != std::string::npos) {
            return true;
        }
    }
    return false;
}

// Fresh widget context per test. Clay itself is initialized once; tests use
// distinct element ids so persisted layout data can't leak between them.
// Animations are off so colors and eased scalars land on their targets
// immediately, making assertions exact.
static void ResetUi(void) {
    ClayWidgets_Init(&ui, ClayWidgets_DefaultTheme());
    ClayWidgets_SetMeasureTextFunction(&ui, FakeMeasureText, nullptr);
    ClayWidgets_SetClipboardFunctions(&ui, TestGetClipboard, TestSetClipboard, nullptr);
    ClayWidgets_SetErrorHandler(&ui, TestErrorHandler, nullptr);
    ui.animationsEnabled = false;
    g_errors.clear();
    g_clipboard.clear();
}

static ClayWidgets_Input MakeInput(void) {
    ClayWidgets_Input input = {};
    input.deltaTime = 1.0f / 60.0f;
    input.mouseX = -100.0f; // off-layout so nothing is hovered by default
    input.mouseY = -100.0f;
    return input;
}

// Runs one frame: BeginFrame, a full-window root column, the test body, EndFrame.
template <typename Body>
static Clay_RenderCommandArray Frame(ClayWidgets_Input input, Body &&body) {
    ClayWidgets_BeginFrame(&ui, input, CLAY__INIT(Clay_Dimensions) {kLayoutWidth, kLayoutHeight}, false);
    CLAY(CLAY_ID("TestRoot"), {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_GROW(0) },
            .childGap = 8,
            .layoutDirection = CLAY_TOP_TO_BOTTOM,
        },
    }) {
        body();
    }
    return ClayWidgets_EndFrame(&ui);
}

static bool FindCommandById(Clay_RenderCommandArray commands, uint32_t id, Clay_RenderCommand *out) {
    for (int32_t i = 0; i < commands.length; ++i) {
        Clay_RenderCommand *command = Clay_RenderCommandArray_Get(&commands, i);
        if (command->id == id) {
            if (out) {
                *out = *command;
            }
            return true;
        }
    }
    return false;
}

static bool SameColor(Clay_Color a, Clay_Color b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}

static Clay_BoundingBox IntersectBox(Clay_BoundingBox a, Clay_BoundingBox b) {
    float x1 = a.x > b.x ? a.x : b.x;
    float y1 = a.y > b.y ? a.y : b.y;
    float x2 = (a.x + a.width) < (b.x + b.width) ? (a.x + a.width) : (b.x + b.width);
    float y2 = (a.y + a.height) < (b.y + b.height) ? (a.y + a.height) : (b.y + b.height);
    Clay_BoundingBox r = { x1, y1, x2 > x1 ? x2 - x1 : 0.0f, y2 > y1 ? y2 - y1 : 0.0f };
    return r;
}

// Pointer-click helper: returns the input for the "press" frame; follow with
// ReleaseAt. ConsumeClick fires on the release frame.
static ClayWidgets_Input PressAt(float x, float y) {
    ClayWidgets_Input input = MakeInput();
    input.mouseX = x;
    input.mouseY = y;
    input.pointerDown = true;
    input.pointerPressed = true;
    return input;
}

static ClayWidgets_Input ReleaseAt(float x, float y) {
    ClayWidgets_Input input = MakeInput();
    input.mouseX = x;
    input.mouseY = y;
    input.pointerReleased = true;
    return input;
}

// ---------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------

// Tab walks focus forward through registration order and wraps; Shift+Tab
// walks backward and wraps the other way.
static void TestFocusTraversal(void) {
    Clay_ElementId a = CLAY_ID("FocusA");
    Clay_ElementId b = CLAY_ID("FocusB");
    Clay_ElementId c = CLAY_ID("FocusC");
    auto body = [&]() {
        ClayWidgets_Button(&ui, a, CLAY_STRING("A"), {});
        ClayWidgets_Button(&ui, b, CLAY_STRING("B"), {});
        ClayWidgets_Button(&ui, c, CLAY_STRING("C"), {});
    };

    Frame(MakeInput(), body); // register order

    ClayWidgets_Input tab = MakeInput();
    tab.keyTab = true;
    Frame(tab, body);
    CHECK(ui.focusedId == a.id);
    Frame(tab, body);
    CHECK(ui.focusedId == b.id);

    ClayWidgets_Input shiftTab = MakeInput();
    shiftTab.keyTab = true;
    shiftTab.shiftDown = true;
    Frame(shiftTab, body);
    CHECK(ui.focusedId == a.id);
    Frame(shiftTab, body); // wraps backward from the first entry
    CHECK(ui.focusedId == c.id);
}

// While a modal is open, Tab only reaches widgets inside it, and a background
// widget that had focus loses it (so Enter can't activate through the scrim).
static void TestModalFocusTrap(void) {
    Clay_ElementId outside = CLAY_ID("TrapOutside");
    Clay_ElementId inside = CLAY_ID("TrapInside");
    Clay_ElementId modal = CLAY_ID("TrapModal");
    Clay_ElementId modalClose = ClayWidgets__ChildId(modal, CLAY_STRING("ClayWidgetsModalClose"), 0);
    bool open = false;
    bool outsideClicked = false;
    auto body = [&]() {
        outsideClicked = ClayWidgets_Button(&ui, outside, CLAY_STRING("Outside"), {});
        if (ClayWidgets_BeginModal(&ui, modal, CLAY_STRING("Dialog"), &open, {})) {
            ClayWidgets_Button(&ui, inside, CLAY_STRING("Inside"), {});
            ClayWidgets_EndModal(&ui);
        }
    };

    // Focus the outside button while no modal is open.
    Frame(MakeInput(), body);
    ClayWidgets_Input tab = MakeInput();
    tab.keyTab = true;
    Frame(tab, body);
    CHECK(ui.focusedId == outside.id);

    // Open the modal. The trap arms this frame and takes effect next frame.
    open = true;
    Frame(MakeInput(), body);

    CHECK(ui.focusedId == modalClose.id); // the modal assigns initial focus
    ui.focusedId = inside.id; // activate a body control, not the close button
    // Enter must NOT click the still-focused background button; the trap
    // strips its focus during registration instead.
    ClayWidgets_Input enter = MakeInput();
    enter.keyEnter = true;
    Frame(enter, body);
    CHECK(!outsideClicked);
    CHECK(ui.focusedId != outside.id);

    // Tab now cycles only the modal's own controls (close button, then body).
    Frame(tab, body);
    CHECK(ui.focusedId == modalClose.id);
    Frame(tab, body);
    CHECK(ui.focusedId == inside.id);
    Frame(tab, body); // wraps within the modal
    CHECK(ui.focusedId == modalClose.id);

    // Closing the modal restores the outside button on the next frames.
    open = false;
    Frame(MakeInput(), body);
    Frame(MakeInput(), body);
    Frame(tab, body);
    CHECK(ui.focusedId == outside.id);
}

// A button clicks on press+release over it (not press alone, not a release
// elsewhere), activates from the keyboard when focused, and is inert disabled.
static void TestButtonClickAndKeyboard(void) {
    Clay_ElementId buttonId = CLAY_ID("ClickButton");
    bool clicked = false;
    auto body = [&]() {
        clicked = ClayWidgets_Button(&ui, buttonId, CLAY_STRING("Click"), {});
    };

    Frame(MakeInput(), body); // establish geometry
    Clay_ElementData buttonData = Clay_GetElementData(buttonId);
    CHECK(buttonData.found);
    float cx = buttonData.boundingBox.x + buttonData.boundingBox.width * 0.5f;
    float cy = buttonData.boundingBox.y + buttonData.boundingBox.height * 0.5f;

    // Press alone is not a click; the release over the button completes it.
    Frame(PressAt(cx, cy), body);
    CHECK(!clicked);
    Frame(ReleaseAt(cx, cy), body);
    CHECK(clicked);

    // Press on the button but release off it: no click.
    Frame(PressAt(cx, cy), body);
    Frame(ReleaseAt(-50.0f, -50.0f), body);
    CHECK(!clicked);

    // Keyboard: Tab focuses the button, Enter activates it.
    ClayWidgets_Input tab = MakeInput();
    tab.keyTab = true;
    Frame(tab, body);
    CHECK(ui.focusedId == buttonId.id);
    ClayWidgets_Input enter = MakeInput();
    enter.keyEnter = true;
    Frame(enter, body);
    CHECK(clicked);

    // Disabled: never clicks, never takes focus.
    Clay_ElementId disabledId = CLAY_ID("DisabledButton");
    bool disabledClicked = false;
    ClayWidgets_ButtonOptions disabledOptions = {};
    disabledOptions.disabled = true;
    auto disabledBody = [&]() {
        disabledClicked = ClayWidgets_Button(&ui, disabledId, CLAY_STRING("Nope"), disabledOptions);
    };
    ui.focusedId = 0;
    Frame(MakeInput(), disabledBody);
    Clay_ElementData disabledData = Clay_GetElementData(disabledId);
    float dx = disabledData.boundingBox.x + disabledData.boundingBox.width * 0.5f;
    float dy = disabledData.boundingBox.y + disabledData.boundingBox.height * 0.5f;
    Frame(PressAt(dx, dy), disabledBody);
    Frame(ReleaseAt(dx, dy), disabledBody);
    CHECK(!disabledClicked);
    Frame(tab, disabledBody);
    CHECK(ui.focusedId == 0);
}

// Clicking a checkbox flips the bound value each time and reports the change;
// keyboard activation toggles too; disabled checkboxes are inert.
static void TestCheckboxToggle(void) {
    Clay_ElementId checkId = CLAY_ID("ToggleCheckbox");
    bool value = false;
    bool changed = false;
    auto body = [&]() {
        changed = ClayWidgets_Checkbox(&ui, checkId, CLAY_STRING("Check me"), &value);
    };

    Frame(MakeInput(), body);
    Clay_ElementData checkData = Clay_GetElementData(checkId);
    CHECK(checkData.found);
    float cx = checkData.boundingBox.x + checkData.boundingBox.width * 0.5f;
    float cy = checkData.boundingBox.y + checkData.boundingBox.height * 0.5f;

    // Click checks it, a second click unchecks it.
    Frame(PressAt(cx, cy), body);
    Frame(ReleaseAt(cx, cy), body);
    CHECK(changed);
    CHECK(value == true);
    Frame(PressAt(cx, cy), body);
    Frame(ReleaseAt(cx, cy), body);
    CHECK(changed);
    CHECK(value == false);

    // Keyboard: Tab focuses, Enter toggles.
    ClayWidgets_Input tab = MakeInput();
    tab.keyTab = true;
    Frame(tab, body);
    CHECK(ui.focusedId == checkId.id);
    ClayWidgets_Input enter = MakeInput();
    enter.keyEnter = true;
    Frame(enter, body);
    CHECK(value == true);

    // Disabled: value inert, focus unreachable.
    Clay_ElementId disabledId = CLAY_ID("DisabledCheckbox");
    bool disabledValue = false;
    auto disabledBody = [&]() {
        { ClayWidgets_BeginDisabled(&ui, true); ClayWidgets_Checkbox(&ui, disabledId, CLAY_STRING("Inert"), &disabledValue); ClayWidgets_EndDisabled(&ui); };
    };
    ui.focusedId = 0;
    Frame(MakeInput(), disabledBody);
    Clay_ElementData disabledData = Clay_GetElementData(disabledId);
    float dx = disabledData.boundingBox.x + disabledData.boundingBox.width * 0.5f;
    float dy = disabledData.boundingBox.y + disabledData.boundingBox.height * 0.5f;
    Frame(PressAt(dx, dy), disabledBody);
    Frame(ReleaseAt(dx, dy), disabledBody);
    CHECK(disabledValue == false);
    Frame(tab, disabledBody);
    CHECK(ui.focusedId == 0);
}

#include "test-text-editing.h"

// A focused slider is keyboard-operable: arrows step, Home/End jump. Disabled
// sliders ignore keys and never take focus.
static void TestSliderKeyboard(void) {
    Clay_ElementId sliderId = CLAY_ID("KeySlider");
    float value = 5.0f;
    bool changed = false;
    ClayWidgets_SliderOptions options = {};
    options.minValue = 0.0f;
    options.maxValue = 10.0f;
    options.step = 1.0f;
    auto body = [&]() {
        changed = ClayWidgets_Slider(&ui, sliderId, &value, options);
    };

    Frame(MakeInput(), body);
    CHECK(!changed); // idle: value untouched
    ClayWidgets_Input tab = MakeInput();
    tab.keyTab = true;
    Frame(tab, body);
    CHECK(ui.focusedId == sliderId.id);

    ClayWidgets_Input right = MakeInput();
    right.keyRight = true;
    Frame(right, body);
    CHECK(value == 6.0f);
    CHECK(changed);

    // An out-of-range value is clamped in place, and that counts as changed.
    value = 42.0f;
    Frame(MakeInput(), body);
    CHECK(value == 10.0f);
    CHECK(changed);
    value = 6.0f;

    ClayWidgets_Input end = MakeInput();
    end.keyEnd = true;
    Frame(end, body);
    CHECK(value == 10.0f);
    Frame(right, body); // clamped at max
    CHECK(value == 10.0f);

    ClayWidgets_Input left = MakeInput();
    left.keyLeft = true;
    Frame(left, body);
    CHECK(value == 9.0f);

    ClayWidgets_Input home = MakeInput();
    home.keyHome = true;
    Frame(home, body);
    CHECK(value == 0.0f);

    // Disabled: value inert, focus unreachable.
    options.disabled = true;
    ui.focusedId = 0;
    Frame(MakeInput(), body);
    Frame(right, body);
    CHECK(value == 0.0f);
    Frame(tab, body);
    CHECK(ui.focusedId != sliderId.id);
}

// showThumb only restyles the slider: the box keeps its full height as the
// pointer target, and a press anywhere along it still sets the value.
static void TestSliderThumb(void) {
    Clay_ElementId sliderId = CLAY_ID("ThumbSlider");
    float value = 0.0f;
    ClayWidgets_SliderOptions options = {};
    options.minValue = 0.0f;
    options.maxValue = 10.0f;
    options.step = 1.0f;
    options.showThumb = true;
    auto body = [&]() { ClayWidgets_Slider(&ui, sliderId, &value, options); };

    Frame(MakeInput(), body);
    Clay_ElementData data = Clay_GetElementData(sliderId);
    CHECK(data.found);
    CHECK(data.boundingBox.height == 24.0f);
    float x = data.boundingBox.x + data.boundingBox.width * 0.8f;
    float y = data.boundingBox.y + 2.0f; // above the thin track, still inside the target
    Frame(PressAt(x, y), body);
    Frame(ReleaseAt(x, y), body);
    CHECK(value > 5.0f && value <= 10.0f);
}

// Sidebar tabs fill their column, stay keyboard-operable like every tab, and
// select on click.
static void TestSidebarTabs(void) {
    int32_t page = 0;
    Clay_ElementId first = CLAY_ID("SidebarFirst"), second = CLAY_ID("SidebarSecond");
    auto body = [&]() {
        CLAY(CLAY_ID("SidebarColumn"), {
            .layout = { .sizing = { .width = CLAY_SIZING_FIXED(200) }, .layoutDirection = CLAY_TOP_TO_BOTTOM },
        }) {
            ClayWidgets_Tab(&ui, first, CLAY_STRING("First"), 0, &page, {CLAY_WIDGETS_TAB_STYLE_SIDEBAR});
            ClayWidgets_Tab(&ui, second, CLAY_STRING("Second"), 1, &page, {CLAY_WIDGETS_TAB_STYLE_SIDEBAR});
        }
    };
    Frame(MakeInput(), body);
    Clay_ElementData firstData = Clay_GetElementData(first);
    CHECK(firstData.found && firstData.boundingBox.width == 200.0f);

    ClayWidgets_Input tab = MakeInput();
    tab.keyTab = true;
    Frame(tab, body);
    Frame(tab, body);
    CHECK(ui.focusedId == second.id);
    ClayWidgets_Input enter = MakeInput();
    enter.keyEnter = true;
    Frame(enter, body);
    CHECK(page == 1);

    Clay_ElementData firstBox = Clay_GetElementData(first);
    float x = firstBox.boundingBox.x + 20.0f, y = firstBox.boundingBox.y + firstBox.boundingBox.height * 0.5f;
    Frame(PressAt(x, y), body);
    Frame(ReleaseAt(x, y), body);
    CHECK(page == 0);

    // Hovering a resting tab fades in the hover color's alpha alone; easing
    // from {0,0,0,0} would drag the fill through black on the way.
    ui.animationsEnabled = true;
    for (int frame = 0; frame < 30; ++frame) {
        Frame(MakeInput(), body);
    }
    Clay_ElementData secondBox = Clay_GetElementData(second);
    ClayWidgets_Input hover = MakeInput();
    hover.mouseX = secondBox.boundingBox.x + 20.0f;
    hover.mouseY = secondBox.boundingBox.y + secondBox.boundingBox.height * 0.5f;
    Frame(hover, body);
    Clay_RenderCommand fading = {};
    CHECK(FindCommandById(Frame(hover, body), second.id, &fading));
    Clay_Color fill = fading.renderData.rectangle.backgroundColor, target = ui.theme.hoverColor;
    CHECK(fill.a > 0 && fill.a < target.a);
    CHECK(fill.r == target.r && fill.g == target.g && fill.b == target.b);
}

// A disabled stepper ignores clicks and keys.
static void TestStepperDisabled(void) {
    Clay_ElementId stepperId = CLAY_ID("DisabledStepper");
    int32_t value = 3;
    ClayWidgets_StepperOptions options = {};
    options.minValue = 0;
    options.maxValue = 9;
    options.step = 1;
    options.disabled = true;
    auto body = [&]() {
        ClayWidgets_Stepper(&ui, stepperId, &value, options);
    };

    Frame(MakeInput(), body);
    ClayWidgets_Input up = MakeInput();
    up.keyUp = true;
    Frame(up, body);
    CHECK(value == 3);
    ClayWidgets_Input tab = MakeInput();
    tab.keyTab = true;
    Frame(tab, body);
    CHECK(ui.focusedId == 0);
}

// More dynamic strings than scratch slots in one frame is reported (it would
// render corrupted text); staying at the cap is silent.
static void TestScratchOverflowReported(void) {
    int32_t values[CLAY_WIDGETS_TEXT_SCRATCH_COUNT + 1] = {0};
    ClayWidgets_StepperOptions options = {};
    options.minValue = 0;
    options.maxValue = 100;
    options.step = 1;

    Frame(MakeInput(), [&]() {
        for (int32_t i = 0; i < CLAY_WIDGETS_TEXT_SCRATCH_COUNT; ++i) {
            ClayWidgets_Stepper(&ui, CLAY_IDI("ScratchOk", i), &values[i], options);
        }
    });
    CHECK(g_errors.empty());

    Frame(MakeInput(), [&]() {
        for (int32_t i = 0; i < CLAY_WIDGETS_TEXT_SCRATCH_COUNT + 1; ++i) {
            ClayWidgets_Stepper(&ui, CLAY_IDI("ScratchOver", i), &values[i], options);
        }
    });
    CHECK(g_errors.size() == 1);
    CHECK(ErrorsContain("scratch"));
}

// Exceeding the focus-order capacity is reported once per frame.
static void TestFocusablesOverflowReported(void) {
    Frame(MakeInput(), [&]() {
        for (int32_t i = 0; i < CLAY_WIDGETS_MAX_FOCUSABLES + 2; ++i) {
            ClayWidgets_Button(&ui, CLAY_IDI("ManyButtons", i), CLAY_STRING("B"), {});
        }
    });
    CHECK(g_errors.size() == 1);
    CHECK(ErrorsContain("focus order full"));
}

// Exceeding the table column capture is reported.
static void TestTableColumnsOverflowReported(void) {
    ClayWidgets_TableColumn columns[13];
    for (int32_t i = 0; i < 13; ++i) {
        columns[i].title = CLAY_STRING("Col");
        columns[i].width = CLAY_SIZING_FIXED(20);
    }
    Frame(MakeInput(), [&]() {
        ClayWidgets_BeginTable(&ui, CLAY_ID("WideTable"), columns, 13);
        ClayWidgets_EndTable(&ui);
    });
    CHECK(g_errors.size() == 1);
    CHECK(ErrorsContain("columns"));
}

// The per-widget state pool: zero-initialized on first claim, persistent and
// pointer-stable across frames, per-id isolated, invalid requests refused,
// stale slots recycled least-recently-used, and exhaustion reported when
// every slot is live.
static void TestStatePool(void) {
    Frame(MakeInput(), []() {});
    int32_t *a = (int32_t *)ClayWidgets_GetState(&ui, 101, (int32_t)sizeof(int32_t));
    CHECK(a != NULL);
    CHECK(*a == 0);
    *a = 42;

    Frame(MakeInput(), []() {});
    int32_t *aAgain = (int32_t *)ClayWidgets_GetState(&ui, 101, (int32_t)sizeof(int32_t));
    CHECK(aAgain == a);
    CHECK(*aAgain == 42);
    int32_t *b = (int32_t *)ClayWidgets_GetState(&ui, 202, (int32_t)sizeof(int32_t));
    CHECK(b != NULL);
    CHECK(b != a);
    CHECK(*b == 0);

    // Invalid requests: id 0 (the empty-slot sentinel) and sizes outside the
    // slot capacity are refused; the size overflow is reported.
    CHECK(ClayWidgets_GetState(&ui, 0, 4) == NULL);
    CHECK(ClayWidgets_GetState(&ui, 303, CLAY_WIDGETS_STATE_SLOT_SIZE + 1) == NULL);
    CHECK(ErrorsContain("CLAY_WIDGETS_STATE_SLOT_SIZE"));

    // Two idle frames age out ids 101/202, so claiming a full pool's worth of
    // fresh ids in one frame succeeds (empty slots first, then recycled ones)...
    g_errors.clear();
    Frame(MakeInput(), []() {});
    Frame(MakeInput(), []() {});
    for (uint32_t i = 0; i < CLAY_WIDGETS_MAX_STATE_SLOTS; ++i) {
        CHECK(ClayWidgets_GetState(&ui, 1000 + i, 8) != NULL);
    }
    CHECK(g_errors.empty());
    // ...but one more, while every slot was touched this frame, is refused loudly.
    CHECK(ClayWidgets_GetState(&ui, 9999, 8) == NULL);
    CHECK(g_errors.size() == 1);
    CHECK(ErrorsContain("state pool exhausted"));

    // Recycling is least-recently-used: keep one id warm across frames, then
    // claim a new id - a stale slot is recycled, the warm slot survives intact.
    int32_t *warm = (int32_t *)ClayWidgets_GetState(&ui, 1000, (int32_t)sizeof(int32_t));
    CHECK(warm != NULL);
    *warm = 7;
    Frame(MakeInput(), []() {});
    ClayWidgets_GetState(&ui, 1000, (int32_t)sizeof(int32_t));
    Frame(MakeInput(), []() {});
    ClayWidgets_GetState(&ui, 1000, (int32_t)sizeof(int32_t));
    Frame(MakeInput(), []() {});
    int32_t *fresh = (int32_t *)ClayWidgets_GetState(&ui, 7777, (int32_t)sizeof(int32_t));
    CHECK(fresh != NULL);
    CHECK(*fresh == 0);
    int32_t *warmAgain = (int32_t *)ClayWidgets_GetState(&ui, 1000, (int32_t)sizeof(int32_t));
    CHECK(warmAgain == warm);
    CHECK(*warmAgain == 7);
}

// Dragging the scroll bar thumb scrolls the container; releasing ends the
// drag. Exercises the per-thumb drag state in the state pool.
static void TestScrollBarThumbDrag(void) {
    Clay_ElementId panelId = CLAY_ID("DragPanel");
    Clay_ElementId contentId = ClayWidgets__ChildId(panelId, CLAY_STRING("ClayWidgetsScrollPanelContent"), 0);
    Clay_ElementId thumbId = ClayWidgets__ChildId(contentId, CLAY_STRING("ClayWidgetsScrollBarThumb"), 0);
    ClayWidgets_ScrollPanelOptions options = {};
    options.width = CLAY_SIZING_FIXED(300);
    options.height = CLAY_SIZING_FIXED(200);
    auto body = [&]() {
        ClayWidgets_BeginScrollPanel(&ui, panelId, options);
        for (int32_t i = 0; i < 30; ++i) {
            CLAY(CLAY_IDI("DragRow", i), {
                .layout = { .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(24) } },
            }) {}
        }
        ClayWidgets_EndScrollPanel(&ui);
    };

    Frame(MakeInput(), body);
    Frame(MakeInput(), body); // scroll bar appears once container geometry exists
    Clay_ElementData thumbData = Clay_GetElementData(thumbId);
    CHECK(thumbData.found);
    float cx = thumbData.boundingBox.x + thumbData.boundingBox.width * 0.5f;
    float cy = thumbData.boundingBox.y + thumbData.boundingBox.height * 0.5f;

    // Press the thumb, then drag downward while holding.
    Frame(PressAt(cx, cy), body);
    CHECK(ui.activeId == thumbId.id);
    ClayWidgets_Input dragInput = MakeInput();
    dragInput.mouseX = cx;
    dragInput.mouseY = cy + 50.0f;
    dragInput.pointerDown = true;
    Frame(dragInput, body);

    Clay_ScrollContainerData scrollData = Clay_GetScrollContainerData(contentId);
    CHECK(scrollData.found);
    CHECK(scrollData.scrollPosition != NULL);
    CHECK(scrollData.scrollPosition->y < 0.0f);
    float draggedY = scrollData.scrollPosition->y;

    // Release ends the drag; further pointer movement leaves the scroll alone.
    Frame(ReleaseAt(cx, cy + 50.0f), body);
    CHECK(ui.activeId == 0);
    ClayWidgets_Input moveInput = MakeInput();
    moveInput.mouseX = cx;
    moveInput.mouseY = cy + 120.0f;
    Frame(moveInput, body);
    scrollData = Clay_GetScrollContainerData(contentId);
    CHECK(scrollData.scrollPosition->y == draggedY);

    // Switching to the classic preset adds working line buttons at both ends.
    ui.theme = ClayWidgets_ThemeWin95();
    Frame(MakeInput(), body);
    Frame(MakeInput(), body);
    auto track = ClayWidgets__ChildId(contentId, CLAY_STRING("ClayWidgetsScrollBarTrack"), 0);
    auto arrow = Clay_GetElementData(ClayWidgets__ChildId(track, CLAY_STRING("Arrow"), 1));
    CHECK(arrow.found);
    cx = arrow.boundingBox.x + arrow.boundingBox.width / 2;
    cy = arrow.boundingBox.y + arrow.boundingBox.height / 2;
    float start = scrollData.scrollPosition->y;
    Frame(PressAt(cx, cy), body);
    CHECK(scrollData.scrollPosition->y == start - ui.theme.fontSizeBody);
    ClayWidgets_Input held = MakeInput();
    held.mouseX = cx; held.mouseY = cy; held.pointerDown = true;
    for (int i = 0; i < 32; ++i) Frame(held, body);
    CHECK(scrollData.scrollPosition->y < start - ui.theme.fontSizeBody);
    Frame(ReleaseAt(cx, cy), body);
    CHECK(ui.activeId == 0);
    arrow = Clay_GetElementData(ClayWidgets__ChildId(track, CLAY_STRING("Arrow"), 0));
    CHECK(arrow.found);
    start = scrollData.scrollPosition->y;
    Frame(PressAt(cx, arrow.boundingBox.y + arrow.boundingBox.height / 2), body);
    CHECK(scrollData.scrollPosition->y == start + ui.theme.fontSizeBody);
}

// A tooltip appears after the pointer dwells on its anchor, and leaving the
// anchor restarts the dwell timer. Exercises the per-anchor state pool timer.
static void TestTooltipDwell(void) {
    Clay_ElementId anchorId = CLAY_ID("TipAnchor");
    Clay_ElementId tooltipId = ClayWidgets__ChildId(anchorId, CLAY_STRING("ClayWidgetsTooltip"), 0);
    const float delay = 0.03f; // ~2 frames at the test dt of 1/60
    auto body = [&]() {
        ClayWidgets_Button(&ui, anchorId, CLAY_STRING("Hover me"), {});
        ClayWidgets_Tooltip(&ui, anchorId, CLAY_STRING("Tip"), delay);
    };

    Frame(MakeInput(), body);
    Clay_ElementData anchorData = Clay_GetElementData(anchorId);
    CHECK(anchorData.found);
    ClayWidgets_Input hover = MakeInput();
    hover.mouseX = anchorData.boundingBox.x + anchorData.boundingBox.width * 0.5f;
    hover.mouseY = anchorData.boundingBox.y + anchorData.boundingBox.height * 0.5f;

    // First hover frame starts the timer at zero: no tooltip yet.
    Clay_RenderCommandArray commands = Frame(hover, body);
    CHECK(!FindCommandById(commands, tooltipId.id, NULL));
    // Dwell past the delay: tooltip appears.
    Frame(hover, body);
    commands = Frame(hover, body);
    CHECK(FindCommandById(commands, tooltipId.id, NULL));

    // Leaving the anchor and returning restarts the timer from zero.
    Frame(MakeInput(), body);
    Frame(MakeInput(), body);
    commands = Frame(hover, body);
    CHECK(!FindCommandById(commands, tooltipId.id, NULL));
    Frame(hover, body);
    commands = Frame(hover, body);
    CHECK(FindCommandById(commands, tooltipId.id, NULL));
}

// Cursor hints: pointer over click targets, I-beam over editable text,
// default over nothing and over disabled widgets; the text area's scrollbar
// thumb overrides the I-beam; a slider drag keeps the pointer cursor after
// the mouse leaves the track.
static void TestCursorHints(void) {
    Clay_ElementId buttonId = CLAY_ID("CursorButton");
    Clay_ElementId disabledId = CLAY_ID("CursorDisabled");
    Clay_ElementId inputId = CLAY_ID("CursorInput");
    Clay_ElementId sliderId = CLAY_ID("CursorSlider");
    Clay_ElementId areaId = CLAY_ID("CursorArea");
    Clay_ElementId areaContentId = ClayWidgets__ChildId(areaId, CLAY_STRING("ClayWidgetsTextAreaContent"), 0);
    Clay_ElementId thumbId = ClayWidgets__ChildId(areaContentId, CLAY_STRING("ClayWidgetsScrollBarThumb"), 0);
    char inputBuffer[16] = "x";
    char areaBuffer[64] = "l0\nl1\nl2\nl3\nl4\nl5\nl6\nl7";
    float sliderValue = 5.0f;
    ClayWidgets_ButtonOptions disabledOptions = {};
    disabledOptions.disabled = true;
    ClayWidgets_TextInputOptions inputOptions = {};
    ClayWidgets_SliderOptions sliderOptions = {};
    sliderOptions.minValue = 0.0f;
    sliderOptions.maxValue = 10.0f;
    ClayWidgets_TextAreaOptions areaOptions = {};
    areaOptions.height = 3.0f * kFakeLineHeight; // overflows: scrollbar appears
    auto body = [&]() {
        ClayWidgets_Button(&ui, buttonId, CLAY_STRING("Click"), {});
        ClayWidgets_Button(&ui, disabledId, CLAY_STRING("Nope"), disabledOptions);
        ClayWidgets_TextInput(&ui, inputId, CLAY_STRING(""), inputBuffer, (int32_t)sizeof(inputBuffer), inputOptions);
        ClayWidgets_Slider(&ui, sliderId, &sliderValue, sliderOptions);
        ClayWidgets_TextArea(&ui, areaId, CLAY_STRING(""), areaBuffer, (int32_t)sizeof(areaBuffer), areaOptions);
    };

    auto centerOf = [](Clay_ElementId id, float *x, float *y) {
        Clay_ElementData data = Clay_GetElementData(id);
        *x = data.boundingBox.x + data.boundingBox.width * 0.5f;
        *y = data.boundingBox.y + data.boundingBox.height * 0.5f;
        return data.found;
    };
    auto hoverAt = [&](float x, float y) {
        ClayWidgets_Input input = MakeInput();
        input.mouseX = x;
        input.mouseY = y;
        Frame(input, body);
    };

    Frame(MakeInput(), body); // establish geometry
    Frame(MakeInput(), body);
    CHECK(ClayWidgets_GetCursor(&ui) == CLAY_WIDGETS_CURSOR_DEFAULT); // nothing hovered

    float x = 0.0f;
    float y = 0.0f;
    CHECK(centerOf(buttonId, &x, &y));
    hoverAt(x, y);
    CHECK(ClayWidgets_GetCursor(&ui) == CLAY_WIDGETS_CURSOR_POINTER);

    CHECK(centerOf(disabledId, &x, &y));
    hoverAt(x, y);
    CHECK(ClayWidgets_GetCursor(&ui) == CLAY_WIDGETS_CURSOR_DEFAULT);

    CHECK(centerOf(inputId, &x, &y));
    hoverAt(x, y);
    CHECK(ClayWidgets_GetCursor(&ui) == CLAY_WIDGETS_CURSOR_TEXT);

    CHECK(centerOf(areaId, &x, &y));
    hoverAt(x, y);
    CHECK(ClayWidgets_GetCursor(&ui) == CLAY_WIDGETS_CURSOR_TEXT);

    // Over the text area's own scrollbar thumb, the pointer wins over the I-beam.
    CHECK(centerOf(thumbId, &x, &y));
    hoverAt(x, y);
    CHECK(ClayWidgets_GetCursor(&ui) == CLAY_WIDGETS_CURSOR_POINTER);

    // Dragging the slider keeps the pointer cursor even off the track.
    CHECK(centerOf(sliderId, &x, &y));
    Frame(PressAt(x, y), body);
    CHECK(ClayWidgets_GetCursor(&ui) == CLAY_WIDGETS_CURSOR_POINTER);
    ClayWidgets_Input dragAway = MakeInput();
    dragAway.mouseX = x;
    dragAway.mouseY = y + 200.0f; // far below the track
    dragAway.pointerDown = true;
    Frame(dragAway, body);
    CHECK(ClayWidgets_GetCursor(&ui) == CLAY_WIDGETS_CURSOR_POINTER);
    Frame(ReleaseAt(x, y + 200.0f), body);
    Frame(MakeInput(), body);
    CHECK(ClayWidgets_GetCursor(&ui) == CLAY_WIDGETS_CURSOR_DEFAULT);
}

// Toasts queue up to the cap, expire on their own timers, and evict oldest
// first when full.
static void TestToastQueue(void) {
    auto body = [&]() {
        ClayWidgets_ToastLayer(&ui);
    };

    ClayWidgets_ShowToast(&ui, CLAY_STRING("first"), CLAY_WIDGETS_BADGE_ACCENT, 1.0f);
    ClayWidgets_ShowToast(&ui, CLAY_STRING("second"), CLAY_WIDGETS_BADGE_SUCCESS, 0.05f);
    ClayWidgets_ShowToast(&ui, CLAY_STRING("third"), CLAY_WIDGETS_BADGE_DANGER, 1.0f);
    CHECK(ui.toastCount == 3);

    Frame(MakeInput(), body);
    CHECK(ui.toastCount == 3);

    // ~0.07s later the short-lived middle toast expires; order is preserved.
    Frame(MakeInput(), body);
    Frame(MakeInput(), body);
    Frame(MakeInput(), body);
    CHECK(ui.toastCount == 2);
    CHECK(std::strcmp(ui.toasts[0].message, "first") == 0);
    CHECK(std::strcmp(ui.toasts[1].message, "third") == 0);

    // Overflow: the oldest is evicted so the newest always shows. Two live
    // toasts ("first", "third") plus enough fillers to reach the cap pushes
    // "first" out while "third" survives at the head...
    for (int32_t i = 0; i < CLAY_WIDGETS_MAX_TOASTS - 1; ++i) {
        ClayWidgets_ShowToast(&ui, CLAY_STRING("filler"), CLAY_WIDGETS_BADGE_NEUTRAL, 1.0f);
    }
    CHECK(ui.toastCount == CLAY_WIDGETS_MAX_TOASTS);
    CHECK(std::strcmp(ui.toasts[0].message, "third") == 0);
    // ...and one more evicts "third" too.
    ClayWidgets_ShowToast(&ui, CLAY_STRING("last"), CLAY_WIDGETS_BADGE_NEUTRAL, 1.0f);
    CHECK(ui.toastCount == CLAY_WIDGETS_MAX_TOASTS);
    CHECK(std::strcmp(ui.toasts[0].message, "filler") == 0);
    CHECK(std::strcmp(ui.toasts[CLAY_WIDGETS_MAX_TOASTS - 1].message, "last") == 0);
}

// Combo: click opens, arrows move the highlight (wrapping), Enter selects,
// and a long list near the bottom edge opens upward and scrolls its highlight
// into view.
static void TestComboKeyboardFlipAndScroll(void) {
    static const Clay_String kItems[20] = {
        CLAY_STRING("Item00"), CLAY_STRING("Item01"), CLAY_STRING("Item02"), CLAY_STRING("Item03"),
        CLAY_STRING("Item04"), CLAY_STRING("Item05"), CLAY_STRING("Item06"), CLAY_STRING("Item07"),
        CLAY_STRING("Item08"), CLAY_STRING("Item09"), CLAY_STRING("Item10"), CLAY_STRING("Item11"),
        CLAY_STRING("Item12"), CLAY_STRING("Item13"), CLAY_STRING("Item14"), CLAY_STRING("Item15"),
        CLAY_STRING("Item16"), CLAY_STRING("Item17"), CLAY_STRING("Item18"), CLAY_STRING("Item19"),
    };
    Clay_ElementId comboId = CLAY_ID("FlipCombo");
    Clay_ElementId triggerId = ClayWidgets__ChildId(comboId, CLAY_STRING("ClayWidgetsComboTrigger"), 0);
    Clay_ElementId dropdownId = ClayWidgets__ChildId(comboId, CLAY_STRING("ClayWidgetsComboDropdown"), 0);
    int32_t selected = 0;
    bool changed = false;
    // A grow spacer pushes the combo to the bottom edge of the 600px layout,
    // so the 20-item dropdown cannot fit below the trigger.
    auto body = [&]() {
        CLAY(CLAY_ID("FlipSpacer"), {
            .layout = { .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_GROW(0) } },
        }) {}
        changed = ClayWidgets_Combo(&ui, comboId, CLAY_STRING(""), kItems, 20, &selected);
    };

    Frame(MakeInput(), body);
    Clay_ElementData triggerData = Clay_GetElementData(triggerId);
    CHECK(triggerData.found);
    CHECK(triggerData.boundingBox.y > kLayoutHeight * 0.7f); // sits near the bottom
    float cx = triggerData.boundingBox.x + triggerData.boundingBox.width * 0.5f;
    float cy = triggerData.boundingBox.y + triggerData.boundingBox.height * 0.5f;

    // Click the trigger: press, then release opens the dropdown.
    Frame(PressAt(cx, cy), body);
    Clay_RenderCommandArray commands = Frame(ReleaseAt(cx, cy), body);
    CHECK(ui.openPopupId == comboId.id);

    // The dropdown opened upward: its bottom edge meets the trigger's top.
    Clay_RenderCommand dropdownCommand = {};
    CHECK(FindCommandById(commands, dropdownId.id, &dropdownCommand));
    float dropdownBottom = dropdownCommand.boundingBox.y + dropdownCommand.boundingBox.height;
    CHECK(dropdownBottom <= triggerData.boundingBox.y + 1.0f);
    CHECK(dropdownCommand.boundingBox.y >= -1.0f); // fully on screen

    // The capped dropdown is shorter than the full 20-item list, so it
    // scrolls. Up from item 0 wraps the highlight to the last item and the
    // dropdown scrolls it into view.
    ClayWidgets_Input up = MakeInput();
    up.keyUp = true;
    Frame(up, body);
    CHECK(ui.comboHighlightIndex == 19);
    Frame(MakeInput(), body); // scroll applied from last frame's geometry
    Clay_ScrollContainerData dropScroll = Clay_GetScrollContainerData(dropdownId);
    CHECK(dropScroll.found);
    CHECK(dropScroll.scrollPosition != NULL);
    CHECK(dropScroll.contentDimensions.height > dropScroll.scrollContainerDimensions.height);
    CHECK(dropScroll.scrollPosition->y < 0.0f);

    // Enter chooses the highlighted item and closes the dropdown.
    ClayWidgets_Input enter = MakeInput();
    enter.keyEnter = true;
    Frame(enter, body);
    CHECK(changed);
    CHECK(selected == 19);
    CHECK(ui.openPopupId == 0);
}

static void TestComboOwnership(void) {
    Clay_String items[] = { CLAY_STRING("A"), CLAY_STRING("B"), CLAY_STRING("C") };
    Clay_ElementId first = CLAY_ID("OwnerCombo");
    char query[8] = "A";
    int32_t selected = 0, filteredSelection = 0;
    auto combos = [&] {
        ClayWidgets_Combo(&ui, first, {}, items, 3, &selected);
        ClayWidgets_SearchableCombo(&ui, CLAY_ID("FilteredCombo"), {}, items, 3,
            &filteredSelection, query, sizeof(query));
    };
    ClayWidgets_Input enter = MakeInput(); enter.keyEnter = true;
    ClayWidgets_Input end = MakeInput(); end.keyEnd = true;
    Frame(MakeInput(), combos);
    ClayWidgets_RequestFocus(&ui, first);
    Frame(enter, combos);
    Frame(end, combos);
    Frame(enter, combos);
    CHECK(selected == 2 && filteredSelection == 0);

    Frame(enter, combos);
    CHECK(ui.openPopupId == first.id);
    bool open = true;
    auto modal = [&] {
        Clay_ElementId dialog = CLAY_ID("AfterCombo");
        if (ClayWidgets_BeginModal(&ui, dialog, CLAY_STRING("Dialog"), &open, {})) {
            ClayWidgets_EndModal(&ui);
        }
    };
    Frame(MakeInput(), modal);
    CHECK(ui.openPopupId == 0);
    ClayWidgets_Input escape = MakeInput(); escape.keyEscape = true;
    Frame(escape, modal);
    CHECK(!open);
}

// Wheel-scrolling a scroll panel must move the rendered content, not just the
// internal scroll position. Regression test for an evaluation-order bug where
// Clay_GetScrollOffset() was read before the content element opened, freezing
// the clip offset at zero while the scrollbar thumb still moved.
static void TestScrollPanelWheelMovesContent(void) {
    Clay_ElementId panelId = CLAY_ID("WheelPanel");
    Clay_ElementId contentId = ClayWidgets__ChildId(panelId, CLAY_STRING("ClayWidgetsScrollPanelContent"), 0);
    Clay_ElementId firstRowId = CLAY_IDI("WheelRow", 0);
    ClayWidgets_ScrollPanelOptions options = {};
    options.width = CLAY_SIZING_FIXED(300);
    options.height = CLAY_SIZING_FIXED(200);
    auto body = [&]() {
        ClayWidgets_BeginScrollPanel(&ui, panelId, options);
        for (int32_t i = 0; i < 30; ++i) {
            CLAY(CLAY_IDI("WheelRow", i), {
                .layout = { .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(24) } },
            }) {}
        }
        ClayWidgets_EndScrollPanel(&ui);
    };

    Frame(MakeInput(), body);
    Clay_ElementData panelData = Clay_GetElementData(panelId);
    Clay_ElementData rowBefore = Clay_GetElementData(firstRowId);
    CHECK(panelData.found);
    CHECK(rowBefore.found);

    // Wheel down over the panel for a few frames.
    ClayWidgets_Input wheel = MakeInput();
    wheel.mouseX = panelData.boundingBox.x + panelData.boundingBox.width * 0.5f;
    wheel.mouseY = panelData.boundingBox.y + panelData.boundingBox.height * 0.5f;
    wheel.scrollY = -3.0f;
    Frame(wheel, body);
    Frame(wheel, body);
    Frame(MakeInput(), body);

    // The internal scroll position moved...
    Clay_ScrollContainerData scrollData = Clay_GetScrollContainerData(contentId);
    CHECK(scrollData.found);
    CHECK(scrollData.scrollPosition != NULL);
    CHECK(scrollData.scrollPosition->y < 0.0f);
    // ...and so did the rendered content (this is what regressed).
    Clay_ElementData rowAfter = Clay_GetElementData(firstRowId);
    CHECK(rowAfter.found);
    CHECK(rowAfter.boundingBox.y < rowBefore.boundingBox.y - 1.0f);
}

// Text input fields and combo triggers share one field-height formula, so
// mixed rows line up exactly.
static void TestFieldHeightsMatch(void) {
    static const Clay_String kItems[2] = { CLAY_STRING("One"), CLAY_STRING("Two") };
    char buffer[16] = "x";
    int32_t selected = 0;
    Clay_ElementId inputId = CLAY_ID("HeightInput");
    Clay_ElementId comboId = CLAY_ID("HeightCombo");
    Clay_ElementId fieldId = ClayWidgets__ChildId(inputId, CLAY_STRING("ClayWidgetsTextInputField"), 0);
    Clay_ElementId triggerId = ClayWidgets__ChildId(comboId, CLAY_STRING("ClayWidgetsComboTrigger"), 0);

    Frame(MakeInput(), [&]() {
        ClayWidgets_TextInputOptions options = {};
        ClayWidgets_TextInput(&ui, inputId, CLAY_STRING(""), buffer, (int32_t)sizeof(buffer), options);
        ClayWidgets_Combo(&ui, comboId, CLAY_STRING(""), kItems, 2, &selected);
    });

    Clay_ElementData fieldData = Clay_GetElementData(fieldId);
    Clay_ElementData triggerData = Clay_GetElementData(triggerId);
    CHECK(fieldData.found);
    CHECK(triggerData.found);
    CHECK(fieldData.boundingBox.height == triggerData.boundingBox.height);
}

// The toggle's animated track has a stable derived id (a Clay transition
// requirement), and clicking the toggle flips the bound value.
static void TestToggleTrackAndClick(void) {
    Clay_ElementId toggleId = CLAY_ID("StableToggle");
    Clay_ElementId trackId = ClayWidgets__ChildId(toggleId, CLAY_STRING("ClayWidgetsToggleTrack"), 0);
    bool value = false;
    auto body = [&]() {
        ClayWidgets_Toggle(&ui, toggleId, CLAY_STRING("Toggle"), &value);
    };

    Frame(MakeInput(), body);
    Clay_ElementData trackData = Clay_GetElementData(trackId);
    CHECK(trackData.found);

    Clay_ElementData toggleData = Clay_GetElementData(toggleId);
    float cx = toggleData.boundingBox.x + 10.0f;
    float cy = toggleData.boundingBox.y + toggleData.boundingBox.height * 0.5f;
    Frame(PressAt(cx, cy), body);
    Frame(ReleaseAt(cx, cy), body);
    CHECK(value == true);

    // Disabled toggles are inert.
    bool disabledValue = false;
    auto disabledBody = [&]() {
        { ClayWidgets_BeginDisabled(&ui, true); ClayWidgets_Toggle(&ui, CLAY_ID("InertToggle"), CLAY_STRING("Inert"), &disabledValue); ClayWidgets_EndDisabled(&ui); };
    };
    Frame(MakeInput(), disabledBody);
    Clay_ElementData inertData = Clay_GetElementData(CLAY_ID("InertToggle"));
    float ix = inertData.boundingBox.x + 10.0f;
    float iy = inertData.boundingBox.y + inertData.boundingBox.height * 0.5f;
    Frame(PressAt(ix, iy), disabledBody);
    Frame(ReleaseAt(ix, iy), disabledBody);
    CHECK(disabledValue == false);
}

// Child ids derived from different parents can't collide, and are stable.
static void TestChildIdDerivation(void) {
    Clay_ElementId parentA = CLAY_ID("ChildIdA");
    Clay_ElementId parentB = CLAY_ID("ChildIdB");
    Clay_String label = CLAY_STRING("Item");
    CHECK(ClayWidgets__ChildId(parentA, label, 0).id == ClayWidgets__ChildId(parentA, label, 0).id);
    CHECK(ClayWidgets__ChildId(parentA, label, 0).id != ClayWidgets__ChildId(parentA, label, 1).id);
    CHECK(ClayWidgets__ChildId(parentA, label, 0).id != ClayWidgets__ChildId(parentB, label, 0).id);
}

// One danger red everywhere: the badge/toast semantic color and the danger
// button's idle fill are all the theme's dangerColor.
static void TestDangerColorUnified(void) {
    CHECK(SameColor(ClayWidgets__SemanticColor(&ui, CLAY_WIDGETS_BADGE_DANGER), ui.theme.dangerColor));

    Clay_ElementId buttonId = CLAY_ID("DangerButton");
    ClayWidgets_ButtonOptions options = {};
    options.variant = CLAY_WIDGETS_BUTTON_DANGER;
    auto body = [&]() {
        ClayWidgets_Button(&ui, buttonId, CLAY_STRING("Delete"), options);
    };
    Frame(MakeInput(), body);
    Clay_RenderCommandArray commands = Frame(MakeInput(), body);
    Clay_RenderCommand buttonCommand = {};
    CHECK(FindCommandById(commands, buttonId.id, &buttonCommand));
    CHECK(buttonCommand.commandType == CLAY_RENDER_COMMAND_TYPE_RECTANGLE);
    CHECK(SameColor(buttonCommand.renderData.rectangle.backgroundColor, ui.theme.dangerColor));
}

// A beveled theme paints its 3D edges and drop shadows into the render command
// array after layout: extra rectangles carrying the tagged element's own id,
// spliced around that element's background rectangle. Flat themes emit none.
static void TestBeveledEdgesAndShadows(void) {
    auto countRects = [](Clay_RenderCommandArray commands, uint32_t id) {
        int32_t count = 0;
        for (int32_t i = 0; i < commands.length; ++i) {
            Clay_RenderCommand *command = Clay_RenderCommandArray_Get(&commands, i);
            if (command->id == id && command->commandType == CLAY_RENDER_COMMAND_TYPE_RECTANGLE) count++;
        }
        return count;
    };
    auto indexOf = [](Clay_RenderCommandArray commands, uint32_t id) {
        for (int32_t i = 0; i < commands.length; ++i) {
            if (Clay_RenderCommandArray_Get(&commands, i)->id == id) return i;
        }
        return -1;
    };

    Clay_ElementId buttonId = CLAY_ID("BevelButton");
    auto button = [&]() { ClayWidgets_Button(&ui, buttonId, CLAY_STRING("OK"), {}); };

    // Flat theme: the button's fill, and nothing else under its id.
    Frame(MakeInput(), button);
    CHECK(countRects(Frame(MakeInput(), button), buttonId.id) == 1);

    ClayWidgets_Theme saved = ui.theme;
    ui.theme = ClayWidgets_ThemeWin95();

    Frame(MakeInput(), button);
    Clay_RenderCommandArray beveled = Frame(MakeInput(), button);
    // The fill, plus four runs for each of the two bands of a raised edge.
    CHECK(countRects(beveled, buttonId.id) == 9);

    int32_t at = indexOf(beveled, buttonId.id);
    CHECK(at >= 0);
    Clay_RenderCommand *fill = Clay_RenderCommandArray_Get(&beveled, at);
    Clay_RenderCommand *top = Clay_RenderCommandArray_Get(&beveled, at + 1);
    Clay_RenderCommand *bottom = Clay_RenderCommandArray_Get(&beveled, at + 3);
    Clay_RenderCommand *innerTop = Clay_RenderCommandArray_Get(&beveled, at + 5);
    CHECK(SameColor(fill->renderData.rectangle.backgroundColor, ui.theme.surfaceAltColor));
    // Outer band catches the light on top and falls away at the bottom; the
    // inner band repeats it one pixel in.
    CHECK(SameColor(top->renderData.rectangle.backgroundColor, ui.theme.edgeLightColor));
    CHECK(SameColor(bottom->renderData.rectangle.backgroundColor, ui.theme.edgeDarkColor));
    CHECK(SameColor(innerTop->renderData.rectangle.backgroundColor, ui.theme.edgeHighlightColor));
    CHECK(top->boundingBox.height == 1.0f);
    CHECK(top->boundingBox.y == floorf(fill->boundingBox.y));
    CHECK(bottom->boundingBox.y == floorf(fill->boundingBox.y + fill->boundingBox.height) - 1.0f);
    CHECK(innerTop->boundingBox.y == top->boundingBox.y + 1.0f);

    // A drop shadow goes in front of the element it falls behind, offset down
    // and to the right of it.
    Clay_ElementId panelId = CLAY_ID("BevelPanel");
    auto panel = [&]() {
        ClayWidgets_SetShadow(&ui, panelId);
        CLAY(panelId, {
            .layout = { .sizing = { CLAY_SIZING_FIXED(40), CLAY_SIZING_FIXED(20) } },
            .backgroundColor = ui.theme.surfaceColor,
        }) {}
    };
    Frame(MakeInput(), panel);
    Clay_RenderCommandArray shadowed = Frame(MakeInput(), panel);
    CHECK(countRects(shadowed, panelId.id) == 3);
    at = indexOf(shadowed, panelId.id);
    CHECK(at >= 0);
    Clay_RenderCommand *right = Clay_RenderCommandArray_Get(&shadowed, at);
    Clay_RenderCommand *under = Clay_RenderCommandArray_Get(&shadowed, at + 1);
    Clay_RenderCommand *surface = Clay_RenderCommandArray_Get(&shadowed, at + 2);
    CHECK(SameColor(right->renderData.rectangle.backgroundColor, ui.theme.shadowColor));
    CHECK(SameColor(under->renderData.rectangle.backgroundColor, ui.theme.shadowColor));
    CHECK(SameColor(surface->renderData.rectangle.backgroundColor, ui.theme.surfaceColor));
    CHECK(right->boundingBox.x == floorf(surface->boundingBox.x + surface->boundingBox.width));
    CHECK(under->boundingBox.y == floorf(surface->boundingBox.y + surface->boundingBox.height));
    CHECK(right->boundingBox.width == (float)ui.theme.shadowOffset);

    // A primary command has the same gray face and an extra outer border.
    Clay_ElementId primary = CLAY_ID("ClassicPrimary");
    Clay_ElementId progress = CLAY_ID("ClassicProgress");
    auto classicControls = [&]() {
        ClayWidgets_Button(&ui, primary, CLAY_STRING("Apply"), {CLAY_WIDGETS_BUTTON_PRIMARY});
        ClayWidgets_ProgressBar(&ui, progress, 0.5f, {});
    };
    auto commands = Frame(MakeInput(), classicControls);
    CHECK(countRects(commands, primary.id) == 13);
    CHECK(SameColor(commands.internalArray[indexOf(commands, primary.id)].renderData.rectangle.backgroundColor, ui.theme.surfaceAltColor));
    auto blocks = ClayWidgets__ChildId(progress, CLAY_STRING("ProgressFill"), 0);
    CHECK(countRects(commands, blocks.id) > 1);
    ClayWidgets_RequestFocus(&ui, primary);
    commands = Frame(MakeInput(), classicControls);
    CHECK(countRects(commands, primary.id) > 17);
    auto selected = ClayWidgets__RowColorsFor(&ui, true, false);
    CHECK(SameColor(selected.background, ui.theme.selectionColor));
    CHECK(SameColor(selected.text, ui.theme.onSelectionColor));

    ui.theme = saved;
    // Back on a flat theme the same tags produce nothing again.
    Frame(MakeInput(), panel);
    CHECK(countRects(Frame(MakeInput(), panel), panelId.id) == 1);
}

// Clay clips to rectangles, so a child that reaches a rounded container's
// corner paints a square block outside the arc unless it carries the matching
// radius itself. A table's header can take it at declaration; its last row only
// becomes known at EndTable, which stamps the radius onto the row's fill after
// layout.
static void TestRoundedCornersClipChildren(void) {
    Clay_ElementId tableId = CLAY_ID("CornerTable");
    Clay_ElementId firstRowId = CLAY_ID("CornerRowA");
    Clay_ElementId lastRowId = CLAY_ID("CornerRowB");
    ClayWidgets_TableColumn columns[2] = {
        { CLAY_STRING("Name"), CLAY_SIZING_GROW(0) },
        { CLAY_STRING("Value"), CLAY_SIZING_GROW(0) },
    };
    Clay_String cells[2] = { CLAY_STRING("a"), CLAY_STRING("b") };
    auto body = [&]() {
        if (ClayWidgets_BeginTable(&ui, tableId, columns, 2)) {
            // Both selected, so both actually paint a fill to inspect.
            ClayWidgets_TableRow(&ui, firstRowId, cells, 2, 0, true);
            ClayWidgets_TableRow(&ui, lastRowId, cells, 2, 1, true);
            ClayWidgets_EndTable(&ui);
        }
    };
    Frame(MakeInput(), body);
    Clay_RenderCommandArray commands = Frame(MakeInput(), body);

    float radius = (float)ui.theme.radiusMd;
    CHECK(radius > 0.0f);

    Clay_RenderCommand last = {};
    CHECK(FindCommandById(commands, lastRowId.id, &last));
    CHECK(last.commandType == CLAY_RENDER_COMMAND_TYPE_RECTANGLE);
    CHECK(last.renderData.rectangle.cornerRadius.bottomLeft == radius);
    CHECK(last.renderData.rectangle.cornerRadius.bottomRight == radius);
    // Only the bottom: the header owns the top corners.
    CHECK(last.renderData.rectangle.cornerRadius.topLeft == 0.0f);
    CHECK(last.renderData.rectangle.cornerRadius.topRight == 0.0f);

    // A row in the middle of the table touches no corner and stays square.
    Clay_RenderCommand first = {};
    CHECK(FindCommandById(commands, firstRowId.id, &first));
    CHECK(first.commandType == CLAY_RENDER_COMMAND_TYPE_RECTANGLE);
    CHECK(first.renderData.rectangle.cornerRadius.bottomLeft == 0.0f);
    CHECK(first.renderData.rectangle.cornerRadius.topLeft == 0.0f);

    // The override is geometry, not style: it applies on flat themes, which is
    // where rounded corners exist at all.
    CHECK(ui.theme.edgeStyle == CLAY_WIDGETS_EDGE_STYLE_FLAT);
}

// The controls that sit inline with a label - check box, radio, toggle - are
// sized from the body text through one shared derivation, so they keep their
// proportion to the label beside them at any type scale instead of staying at a
// fixed pixel size.
static void TestControlsScaleWithType(void) {
    Clay_ElementId checkId = CLAY_ID("ScaleCheck");
    Clay_ElementId boxId = ClayWidgets__ChildId(checkId, CLAY_STRING("ClayWidgetsCheckboxBox"), 0);
    bool value = false;
    auto body = [&]() { ClayWidgets_Checkbox(&ui, checkId, CLAY_STRING("Label"), &value); };

    ClayWidgets_Theme saved = ui.theme;

    Frame(MakeInput(), body);
    Clay_RenderCommandArray before = Frame(MakeInput(), body);
    Clay_RenderCommand box = {};
    CHECK(FindCommandById(before, boxId.id, &box));
    CHECK(box.commandType == CLAY_RENDER_COMMAND_TYPE_RECTANGLE);
    CHECK(box.boundingBox.height == ClayWidgets__ControlSize(&ui));
    CHECK(box.boundingBox.width == box.boundingBox.height);
    float small = box.boundingBox.height;

    ui.theme.fontSizeBody = (uint16_t)(ui.theme.fontSizeBody + 6);
    Frame(MakeInput(), body);
    Clay_RenderCommandArray after = Frame(MakeInput(), body);
    CHECK(FindCommandById(after, boxId.id, &box));
    CHECK(box.boundingBox.height == small + 6.0f);
    CHECK(box.boundingBox.width == box.boundingBox.height);

    ui.theme = saved;
}

// UTF-8 boundary and word-bound helpers used by the text input.
static void TestUtf8Helpers(void) {
    const char *text = "a\xC3\xA9!b"; // a, ÃƒÂ© (2 bytes), '!', b
    int32_t length = 5;
    CHECK(ClayWidgets__Utf8NextBoundary(text, length, 0) == 1);
    CHECK(ClayWidgets__Utf8NextBoundary(text, length, 1) == 3); // skips the continuation byte
    CHECK(ClayWidgets__Utf8PrevBoundary(text, 3) == 1);
    CHECK(ClayWidgets__Utf8PrevBoundary(text, 1) == 0);

    const char *words = "hello world";
    int32_t wordStart = 0;
    int32_t wordEnd = 0;
    ClayWidgets__FindWordBounds(words, 11, 3, &wordStart, &wordEnd);
    CHECK(wordStart == 0);
    CHECK(wordEnd == 5);
    ClayWidgets__FindWordBounds(words, 11, 8, &wordStart, &wordEnd);
    CHECK(wordStart == 6);
    CHECK(wordEnd == 11);
}

// ---------------------------------------------------------------------------

#include "test-color-picker.h"

static void TestInvisiblePointerCapture(void) {
    Clay_ElementId id = CLAY_ID("InvisibleCapture");
    bool disabled = false, visible = true, clicked = false;
    auto draw = [&]() {
        if (!visible) return;
        ClayWidgets_BeginDisabled(&ui, disabled);
        clicked = ClayWidgets__InteractButton(&ui, id, id).clicked;
        ClayWidgets_EndDisabled(&ui);
        CLAY(id, { .layout = { .sizing = { .width = CLAY_SIZING_FIXED(80), .height = CLAY_SIZING_FIXED(30) } } }) {}
    };
    Frame(MakeInput(), draw);
    Frame(PressAt(10,10), draw);
    CHECK(ui.activeId == id.id);
    ClayWidgets_Input drag = MakeInput(); drag.pointerDown = true; drag.mouseX = 200; drag.mouseY = 100;
    Frame(drag, draw); CHECK(ui.activeId == id.id);
    Frame(ReleaseAt(10,10), draw); CHECK(clicked);
    Frame(PressAt(10,10), draw);
    visible = false; Frame(drag, draw); CHECK(ui.activeId == 0);
    visible = true; Frame(PressAt(10,10), draw);
    disabled = true; Frame(drag, draw); CHECK(ui.activeId == 0);
}

struct TestCase {
    const char *name;
    void (*fn)(void);
};

#include "test-improvements.h"
#include "test-composite-controls.h"
#include "test-number-input.h"
#include "test-shared-behaviors.h"
#include "test-reusable-controls.h"

int main(void) {
    uint32_t clayMemorySize = Clay_MinMemorySize();
    void *clayMemory = std::malloc(clayMemorySize);
    if (!clayMemory) {
        std::printf("failed to allocate Clay arena\n");
        return 1;
    }
    Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(clayMemorySize, clayMemory);
    Clay_Initialize(arena, CLAY__INIT(Clay_Dimensions) {kLayoutWidth, kLayoutHeight}, CLAY__INIT(Clay_ErrorHandler) {nullptr, nullptr});
    Clay_SetMeasureTextFunction(FakeMeasureText, nullptr);

    const TestCase tests[] = {
        { "custom interaction", TestCustomInteraction },
        { "modal editor focus", TestModalEditorFocus },
        { "checkbox theme", TestCheckboxStyle },
        { "standalone divider", TestStandaloneDivider },
        { "decimal editing", TestDecimalEditing },
        { "custom virtual rows", TestVirtualRows },
        { "disabled scope", TestDisabledScope },
        { "press-captured clicks", TestPressCapturedClicks },
        { "single open popup", TestSinglePopup },
        { "index navigation", TestIndexNavigation },
        { "argument-free End calls", TestArgumentFreeEnds },
        { "eased scalars in the state pool", TestEasedScalarsInStatePool },
        { "interactive virtual table cells", TestCustomTableCells },
        { "keyboard tree view and semantics", TestKeyboardTreeView },
        { "shared actions and editor shortcuts", TestSharedActions },
        { "scrollbar wheel routing", TestScrollbarWheelRouting },
        { "editor wheel routing", TestEditorWheelRouting },
        { "numeric input", TestNumberInput },
        { "slider label clipping", TestSliderLabelClipping },
        { "control pointer capture", TestControlClickCapture },
        { "modal sizing and dismissal", TestModalSizingAndDismissal },
        { "picker exact entry", TestColorPickerEntry },
        { "color conversion", TestColorConversion },
        { "color picker dragging", TestColorPickerDrag },
        { "color picker keyboard and palette", TestColorPickerNavigation },
        { "color picker disabled", TestColorPickerDisabled },
        { "color picker dialog", TestColorPickerDialog },
        { "invisible pointer capture", TestInvisiblePointerCapture },
        { "review regressions", TestReviewRegressions },
        { "editor history, validation, adapters", TestEditorFeatures },
        { "virtual collections and panels", TestCollectionsAndPanels },
        { "keyboard menus", TestKeyboardMenu },
        { "context menu check items", TestContextMenuCheckItem },
        { "fixed and draggable modals", TestDraggableModal },
        { "wheel momentum", TestWheelMomentum },
        { "nested focus and table scrolling", TestNestedComposition },
        { "focus traversal (Tab / Shift+Tab)", TestFocusTraversal },
        { "modal focus trap", TestModalFocusTrap },
        { "button click + keyboard + disabled", TestButtonClickAndKeyboard },
        { "checkbox toggle + keyboard + disabled", TestCheckboxToggle },
        { "text input editing + clipboard", TestTextInputEditingAndClipboard },
        { "text input disabled", TestTextInputDisabled },
        { "text area editing + line navigation", TestTextAreaEditingAndNavigation },
        { "text area pointer + caret-follow scroll", TestTextAreaPointerAndScroll },
        { "text area soft word wrap", TestTextAreaSoftWrap },
        { "text area overlays clipped to panel", TestTextAreaOverlaysClippedToPanel },
        { "slider keyboard + disabled", TestSliderKeyboard },
        { "slider thumb style keeps its pointer target", TestSliderThumb },
        { "sidebar tabs fill their column and take focus", TestSidebarTabs },
        { "stepper disabled", TestStepperDisabled },
        { "scratch overflow reported", TestScratchOverflowReported },
        { "focusables overflow reported", TestFocusablesOverflowReported },
        { "table columns overflow reported", TestTableColumnsOverflowReported },
        { "state pool: persistence, recycling, overflow", TestStatePool },
        { "scroll bar thumb drag", TestScrollBarThumbDrag },
        { "tooltip dwell + restart", TestTooltipDwell },
        { "cursor hints", TestCursorHints },
        { "toast queue", TestToastQueue },
        { "combo keyboard, edge flip, scroll", TestComboKeyboardFlipAndScroll },
        { "combo ownership across widgets and views", TestComboOwnership },
        { "scroll panel wheel moves content", TestScrollPanelWheelMovesContent },
        { "field heights match", TestFieldHeightsMatch },
        { "toggle stable track id + click", TestToggleTrackAndClick },
        { "child id derivation", TestChildIdDerivation },
        { "danger color unified", TestDangerColorUnified },
        { "beveled edges and drop shadows", TestBeveledEdgesAndShadows },
        { "rounded corners clip children", TestRoundedCornersClipChildren },
        { "inline controls scale with type", TestControlsScaleWithType },
        { "utf-8 helpers", TestUtf8Helpers },
    };

    for (const TestCase &test : tests) {
        ResetUi();
        std::printf("[test] %s\n", test.name);
        test.fn();
    }

    std::printf("\n%d checks, %d failures\n", g_checkCount, g_failCount);
    std::free(clayMemory);
    return g_failCount == 0 ? 0 : 1;
}
