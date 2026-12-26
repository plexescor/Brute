-- Brute Priority 2 Showcase:
-- TextInput, TextArea, ToggleSwitch, Slider, ResizeHandle,
-- Popup + Tooltip, ProgressBar, TimelineCanvas, and Lua DatePicker.

local datePicker = require("datePicker")

local splitPanelHeight = 84
local selectedDateText = "2026-12-25"

local pickerPopup = datePicker.create({
    id = "demoDatePicker",
    x = 285,
    y = 180,
    year = 2026,
    month = 12,
    day = 25,
    onSelected = function(year, month, day)
        selectedDateText = string.format("%04d-%02d-%02d", year, month, day)
        ui.setText("pickedDateLabel", "Selected Date: " .. selectedDateText)
        ui.log("DatePicker selected " .. selectedDateText)
    end,
})

return {
    type = "Window",
    id = "root",
    backgroundColor = "#0F172A",
    padding = 16,
    children = {
        {
            type = "ScrollContainer",
            id = "mainScroll",
            scrollStep = 48,
            children = {
                {
                    type = "VerticalBox",
                    id = "mainVerticalBox",
                    spacing = 12,
                    padding = 6,
                    children = {
                        -- Header row with SVG logo
                        {
                            type = "HorizontalBox",
                            id = "headerRow",
                            spacing = 12,
                            alignment = "start",
                            children = {
                                {
                                    type = "Image",
                                    id = "logo",
                                    source = app.getAssetPath("brute-logo.svg"),
                                    width = 40,
                                    height = 40,
                                    fit = "contain",
                                },
                                {
                                    type = "VerticalBox",
                                    spacing = 2,
                                    padding = 0,
                                    horizontalStretch = 1,
                                    children = {
                                        {
                                            type = "Text",
                                            id = "title",
                                            text = app.getAppTitle(),
                                            fontSize = 22,
                                            fontWeight = 700,
                                            color = "#F8FAFC",
                                        },
                                        {
                                            type = "Text",
                                            id = "subtitle",
                                            text = "Focus with click/Tab, Esc dismisses popups, hover buttons for tooltips.",
                                            fontSize = 13,
                                            color = "#94A3B8",
                                        },
                                    },
                                },
                            },
                        },

                        -- P2.1: TextInput + TextArea card
                        {
                            type = "Panel",
                            id = "textCard",
                            borderRadius = 10,
                            borderWidth = 1,
                            borderColor = "#1E293B",
                            linearGradient = { angle = 150, startColor = "#1E293B", endColor = "#111827" },
                            padding = 14,
                            children = {
                                {
                                    type = "VerticalBox",
                                    spacing = 8,
                                    padding = 0,
                                    children = {
                                        {
                                            type = "Text",
                                            id = "inputEcho",
                                            text = "TextInput: (type below and press Enter)",
                                            fontSize = 14,
                                            fontWeight = 600,
                                            color = "#E2E8F0",
                                        },
                                        {
                                            type = "TextInput",
                                            id = "searchInput",
                                            placeholder = "Type UTF-8 text here...",
                                            onEdited = function(value)
                                                ui.setText("inputEcho", "TextInput: " .. value)
                                            end,
                                            onAccepted = function(value)
                                                ui.setText("inputEcho", "Accepted: " .. value)
                                                ui.log("TextInput accepted: " .. value)
                                            end,
                                        },
                                        {
                                            type = "TextArea",
                                            id = "notesArea",
                                            height = 78,
                                            placeholder = "Multi-line TextArea (Enter inserts newline)...",
                                            onEdited = function(value)
                                                ui.log("TextArea length=" .. tostring(#value))
                                            end,
                                        },
                                    },
                                },
                            },
                        },

                        -- P2.2 + P2.5: ToggleSwitch, Slider, ProgressBar card
                        {
                            type = "Panel",
                            id = "controlsCard",
                            borderRadius = 10,
                            borderWidth = 1,
                            borderColor = "#1E293B",
                            backgroundColor = "#131B2E",
                            padding = 14,
                            children = {
                                {
                                    type = "VerticalBox",
                                    spacing = 10,
                                    padding = 0,
                                    children = {
                                        {
                                            type = "HorizontalBox",
                                            alignment = "spaceBetween",
                                            spacing = 12,
                                            children = {
                                                {
                                                    type = "Text",
                                                    id = "switchLabel",
                                                    text = "Notifications: OFF",
                                                    fontSize = 14,
                                                    color = "#E2E8F0",
                                                },
                                                {
                                                    type = "ToggleSwitch",
                                                    id = "notifySwitch",
                                                    checked = false,
                                                    tooltip = "Toggle notifications on/off",
                                                    onChanged = function(checked)
                                                        ui.setText("switchLabel", checked and "Notifications: ON" or "Notifications: OFF")
                                                    end,
                                                },
                                            },
                                        },
                                        {
                                            type = "HorizontalBox",
                                            alignment = "spaceBetween",
                                            spacing = 12,
                                            children = {
                                                {
                                                    type = "Text",
                                                    id = "sliderLabel",
                                                    text = "Completion: 65%",
                                                    fontSize = 14,
                                                    color = "#E2E8F0",
                                                    width = 160,
                                                },
                                                {
                                                    type = "Slider",
                                                    id = "progressSlider",
                                                    min = 0,
                                                    max = 100,
                                                    step = 1,
                                                    value = 65,
                                                    horizontalStretch = 1,
                                                    onChanged = function(value)
                                                        local pct = math.floor(value + 0.5)
                                                        ui.setText("sliderLabel", "Completion: " .. tostring(pct) .. "%")
                                                        ui.setRatio("mainProgress", value / 100.0)
                                                    end,
                                                },
                                            },
                                        },
                                        {
                                            type = "ProgressBar",
                                            id = "mainProgress",
                                            height = 10,
                                            ratio = 0.65,
                                            borderRadius = 5,
                                            fillGradient = { angle = 90, startColor = "#0D9488", endColor = "#3B82F6" },
                                        },
                                    },
                                },
                            },
                        },

                        -- P2.3: Resizable Panel + ResizeHandle
                        {
                            type = "Panel",
                            id = "resizableBox",
                            height = splitPanelHeight,
                            borderRadius = 8,
                            borderWidth = 1,
                            borderColor = "#334155",
                            backgroundColor = "#1E293B",
                            padding = 12,
                            children = {
                                {
                                    type = "Text",
                                    id = "resizableText",
                                    text = "Drag the handle below to resize this panel (double-click to reset).",
                                    fontSize = 13,
                                    color = "#CBD5E1",
                                    verticalAlignment = "center",
                                },
                            },
                        },
                        {
                            type = "ResizeHandle",
                            id = "panelSplitter",
                            tooltip = "Drag vertically to resize panel",
                            onDragMoved = function(deltaY)
                                splitPanelHeight = math.max(44, math.min(240, splitPanelHeight + deltaY))
                                ui.setHeight("resizableBox", splitPanelHeight)
                            end,
                            onDoubleClicked = function()
                                splitPanelHeight = 84
                                ui.setHeight("resizableBox", splitPanelHeight)
                            end,
                        },

                        -- P2.5: TimelineCanvas
                        {
                            type = "Text",
                            id = "timelineStatus",
                            text = "Timeline: hover a block to inspect",
                            fontSize = 13,
                            color = "#94A3B8",
                        },
                        {
                            type = "TimelineCanvas",
                            id = "activityTimeline",
                            height = 76,
                            zoomFactor = 1.0,
                            markers = {
                                { x = 0, label = "09:00" },
                                { x = 180, label = "11:00" },
                                { x = 360, label = "13:00" },
                                { x = 540, label = "15:00" },
                                { x = 720, label = "17:00" },
                            },
                            blocks = {
                                { x = 10, width = 110, color = "#3B82F6", appName = "Code", duration = "1h 15m", timeRange = "09:05-10:20" },
                                { x = 140, width = 85, color = "#10B981", appName = "Browser", duration = "55m", timeRange = "10:35-11:30" },
                                { x = 260, width = 145, color = "#8B5CF6", appName = "Terminal", duration = "1h 40m", timeRange = "11:50-13:30" },
                                { x = 440, width = 120, color = "#F59E0B", appName = "Design", duration = "1h 20m", timeRange = "13:50-15:10" },
                                { x = 590, width = 95, color = "#EC4899", appName = "Chat", duration = "1h 00m", timeRange = "15:30-16:30" },
                            },
                            onBlockHover = function(block)
                                if block then
                                    ui.setText("timelineStatus",
                                        "Timeline: " .. block.appName .. " (" .. block.duration .. ", " .. block.timeRange .. ")")
                                else
                                    ui.setText("timelineStatus", "Timeline: hover a block to inspect")
                                end
                            end,
                        },

                        -- P2.4 + P2.6: Popup & DatePicker trigger row
                        {
                            type = "HorizontalBox",
                            spacing = 12,
                            alignment = "spaceBetween",
                            children = {
                                {
                                    type = "Text",
                                    id = "pickedDateLabel",
                                    text = "Selected Date: " .. selectedDateText,
                                    fontSize = 14,
                                    fontWeight = 600,
                                    color = "#E2E8F0",
                                },
                                {
                                    type = "HorizontalBox",
                                    spacing = 8,
                                    children = {
                                        {
                                            type = "Button",
                                            id = "openInfoPopupBtn",
                                            label = "Open Popup",
                                            fontSize = 14,
                                            paddingX = 14,
                                            paddingY = 8,
                                            tooltip = "Opens an absolute z-layered Popup overlay",
                                            onClick = function()
                                                ui.openPopup("infoPopup")
                                            end,
                                        },
                                        {
                                            type = "Button",
                                            id = "openDateBtn",
                                            label = "Pick Date",
                                            fontSize = 14,
                                            paddingX = 14,
                                            paddingY = 8,
                                            tooltip = "Opens Lua-composed DatePicker",
                                            normalColor = "#2563EB",
                                            hoverColor = "#3B82F6",
                                            pressedColor = "#1D4ED8",
                                            onClick = function()
                                                ui.openPopup("demoDatePicker")
                                            end,
                                        },
                                    },
                                },
                            },
                        },
                    },
                },
            },
        },

        -- P2.4: Example Popup overlay
        {
            type = "Popup",
            id = "infoPopup",
            x = 270,
            y = 220,
            width = 320,
            height = 140,
            zIndex = 150,
            padding = 16,
            dismissOnOutsideClick = true,
            onDismiss = function()
                ui.log("Info popup dismissed")
            end,
            children = {
                {
                    type = "VerticalBox",
                    spacing = 12,
                    padding = 0,
                    children = {
                        {
                            type = "Text",
                            text = "Absolute Z-Layered Popup",
                            fontSize = 17,
                            fontWeight = 700,
                            color = "#F8FAFC",
                        },
                        {
                            type = "Text",
                            text = "Click outside or press Escape to dismiss.",
                            fontSize = 13,
                            color = "#CBD5E1",
                        },
                        {
                            type = "Button",
                            label = "Close",
                            fontSize = 13,
                            paddingX = 14,
                            paddingY = 6,
                            onClick = function()
                                ui.closePopup("infoPopup")
                            end,
                        },
                    },
                },
            },
        },

        -- P2.6: Reusable DatePicker Popup
        pickerPopup,
    },
}
