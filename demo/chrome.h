// Chrome: header, menu bar, navigation and status bar.
#ifndef CLAY_WIDGETS_DEMO_CHROME_H
#define CLAY_WIDGETS_DEMO_CHROME_H

#include "demo/demo-state.h"

namespace {

#ifndef __EMSCRIPTEN__
static void DrawWindowControls(ClayWidgets_Context &ui, bool &quit) {
    const bool classic = ClayWidgets__IsBeveled(&ui);
    const bool maximized = IsWindowMaximized();
    const Clay_String labels[] = {CLAY_STRING("Minimize"), maximized ? CLAY_STRING("Restore") : CLAY_STRING("Maximize"), CLAY_STRING("Close")};
    CLAY(CLAY_ID("WindowControls"), { .layout = { .childGap = (uint16_t)(classic ? 2 : 3) } }) {
        for (int i = 0; i < 3; ++i) {
            Clay_ElementId id = CLAY_IDI("WindowButton", i);
            auto button = ClayWidgets__InteractButton(&ui, id, id);
            Clay_Color fill = button.active ? ui.theme.pressedColor : button.over ? ui.theme.hoverColor :
                classic ? ui.theme.surfaceAltColor : ui.theme.surfaceColor;
            if (i == 2 && button.over) fill = ui.theme.dangerColor;
            Clay_Color ink = i == 2 && button.over ? ui.theme.onAccentColor : ui.theme.textColor;
            ClayWidgets_SetEdge(&ui, id, button.active ? CLAY_WIDGETS_EDGE_SUNKEN : CLAY_WIDGETS_EDGE_RAISED);
            if (button.focused) ClayWidgets__FocusRect(&ui, id);
            CLAY(id, {
                .layout = {
                    .sizing = { .width = CLAY_SIZING_FIXED(classic ? 20.f : 32.f), .height = CLAY_SIZING_FIXED(classic ? 18.f : 30.f) },
                    .childAlignment = { .x = CLAY_ALIGN_X_CENTER, .y = CLAY_ALIGN_Y_CENTER },
                },
                .backgroundColor = fill, .cornerRadius = CLAY_CORNER_RADIUS((float)ui.theme.radiusSm),
                .border = ClayWidgets__Border(&ui, button.focused ? ui.theme.focusRingColor : fill),
            }) {
                if (i == 2) ClayWidgets__TextLine(&ui, CLAY_STRING("\xC3\x97"), ink);
                else {
                    CLAY_AUTO_ID({
                        .layout = { .sizing = { .width = CLAY_SIZING_FIXED(10), .height = CLAY_SIZING_FIXED(i == 0 ? 2.f : 9.f) } },
                        .border = { .color = ink, .width = {1, 1, (uint16_t)(i == 1 && maximized ? 3 : 1), 1, 0} },
                    }) {}
                }
            }
            ClayWidgets__Describe(&ui, id, CLAY_WIDGETS_ROLE_BUTTON, labels[i], false, false);
            ClayWidgets_Tooltip(&ui, id, labels[i], CLAY_WIDGETS_TOOLTIP_DELAY);
            if (button.clicked) {
                if (i == 0) MinimizeWindow();
                else if (i == 2) quit = true;
                else if (maximized) RestoreWindow();
                else MaximizeWindow();
            }
        }
    }
}
#endif

static void DrawHeader(ClayWidgets_Context &ui, DemoState &s, bool compactLayout, [[maybe_unused]] bool &quit) {
    if (s.themePreset == CLAY_WIDGETS_THEME_PRESET_WIN95) {
        CLAY(CLAY_ID("Header"), {
            .layout = {
                .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0) },
                .padding = { .left = 4, .right = 4, .top = 2, .bottom = 2 },
                .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
            },
            .backgroundColor = ui.modalCountPrev ? ui.theme.edgeShadowColor : ui.theme.accentColor,
        }) {
            CLAY_TEXT(CLAY_STRING("clay-widgets"), {
                .textColor = ui.theme.onAccentColor,
                .fontId = ui.theme.fontHeading, .fontSize = ui.theme.fontSizeBody,
            });
#ifndef __EMSCRIPTEN__
            CLAY_AUTO_ID({ .layout = { .sizing = { .width = CLAY_SIZING_GROW(0) } } }) {}
            DrawWindowControls(ui, quit);
#endif
        }
        return;
    }
    CLAY(CLAY_ID("Header"), {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
            .childGap = ui.theme.spacing.md,
            .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
            .layoutDirection = CLAY_LEFT_TO_RIGHT,
        },
    }) {
        ClayWidgets_Heading(&ui, CLAY_STRING("clay-widgets"));
        ClayWidgets_Badge(&ui, CLAY_STRING("demo"), CLAY_WIDGETS_BADGE_ACCENT);

        CLAY(CLAY_ID("HeaderSpacer"), {
            .layout = {
                .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(1) },
            },
        }) {}

        // Quick theme switcher; the Settings page has the same state as radios.
        if (!compactLayout) {
            int32_t themeIndex = s.themePreset - 1;
            if (themeIndex < 0) themeIndex = 0;
            if (themeIndex > kThemeCount - 1) themeIndex = kThemeCount - 1;
            if (ClayWidgets_Segmented(&ui, CLAY_ID("HeaderThemeSeg"), kThemeNames, kThemeCount, &themeIndex)) {
                SetStatus(s, "Theme: %s", kThemeNames[themeIndex].chars);
            }
            s.themePreset = themeIndex + 1;
            ClayWidgets_Tooltip(&ui, CLAY_ID("HeaderThemeSeg"), CLAY_STRING("Restyle every widget instantly"), CLAY_WIDGETS_TOOLTIP_DELAY);
        }
#ifndef __EMSCRIPTEN__
        DrawWindowControls(ui, quit);
#endif
    }
}

static void DrawMenuBar(ClayWidgets_Context &ui, DemoState &s) {
    CLAY(CLAY_ID("MenuBar"), {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
            .padding = CLAY_PADDING_ALL(ui.theme.spacing.xs),
            .childGap = ui.theme.spacing.xs,
            .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
            .layoutDirection = CLAY_LEFT_TO_RIGHT,
        },
        .backgroundColor = ui.theme.surfaceAltColor,
        .cornerRadius = CLAY_CORNER_RADIUS((float)ui.theme.radiusSm),
    }) {

        if (ClayWidgets_BeginMenu(&ui, CLAY_ID("FileMenu"), CLAY_STRING("File"))) {
            if (ClayWidgets_MenuItem(&ui, CLAY_ID("MenuNewTask"), CLAY_STRING("New Sample Task"))) {
                AddSampleTask(ui, s);
            }
            if (ClayWidgets_MenuItem(&ui, CLAY_ID("MenuReset"), CLAY_STRING("Reset Demo"))) {
                s.pendingReset = true;
                Notify(ui, s, CLAY_STRING("Demo reset"), CLAY_WIDGETS_BADGE_NEUTRAL, 2.5f);
            }
            ClayWidgets_MenuSeparator(&ui);
            DemoTaskTarget target{s, s.selectedTask};
            auto action = DeleteTaskAction(target);
            ClayWidgets_ActionMenuItem(&ui, CLAY_ID("MenuDeleteTask"), &action);
            ClayWidgets_EndMenu(&ui);
        }

        if (ClayWidgets_BeginMenu(&ui, CLAY_ID("EditMenu"), CLAY_STRING("Edit"))) {
            if (ClayWidgets_MenuItem(&ui, CLAY_ID("MenuUndo"), CLAY_STRING("Undo"))) {
                SetStatus(s, "Menu: Undo");
            }
            if (ClayWidgets_MenuItem(&ui, CLAY_ID("MenuRedo"), CLAY_STRING("Redo"))) {
                SetStatus(s, "Menu: Redo");
            }
            ClayWidgets_EndMenu(&ui);
        }

        if (ClayWidgets_BeginMenu(&ui, CLAY_ID("ViewMenu"), CLAY_STRING("View"))) {
            if (ClayWidgets_MenuItem(&ui, CLAY_ID("MenuViewDashboard"), CLAY_STRING("Dashboard"))) {
                s.activeView = kViewDashboard;
            }
            if (ClayWidgets_MenuItem(&ui, CLAY_ID("MenuViewTasks"), CLAY_STRING("Tasks"))) {
                s.activeView = kViewTasks;
            }
            if (ClayWidgets_MenuItem(&ui, CLAY_ID("MenuViewGallery"), CLAY_STRING("Gallery"))) {
                s.activeView = kViewGallery;
            }
            if (ClayWidgets_MenuItem(&ui, CLAY_ID("MenuViewSettings"), CLAY_STRING("Settings"))) {
                s.activeView = kViewSettings;
            }
            ClayWidgets_EndMenu(&ui);
        }
        if (s.themePreset == CLAY_WIDGETS_THEME_PRESET_WIN95 && GetScreenWidth() >= 900) {
            CLAY_AUTO_ID({ .layout = { .sizing = { .width = CLAY_SIZING_GROW(0) } } }) {}
            CLAY_AUTO_ID({ .layout = { .sizing = { .width = CLAY_SIZING_FIXED(144) } } }) {
                int32_t index = s.themePreset - 1;
                if (ClayWidgets_Combo(&ui, CLAY_ID("ClassicTheme"), CLAY_STRING(""), kThemeNames, kThemeCount, &index)) {
                    s.themePreset = index + 1;
                    SetStatus(s, "Theme: %s", kThemeNames[index].chars);
                }
            }
        }
    }
}

static void DrawNavBar(ClayWidgets_Context &ui, DemoState &s) {
    ClayWidgets_TabOptions tabStyle = {};
    if (ClayWidgets__IsBeveled(&ui)) tabStyle.style = CLAY_WIDGETS_TAB_STYLE_ATTACHED;
    CLAY(CLAY_ID("NavBar"), {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
            .childGap = (uint16_t)(ClayWidgets__IsBeveled(&ui) ? 0 : 10),
            .childAlignment = { .y = CLAY_ALIGN_Y_BOTTOM },
            .layoutDirection = CLAY_LEFT_TO_RIGHT,
        },
    }) {
        ClayWidgets_Tab(&ui, CLAY_ID("NavDashboard"), CLAY_STRING("Dashboard"), kViewDashboard, &s.activeView, tabStyle);
        ClayWidgets_Tab(&ui, CLAY_ID("NavTasks"), CLAY_STRING("Tasks"), kViewTasks, &s.activeView, tabStyle);
        ClayWidgets_Tab(&ui, CLAY_ID("NavGallery"), CLAY_STRING("Gallery"), kViewGallery, &s.activeView, tabStyle);
        ClayWidgets_Tab(&ui, CLAY_ID("NavSettings"), CLAY_STRING("Settings"), kViewSettings, &s.activeView, tabStyle);

        if (tabStyle.style == CLAY_WIDGETS_TAB_STYLE_ATTACHED) {
            CLAY_AUTO_ID({
                .layout = { .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(1) } },
                .backgroundColor = ui.theme.edgeHighlightColor,
            }) {}
        }

        ClayWidgets_Tooltip(&ui, CLAY_ID("NavDashboard"), CLAY_STRING("Live stats, a data table and quick actions"), CLAY_WIDGETS_TOOLTIP_DELAY);
        ClayWidgets_Tooltip(&ui, CLAY_ID("NavTasks"), CLAY_STRING("A working to-do manager built from the kit"), CLAY_WIDGETS_TOOLTIP_DELAY);
        ClayWidgets_Tooltip(&ui, CLAY_ID("NavGallery"), CLAY_STRING("The full widget catalog"), CLAY_WIDGETS_TOOLTIP_DELAY);
        ClayWidgets_Tooltip(&ui, CLAY_ID("NavSettings"), CLAY_STRING("Theme, behavior and diagnostics"), CLAY_WIDGETS_TOOLTIP_DELAY);
    }
}

static void DrawStatusBar(ClayWidgets_Context &ui, DemoState &s) {
    CLAY(CLAY_ID("StatusBar"), {
        .layout = {
            .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIT(0, 0) },
            .padding = {
                .left = ui.theme.spacing.md,
                .right = ui.theme.spacing.md,
                .top = ui.theme.spacing.xs,
                .bottom = ui.theme.spacing.xs,
            },
            .childGap = ui.theme.spacing.md,
            .childAlignment = { .x = CLAY_ALIGN_X_LEFT, .y = CLAY_ALIGN_Y_CENTER },
            .layoutDirection = CLAY_LEFT_TO_RIGHT,
        },
        .backgroundColor = ui.theme.surfaceAltColor,
        .cornerRadius = CLAY_CORNER_RADIUS((float)ui.theme.radiusSm),
    }) {
        // ...and a classic status bar is sunk into the window.
        ClayWidgets_SetEdge(&ui, CLAY_ID("StatusBar"), CLAY_WIDGETS_EDGE_SUNKEN_THIN);
        ClayWidgets_Label(&ui, ClayStringFromCString(s.statusLine));

        CLAY(CLAY_ID("StatusSpacer"), {
            .layout = {
                .sizing = { .width = CLAY_SIZING_GROW(0), .height = CLAY_SIZING_FIXED(1) },
            },
        }) {}

        if (s.deterministic) {
            MutedLabel(ui, FormatString(s, "focus %u  |  -- fps", ui.focusedId));
        } else {
            MutedLabel(ui, FormatString(s, "focus %u  |  %d fps", ui.focusedId, GetFPS()));
        }
    }
}

} // namespace

#endif // CLAY_WIDGETS_DEMO_CHROME_H
