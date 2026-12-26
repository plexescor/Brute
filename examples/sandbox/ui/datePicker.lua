-- Reusable DatePicker widget composed purely in Lua from Brute primitives:
-- Popup + VerticalBox + HorizontalBox + Button + Text.
--
-- Usage:
--   local datePicker = require("datePicker")
--   local picker = datePicker.create({
--       id = "myDatePicker",
--       x = 240,
--       y = 140,
--       year = 2026,
--       month = 12,
--       day = 25,
--       onSelected = function(year, month, day)
--           ui.log(string.format("Picked %04d-%02d-%02d", year, month, day))
--       end,
--   })
--   -- Include `picker` in your Window's children, then call `datePicker.open(picker.id)` or `ui.openPopup(picker.id)`.

local DatePicker = {}

local MONTH_NAMES = {
    "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December"
}

local WEEKDAYS = { "Su", "Mo", "Tu", "We", "Th", "Fr", "Sa" }

local function daysInMonth(year, month)
    if month == 2 then
        local isLeap = (year % 4 == 0 and year % 100 ~= 0) or (year % 400 == 0)
        return isLeap and 29 or 28
    elseif month == 4 or month == 6 or month == 9 or month == 11 then
        return 30
    end
    return 31
end

-- Returns 1..7 where 1 = Sunday (Sakamoto's algorithm).
local function firstWeekdayOfMonth(year, month)
    local t = { 0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4 }
    local y = year
    if month < 3 then
        y = y - 1
    end
    local w = (y + math.floor(y / 4) - math.floor(y / 100) + math.floor(y / 400) + t[month] + 1) % 7
    return w + 1
end

function DatePicker.create(options)
    options = options or {}
    local idPrefix = options.id or "datePicker"
    local state = {
        year = options.year or 2026,
        month = options.month or 1,
        selectedDay = options.day or 1,
    }
    local onSelected = options.onSelected

    local function formatTitle()
        return MONTH_NAMES[state.month] .. " " .. tostring(state.year)
    end

    local cellIds = {}
    local function refreshGrid()
        ui.setText(idPrefix .. "_title", formatTitle())
        local totalDays = daysInMonth(state.year, state.month)
        local startCol = firstWeekdayOfMonth(state.year, state.month)

        for idx = 1, 42 do
            local cellId = cellIds[idx]
            local dayNum = idx - startCol + 1
            if dayNum >= 1 and dayNum <= totalDays then
                ui.setLabel(cellId, tostring(dayNum))
                ui.setVisible(cellId, true)
            else
                ui.setLabel(cellId, " ")
                ui.setVisible(cellId, true)
            end
        end
    end

    local headerRow = {
        type = "HorizontalBox",
        alignment = "spaceBetween",
        spacing = 8,
        padding = 0,
        children = {
            {
                type = "Button",
                id = idPrefix .. "_prev",
                label = "<",
                width = 34,
                height = 30,
                paddingX = 0,
                paddingY = 0,
                fontSize = 14,
                normalColor = "#2A303C",
                hoverColor = "#3B4354",
                pressedColor = "#1F242C",
                onClick = function()
                    state.month = state.month - 1
                    if state.month < 1 then
                        state.month = 12
                        state.year = state.year - 1
                    end
                    refreshGrid()
                end,
            },
            {
                type = "Text",
                id = idPrefix .. "_title",
                text = formatTitle(),
                fontSize = 15,
                fontWeight = 700,
                color = "#F3F4F6",
                horizontalAlignment = "center",
                verticalAlignment = "center",
            },
            {
                type = "Button",
                id = idPrefix .. "_next",
                label = ">",
                width = 34,
                height = 30,
                paddingX = 0,
                paddingY = 0,
                fontSize = 14,
                normalColor = "#2A303C",
                hoverColor = "#3B4354",
                pressedColor = "#1F242C",
                onClick = function()
                    state.month = state.month + 1
                    if state.month > 12 then
                        state.month = 1
                        state.year = state.year + 1
                    end
                    refreshGrid()
                end,
            },
        },
    }

    local weekdayChildren = {}
    for _, name in ipairs(WEEKDAYS) do
        table.insert(weekdayChildren, {
            type = "Text",
            text = name,
            width = 34,
            fontSize = 12,
            fontWeight = 600,
            color = "#9CA3AF",
            horizontalAlignment = "center",
        })
    end
    local weekdayRow = {
        type = "HorizontalBox",
        spacing = 4,
        children = weekdayChildren,
    }

    local gridChildren = { headerRow, weekdayRow }
    local startCol = firstWeekdayOfMonth(state.year, state.month)
    local totalDays = daysInMonth(state.year, state.month)

    for row = 0, 5 do
        local rowCells = {}
        for col = 1, 7 do
            local idx = row * 7 + col
            local cellId = idPrefix .. "_day_" .. tostring(idx)
            cellIds[idx] = cellId
            local dayNum = idx - startCol + 1
            local labelText = (dayNum >= 1 and dayNum <= totalDays) and tostring(dayNum) or " "

            table.insert(rowCells, {
                type = "Button",
                id = cellId,
                label = labelText,
                width = 34,
                height = 28,
                paddingX = 0,
                paddingY = 0,
                fontSize = 13,
                fontWeight = 400,
                borderRadius = 5,
                normalColor = "#252B36",
                hoverColor = "#3B82F6",
                pressedColor = "#1D4ED8",
                onClick = function()
                    local curStart = firstWeekdayOfMonth(state.year, state.month)
                    local curTotal = daysInMonth(state.year, state.month)
                    local clickedDay = idx - curStart + 1
                    if clickedDay >= 1 and clickedDay <= curTotal then
                        state.selectedDay = clickedDay
                        ui.closePopup(idPrefix)
                        if onSelected then
                            onSelected(state.year, state.month, clickedDay)
                        end
                    end
                end,
            })
        end
        table.insert(gridChildren, {
            type = "HorizontalBox",
            spacing = 4,
            children = rowCells,
        })
    end

    return {
        type = "Popup",
        id = idPrefix,
        x = options.x or 260,
        y = options.y or 140,
        zIndex = 200,
        padding = 14,
        borderRadius = 10,
        backgroundColor = "#1C212B",
        borderWidth = 1,
        borderColor = "#3E4656",
        dismissOnOutsideClick = true,
        children = {
            {
                type = "VerticalBox",
                spacing = 6,
                padding = 0,
                children = gridChildren,
            },
        },
    }
end

return DatePicker
